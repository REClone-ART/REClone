"""Identify local RSZ metadata by content and optionally populate the offline cache."""

import argparse
import hashlib
import json
import os
import sys
from pathlib import Path

from schema_document import parse_class_id, read_classes, reject_duplicate_keys
from download_schemas import (
    DEFAULT_MANIFEST,
    DEFAULT_OUTPUT,
    MAX_SCHEMA_BYTES,
    load_manifest,
    read_cached_schema,
    validation_path,
    verify_schema,
)


MANIFESTS = (
    DEFAULT_MANIFEST,
    DEFAULT_MANIFEST.with_name("reasy_manifest.json"),
    DEFAULT_MANIFEST.with_name("reasy_research_manifest.json"),
)


def load_pins(paths=MANIFESTS):
    pins = {}
    destinations = set()
    for path in paths:
        manifest = load_manifest(path)
        directory = validation_path(manifest, None, DEFAULT_OUTPUT).relative_to("validation")
        for entry in manifest["schemas"]:
            source = manifest["sources"][entry["source"]]
            digest = entry["sha256"]
            target = directory / entry["filename"]
            if digest in pins or target in destinations:
                raise ValueError(f"Ambiguous catalog pin or target for {target}")
            pins[digest] = (entry, source, target)
            destinations.add(target)
    return pins


def candidates(roots):
    def fail(error):
        raise error

    for root in roots:
        if not root.is_dir():
            raise ValueError(f"Expected a local directory at {root}")
        for folder, dirs, files in os.walk(root, onerror=fail, followlinks=False):
            dirs.sort()
            for name in sorted(files):
                path = Path(folder) / name
                if (path.suffix.lower() in {".json", ".txt"}
                        and not path.is_symlink() and path.is_file()):
                    yield path


def discover(roots, pins):
    found = {}
    skipped = []
    for path in candidates(roots):
        if path.stat().st_size > MAX_SCHEMA_BYTES:
            skipped.append({"path": str(path), "reason": "oversize"})
            continue
        data = read_cached_schema(path)
        digest = hashlib.sha256(data).hexdigest()
        if digest not in pins:
            skipped.append({"path": str(path), "reason": "unrecognized", "sha256": digest})
            continue
        entry, source, target = pins[digest]
        verify_schema(data, entry)
        if digest in found:
            found[digest]["duplicates"].append(str(path))
            continue
        found[digest] = {
            "path": str(path), "duplicates": [], "cache_path": target.as_posix(),
            "id": entry["id"], "repository": source["repository"],
            "revision": source["revision"], "metadata_format": source["metadata_format"],
            "profile": entry["profile"], "validation_status": entry["validation_status"],
            "sha256": digest, "git_blob_sha1": entry["git_blob_sha1"],
            "size_bytes": len(data),
        }
    return found, skipped


def install(found, pins, root):
    # Check every existing destination before adding anything. Re-read and
    # authenticate source bytes just before copying. Never overwrite a file.
    pending = []
    root = root.resolve()
    for digest, match in found.items():
        entry, _, target = pins[digest]
        dest = root / target
        if dest.resolve() != dest:
            raise ValueError(f"Refusing a redirected cache path at {dest}")
        if dest.exists():
            verify_schema(read_cached_schema(dest), entry)
        else:
            pending.append((Path(match["path"]), dest, entry))

    for path, dest, entry in pending:
        data = read_cached_schema(path)
        verify_schema(data, entry)
        dest.parent.mkdir(parents=True, exist_ok=True)
        stream = dest.open("xb")
        try:
            with stream:
                stream.write(data)
        except OSError:
            dest.unlink(missing_ok=True)
            raise


def check_candidates(path, found, pins):
    """Report evidence-backed proposals without changing any registry or file."""
    sidecar = json.loads(path.read_text(encoding="utf-8"), object_pairs_hook=reject_duplicate_keys)
    if (not isinstance(sidecar, dict) or set(sidecar) != {"sha256", "candidates"}
            or not isinstance(sidecar["candidates"], list) or not sidecar["candidates"]):
        raise ValueError("Expected a schema digest and a nonempty candidate list")
    digest = sidecar["sha256"]
    if digest not in found:
        raise ValueError("Candidate schema is absent or unverified")
    entry, source, _ = pins[digest]
    data = read_cached_schema(Path(found[digest]["path"]))
    verify_schema(data, entry)
    classes = read_classes(data, source["metadata_format"],
                           research=entry["validation_status"] == "experimental")
    seen = set()
    for row in sidecar["candidates"]:
        if not isinstance(row, dict) or set(row) != {
            "type_id", "crc", "field_index", "expected_field", "candidate_type", "evidence"
        }:
            raise ValueError("Incomplete or unexpected candidate properties")
        key, index = row["type_id"], row["field_index"]
        parse_class_id(key)
        record = classes.get(key)
        if (record is None or type(row["crc"]) is not type(record["crc"])
                or row["crc"] != record["crc"] or type(index) is not int
                or not 0 <= index < len(record["fields"])):
            raise ValueError("Candidate class, CRC or field index mismatch")
        if (key, index) in seen:
            raise ValueError("Duplicate candidate target")
        seen.add((key, index))
        field = record["fields"][index]
        # Compare all properties and distinguish JSON booleans from integers.
        if json.dumps(row["expected_field"], sort_keys=True) != json.dumps(field, sort_keys=True):
            raise ValueError("Candidate field descriptor mismatch")
        if (any(not isinstance(row[k], str) or not row[k].strip()
                for k in ("candidate_type", "evidence")) or row["candidate_type"] == field["type"]):
            raise ValueError("A different proposed type and supporting evidence are required")
    return sidecar


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("folders", nargs="+", type=Path, help="Local dump directories")
    parser.add_argument("--install", type=Path, metavar="CACHE",
                        help="Copy verified originals to a validation directory")
    parser.add_argument("--require", choices=("reasy", "all"),
                        help="Require every selected pin before installation")
    parser.add_argument("--corrections", type=Path, metavar="JSON",
                        help="Check a separate candidate list for review only")
    args = parser.parse_args(argv)
    try:
        pins = load_pins()
        found, skipped = discover(args.folders, pins)
        missing = [
            target.as_posix() for digest, (_, source, target) in pins.items()
            if digest not in found and (args.require == "all" or
                (args.require == "reasy" and source["metadata_format"] == "reasy_json"))
        ]
        proposals = check_candidates(args.corrections, found, pins) if args.corrections else None
        success = bool(found) and not missing
        if success and args.install:
            install(found, pins, args.install)
        print(json.dumps({
            "matched": len(found), "missing_required": missing,
            "schemas": list(found.values()), "skipped": skipped,
            "review_only": proposals,
        }, indent=2))
        return 0 if success else 1
    except (OSError, KeyError, TypeError, ValueError) as error:
        print(f"Metadata catalog failed. {error}", file=sys.stderr)
        return 1


if __name__ == "__main__":
    sys.exit(main())
