import argparse
import hashlib
import json
import re
import sys
import tempfile
import time

from pathlib import Path
from urllib.error import URLError
from urllib.request import Request, urlopen

from schema_document import reject_duplicate_keys


DEFAULT_MANIFEST = (
    Path(__file__).resolve().parent
    / "schema_manifest.json"
)

DEFAULT_OUTPUT = Path("validation/schemas")

DEFAULT_REPORT = Path(
    "validation/schema-downloads.json"
)

MAX_SCHEMA_BYTES = 128 * 1024 * 1024

DOWNLOAD_TIMEOUT = 90

DOWNLOAD_ATTEMPTS = 3


def require_hex(value, length, label):
    if (
        not isinstance(value, str)
        or re.fullmatch(
            rf"[0-9a-f]{{{length}}}",
            value
        ) is None
    ):
        raise ValueError(
            f"Invalid {label}: {value!r}"
        )


def load_manifest(path):
    with path.open(
        encoding="utf-8"
    ) as stream:
        manifest = json.load(stream, object_pairs_hook=reject_duplicate_keys)

    if manifest.get("manifest_version") != 1:
        raise ValueError(
            "Unsupported schema manifest version"
        )

    sources = manifest["sources"]
    schemas = manifest["schemas"]

    if not isinstance(sources, dict):
        raise ValueError(
            "Manifest sources must be an object"
        )

    if (
        not isinstance(schemas, list)
        or not schemas
    ):
        raise ValueError(
            "Manifest must contain schema entries"
        )

    for source_id, source in sources.items():
        repository = source["repository"]

        if re.fullmatch(
            r"[A-Za-z0-9_.-]+/[A-Za-z0-9_.-]+",
            repository
        ) is None:
            raise ValueError(
                f"Invalid repository: {repository}"
            )

        require_hex(
            source["revision"],
            40,
            f"{source_id} revision"
        )

        expected_url = (
            "https://raw.githubusercontent.com/"
            + repository
        )

        if source["raw_base_url"] != expected_url:
            raise ValueError(
                f"Invalid raw source URL: {source_id}"
            )

        if (
            source["git_blob_hash_algorithm"]
            != "sha1"
        ):
            raise ValueError(
                f"Unsupported Git hash algorithm: "
                f"{source_id}"
            )

        metadata_format = source["metadata_format"]
        if metadata_format == "reasy_json":
            if source.get("directory") != "resources/data/dumps":
                raise ValueError("Unsupported REasy dump directory")
        elif metadata_format != "re_rsz_json" or "directory" in source:
            raise ValueError(f"Unsupported metadata format or directory: {source_id}")

    # The two producers use identical filenames. Keep each manifest
    # and its default output namespace dedicated to a single format.
    if len({s["metadata_format"] for s in sources.values()}) > 1:
        raise ValueError("Use separate manifests for different metadata formats")

    if manifest.get("tier", "baseline") not in ("baseline", "research"):
        raise ValueError("Unsupported manifest tier")
    research = manifest.get("tier") == "research"
    if research and any(s["metadata_format"] != "reasy_json" for s in sources.values()):
        raise ValueError("Research manifests require REasy inputs")

    seen_ids = set()
    seen_filenames = set()

    for schema in schemas:
        schema_id = schema["id"]
        filename = schema["filename"]

        if re.fullmatch(
            r"[a-z0-9][a-z0-9-]*",
            schema_id
        ) is None:
            raise ValueError(
                f"Invalid schema ID: {schema_id}"
            )

        if re.fullmatch(
            r"[A-Za-z0-9_-]+\.json",
            filename
        ) is None:
            raise ValueError(
                f"Invalid schema filename: {filename}"
            )

        if schema_id in seen_ids:
            raise ValueError(
                f"Duplicate schema ID: {schema_id}"
            )

        if filename.lower() in seen_filenames:
            raise ValueError(
                f"Duplicate schema filename: {filename}"
            )

        seen_ids.add(schema_id)
        seen_filenames.add(filename.lower())

        if schema["source"] not in sources:
            raise ValueError(
                f"Unknown source for schema: "
                f"{schema_id}"
            )

        require_hex(
            schema["git_blob_sha1"],
            40,
            f"{schema_id} Git blob SHA-1"
        )

        source = sources[schema["source"]]
        if source["metadata_format"] == "reasy_json":
            if schema.get("profile") != "unspecified":
                raise ValueError(f"{schema_id}: REasy requires the unspecified profile")
            if not schema.get("sha256"):
                raise ValueError(f"{schema_id}: missing REasy SHA-256")

        if research != (schema.get("validation_status") == "experimental"):
            raise ValueError(f"{schema_id}: experimental pins require a research manifest")
        if research and type(schema.get("comment_header")) is not bool:
            raise ValueError(f"{schema_id}: missing research header expectation")
        if "lfs_size" in schema:
            size = schema["lfs_size"]
            if not research or type(size) is not int or not 0 < size <= MAX_SCHEMA_BYTES:
                raise ValueError(f"{schema_id}: invalid Git LFS size or tier")
            if lfs_pointer_hash(schema["sha256"], size) != schema["git_blob_sha1"]:
                raise ValueError(f"{schema_id}: Git LFS pointer identity mismatch")

        if schema.get("sha256") is not None:
            require_hex(
                schema["sha256"],
                64,
                f"{schema_id} SHA-256"
            )

    return manifest


def validation_path(manifest, requested, default):
    """Keep automatic caches and reports separate even for identical IDs."""
    source = manifest["sources"][manifest["schemas"][0]["source"]]
    paths = {
        "re_rsz_json": default,
        "reasy_json": Path("validation/reasy") / default.name,
        "research": Path("validation/reasy/research") / default.name,
    }
    key = "research" if manifest.get("tier") == "research" else source["metadata_format"]
    if requested is None:
        return paths[key]
    for tier, path in paths.items():
        if tier != key and requested.resolve() == path.resolve():
            raise ValueError(f"Path reserved for {tier}: {path}")
    return requested


def calculate_hashes(data):
    # Git blob hashes include the object type,
    # byte length and a null terminator.
    #
    # A Git blob SHA-1 is not equivalent to
    # a plain SHA-1 hash of the file contents.

    header = (
        f"blob {len(data)}\0"
    ).encode("ascii")

    git_hash = hashlib.sha1()

    git_hash.update(header)
    git_hash.update(data)

    return {
        "size_bytes": len(data),
        "git_blob_sha1": git_hash.hexdigest(),
        "sha256": hashlib.sha256(
            data
        ).hexdigest(),
    }


def lfs_pointer_hash(sha256, size):
    # The Git tree stores a canonical v1 pointer. Its object ID covers
    # the exact bytes that we pass to the loader, including line endings.
    pointer = (
        "version https://git-lfs.github.com/spec/v1\n"
        f"oid sha256:{sha256}\nsize {size}\n"
    ).encode("ascii")
    return calculate_hashes(pointer)["git_blob_sha1"]


def verify_schema(data, schema):
    schema_id = schema["id"]

    if not data:
        raise ValueError(
            f"{schema_id}: Empty schema file"
        )

    if len(data) > MAX_SCHEMA_BYTES:
        raise ValueError(
            f"{schema_id}: Schema exceeds size limit"
        )

    hashes = calculate_hashes(data)

    if "lfs_size" in schema:
        if len(data) != schema["lfs_size"]:
            raise ValueError(f"{schema_id}: Git LFS object size mismatch")
        hashes["git_blob_sha1"] = lfs_pointer_hash(hashes["sha256"], len(data))

    expected_blob = schema["git_blob_sha1"]

    if hashes["git_blob_sha1"] != expected_blob:
        raise ValueError(
            f"{schema_id}: Git blob hash mismatch\n"
            f"Expected: {expected_blob}\n"
            f"Actual:   {hashes['git_blob_sha1']}"
        )

    expected_sha256 = schema.get("sha256")

    if (
        expected_sha256 is not None
        and hashes["sha256"] != expected_sha256
    ):
        raise ValueError(
            f"{schema_id}: SHA-256 mismatch\n"
            f"Expected: {expected_sha256}\n"
            f"Actual:   {hashes['sha256']}"
        )

    return hashes


def build_download_url(source, schema):
    base = source["raw_base_url"]
    if "lfs_size" in schema:
        base = "https://media.githubusercontent.com/media/" + source["repository"]
    components = [base, source["revision"]]
    if "directory" in source:
        components.append(source["directory"])
    components.append(schema["filename"])
    return "/".join(components)


def download_bytes(url):
    request = Request(
        url,
        headers={
            "User-Agent": "REClone-SchemaResearch/0.1.0",
            "Accept-Encoding": "identity",
        }
    )

    for attempt in range(
        1,
        DOWNLOAD_ATTEMPTS + 1
    ):
        try:
            with urlopen(
                request,
                timeout=DOWNLOAD_TIMEOUT
            ) as response:
                data = response.read(
                    MAX_SCHEMA_BYTES + 1
                )

            if len(data) > MAX_SCHEMA_BYTES:
                raise ValueError(
                    "Downloaded schema exceeds size limit"
                )

            return data

        except (URLError, TimeoutError) as error:
            if attempt == DOWNLOAD_ATTEMPTS:
                raise

            print(
                f"Download attempt {attempt} failed: "
                f"{error}",
                file=sys.stderr
            )

            time.sleep(2 ** attempt)

    raise RuntimeError(
        "Download attempts exhausted"
    )


def atomic_write(path, data):
    path.parent.mkdir(
        parents=True,
        exist_ok=True
    )

    temporary_path = None

    try:
        with tempfile.NamedTemporaryFile(
            mode="wb",
            dir=path.parent,
            prefix=path.name + ".",
            suffix=".tmp",
            delete=False
        ) as stream:
            temporary_path = Path(
                stream.name
            )

            stream.write(data)

        temporary_path.replace(path)

    finally:
        if (
            temporary_path is not None
            and temporary_path.exists()
        ):
            temporary_path.unlink()


def read_cached_schema(path):
    with path.open("rb") as stream:
        return stream.read(
            MAX_SCHEMA_BYTES + 1
        )


def process_schema(
    schema,
    source,
    output_directory,
    force_download=False
):
    schema_id = schema["id"]

    destination = (
        output_directory
        / schema["filename"]
    )

    url = build_download_url(
        source,
        schema
    )

    print(f"\n[{schema_id}]")

    hashes = None
    acquisition = "downloaded"

    # Existing files must pass the same
    # integrity checks as downloaded files.

    if (
        destination.is_file()
        and not force_download
    ):
        try:
            data = read_cached_schema(
                destination
            )

            hashes = verify_schema(
                data,
                schema
            )

            acquisition = "cache"

            print(
                "Using verified cached schema"
            )

        except (OSError, ValueError) as error:
            print(
                f"Cached schema rejected: {error}",
                file=sys.stderr
            )

    if hashes is None:
        print(f"Downloading: {url}")

        data = download_bytes(url)

        # Verify the original bytes before
        # publishing the downloaded file.

        hashes = verify_schema(
            data,
            schema
        )

        atomic_write(
            destination,
            data
        )

    sha256_pinned = (
        schema.get("sha256") is not None
    )

    print(
        f"Size: {hashes['size_bytes']} bytes"
    )

    print(
        f"Git blob SHA-1: "
        f"{hashes['git_blob_sha1']}"
    )

    print(
        f"SHA-256: {hashes['sha256']}"
    )

    print("Git blob verification: PASS")

    if sha256_pinned:
        print("Pinned SHA-256 verification: PASS")
    else:
        print(
            "SHA-256 calculated; "
            "no pinned SHA-256 available"
        )

    return {
        "id": schema_id,
        "game": schema["game"],
        "variant": schema["variant"],
        "source": schema["source"],
        "repository": source["repository"],
        "revision": source["revision"],
        "metadata_format": source["metadata_format"],
        "filename": schema["filename"],
        "url": url,
        "local_path": destination.as_posix(),
        "profile": schema["profile"],
        "acquisition": acquisition,
        "size_bytes": hashes["size_bytes"],
        "git_blob_sha1": hashes["git_blob_sha1"],
        "git_blob_verified": True,
        "sha256": hashes["sha256"],
        "sha256_pinned": sha256_pinned,
        "sha256_verified": sha256_pinned,
    }


def main():
    parser = argparse.ArgumentParser(
        description=(
            "Download and verify pinned "
            "REClone RSZ metadata sources"
        )
    )

    parser.add_argument(
        "--manifest",
        type=Path,
        default=DEFAULT_MANIFEST,
        help="Path to the schema manifest"
    )

    parser.add_argument(
        "--output",
        type=Path,
        help="Schema output directory"
    )

    parser.add_argument(
        "--report",
        type=Path,
        help="Download verification report"
    )

    parser.add_argument(
        "--schema",
        action="append",
        help=(
            "Download a specific schema ID. "
            "May be supplied multiple times."
        )
    )

    parser.add_argument(
        "--force",
        action="store_true",
        help="Download again instead of using cache"
    )

    args = parser.parse_args()

    try:
        manifest = load_manifest(
            args.manifest
        )

        args.output = validation_path(manifest, args.output, DEFAULT_OUTPUT)
        args.report = validation_path(manifest, args.report, DEFAULT_REPORT)
        sources = manifest["sources"]
        schemas = manifest["schemas"]

        if args.schema:
            available_ids = {
                schema["id"]
                for schema in schemas
            }

            requested_ids = set(
                args.schema
            )

            unknown_ids = (
                requested_ids
                - available_ids
            )

            if unknown_ids:
                raise ValueError(
                    "Unknown schema IDs: "
                    + ", ".join(sorted(unknown_ids))
                )

            schemas = [
                schema
                for schema in schemas
                if schema["id"] in requested_ids
            ]

        report_path = args.report.resolve()

        protected_paths = {
            args.manifest.resolve()
        }

        protected_paths.update(
            (
                args.output / schema["filename"]
            ).resolve()
            for schema in manifest["schemas"]
        )

        if report_path in protected_paths:
            raise ValueError(
                "Report path conflicts with schema "
                "or manifest file"
            )

        results = []

        print(
            "REClone Pinned Schema Downloader"
        )

        print(
            f"Selected schemas: {len(schemas)}"
        )

        for schema in schemas:
            source = sources[
                schema["source"]
            ]

            result = process_schema(
                schema,
                source,
                args.output,
                args.force
            )

            results.append(result)

        report = {
            "report_version": 1,
            "manifest_version": 1,
            "manifest": args.manifest.as_posix(),
            "schema_count": len(results),
            "schemas": results,
        }

        report_data = (
            json.dumps(
                report,
                indent=4,
                ensure_ascii=False
            )
            + "\n"
        ).encode("utf-8")

        atomic_write(
            args.report,
            report_data
        )

        print(
            "\nAll selected schema files "
            "passed integrity verification."
        )

        print(
            f"Verified schemas: {len(results)}"
        )

        print(
            f"Report: {args.report}"
        )

        return 0

    except (
        OSError,
        ValueError,
        KeyError,
        TypeError,
        RuntimeError
    ) as error:
        print(
            f"Schema download failed: {error}",
            file=sys.stderr
        )

        return 1


if __name__ == "__main__":
    sys.exit(main())
