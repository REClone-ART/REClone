"""
Acquire pinned REasy RSZ metadata snapshots.

Modern schemas are stored separately from the
validated legacy RE_RSZ metadata sources.

This tool verifies source integrity only.
It does not establish schema or binary compatibility.
"""

import argparse
import json
import sys

from pathlib import Path

from download_schemas import (
    atomic_write,
    calculate_hashes,
    download_bytes,
    read_cached_schema,
)


REPOSITORY = "seifhassine/REasy"

REVISION = (
    "51336e71740970d350af1a2827ce82d8bdfaf2da"
)

SOURCE_DIRECTORY = "resources/data/dumps"

RAW_BASE_URL = (
    "https://raw.githubusercontent.com/"
    + REPOSITORY
    + "/"
    + REVISION
    + "/"
    + SOURCE_DIRECTORY
)

LFS_BASE_URL = (
    "https://media.githubusercontent.com/media/"
    + REPOSITORY
    + "/"
    + REVISION
    + "/"
    + SOURCE_DIRECTORY
)

OUTPUT_DIRECTORY = Path(
    "validation/reasy/full"
)

REPORT_PATH = Path(
    "validation/reasy/download-report.json"
)


# filename, expected size in bytes, Git blob SHA-1
#
# These values originate from the pinned upstream
# GitHub directory inventory.

SCHEMAS = (
    (
        "rszdd2.json",
        55019481,
        "9379598c35fa15a5e77903e3b36f14dfa999e38f",
    ),
    (
        "rszdmc5.json",
        21069679,
        "ddb421f2cc4cd49217366e16fdbbeae71bbc5045",
    ),
    (
        "rszdrdr.json",
        26834901,
        "35848fc504309e8b8a83bc1be3eb37689764ff1d",
    ),
    (
        "rszkunitsugami.json",
        25955391,
        "cabeb54856e7aaf914dbcd8453f02341e133f3e6",
    ),
    (
        "rszmhrise.json",
        74146456,
        "f1615782296760966c4805ff9ca3620af53f4b14",
    ),
    (
        "rszmhst3.json",
        36222868,
        "997e9e08c8ded827cb180db89c2b3df4ef45b48f",
    ),
    (
        "rszmhwa.json",
        114505384,
        "8edacc28b15291dfc93e0c9f557ec1aaf837abf0",
    ),
    (
        "rszmhwilds.json",
        103970298,
        "ed20b5df5ae04cc3d909553ac55e56988e9337ab",
    ),
    (
        "rszo2.json",
        16184946,
        "f44c0c47fdf50ab6bea2a34dad1174028a1b6a67",
    ),
    (
        "rszoniwots.json",
        50697713,
        "1045ce75194dc0f88588bb271ea2f595e06faf9c",
    ),
    (
        "rszpragmata.json",
        30586476,
        "c1797d357ef28b2d777755b26ded7c9ee5f261fb",
    ),
    (
        "rszre2.json",
        16224978,
        "fb69ba29c7eac3955c091f0eba01d67a11f9cd73",
    ),
    (
        "rszre2rt.json",
        21291559,
        "b7f475dbd90fe63e16edeae0837b4539d2cd0d6e",
    ),
    (
        "rszre3.json",
        22099685,
        "72c44aeb4abeebb114805acddccc73f22b00e764",
    ),
    (
        "rszre3rt.json",
        23739720,
        "570345b059b8266346745672485498d345b4c7aa",
    ),
    (
        "rszre4.json",
        42304152,
        "2de7245b07c4791f8c69312a630f43a4f6338181",
    ),
    (
        "rszre7.json",
        14246102,
        "1540ee61161b6dba94b57372cbce9e5a75bee3c1",
    ),
    (
        "rszre7rt.json",
        20381778,
        "58207943a42f3a0ede0cf10c220fee8c0cae5b2c",
    ),
    (
        "rszre8.json",
        27367426,
        "a9869e1397dce4410d05a71f28e723cbc56a6b73",
    ),
    (
        "rszre9.json",
        43273203,
        "19cd5ddc57111270d569d97f8867f600f5b06898",
    ),
    (
        "rszreresistance.json",
        25296775,
        "d571ec94fa5acfcff85f245fc39903faf147be4e",
    ),
    (
        "rszsf6.json",
        51631806,
        "e244308331de4f36434783c8ad1d1c961d62bc09",
    ),
)


# Git LFS payload identity.
#
# The Git blob SHA-1 refers to the LFS pointer,
# not the expanded JSON payload.

LFS_OBJECTS = {
    "rszmhwa.json": (
        "35f4646eafb9bce56d62fa6840f729997"
        "14edfdea93e21fcd9b141bc6f9c2df9"
    )
}


def verify_payload(
    data,
    filename,
    expected_size,
    expected_git_blob,
):
    if len(data) != expected_size:
        raise ValueError(
            f"{filename}: Size mismatch. "
            f"Expected {expected_size}, "
            f"received {len(data)}"
        )

    hashes = calculate_hashes(data)

    lfs_sha256 = LFS_OBJECTS.get(filename)

    if lfs_sha256 is not None:
        pointer = (
            "version https://git-lfs.github.com/spec/v1\n"
            f"oid sha256:{lfs_sha256}\n"
            f"size {expected_size}\n"
        ).encode("ascii")

        pointer_hashes = calculate_hashes(pointer)

        if (
            pointer_hashes["git_blob_sha1"]
            != expected_git_blob
        ):
            raise ValueError(
                f"{filename}: LFS pointer hash mismatch"
            )

        if hashes["sha256"] != lfs_sha256:
            raise ValueError(
                f"{filename}: LFS payload SHA-256 mismatch"
            )

    elif (
        hashes["git_blob_sha1"]
        != expected_git_blob
    ):
        raise ValueError(
            f"{filename}: Git blob hash mismatch"
        )

    return hashes


def acquire_schema(
    entry,
    force=False,
):
    filename, expected_size, expected_git_blob = entry

    destination = OUTPUT_DIRECTORY / filename

    is_lfs = filename in LFS_OBJECTS

    base_url = (
        LFS_BASE_URL
        if is_lfs
        else RAW_BASE_URL
    )

    url = f"{base_url}/{filename}"

    print(f"\n[{filename}]")

    hashes = None
    acquisition = "downloaded"

    if destination.is_file() and not force:
        try:
            data = read_cached_schema(destination)

            hashes = verify_payload(
                data,
                filename,
                expected_size,
                expected_git_blob,
            )

            acquisition = "cache"

            print("Using verified cached schema")

        except (OSError, ValueError) as error:
            print(
                f"Cached schema rejected: {error}",
                file=sys.stderr,
            )

    if hashes is None:
        print(f"Downloading: {url}")

        data = download_bytes(url)

        hashes = verify_payload(
            data,
            filename,
            expected_size,
            expected_git_blob,
        )

        atomic_write(destination, data)

    print(f"Size: {hashes['size_bytes']} bytes")

    print(f"SHA-256: {hashes['sha256']}")

    print("Source integrity verification: PASS")

    return {
        "filename": filename,
        "repository": REPOSITORY,
        "revision": REVISION,
        "source_directory": SOURCE_DIRECTORY,
        "representation": "full",
        "url": url,
        "local_path": destination.as_posix(),
        "acquisition": acquisition,
        "size_bytes": hashes["size_bytes"],
        "upstream_git_blob_sha1": expected_git_blob,
        "git_blob_represents": (
            "lfs_pointer" if is_lfs else "json_payload"
        ),
        "payload_git_blob_sha1": hashes["git_blob_sha1"],
        "payload_sha256": hashes["sha256"],
        "lfs": is_lfs,
        "expected_lfs_sha256": LFS_OBJECTS.get(filename),
        "integrity_verified": True,
        "schema_compatibility_verified": False,
        "binary_compatibility_verified": False,
    }


def main():
    parser = argparse.ArgumentParser(
        description="Acquire pinned REasy RSZ metadata"
    )

    parser.add_argument(
        "--schema",
        action="append",
        choices=[entry[0] for entry in SCHEMAS],
        help="Select specific schema filenames",
    )

    parser.add_argument(
        "--force",
        action="store_true",
        help="Download again instead of using cache",
    )

    args = parser.parse_args()

    selected = set(args.schema or [])

    entries = [
        entry
        for entry in SCHEMAS
        if not selected or entry[0] in selected
    ]

    try:
        # Never leave an old success report after
        # an incomplete acquisition run.

        REPORT_PATH.unlink(missing_ok=True)

        print("REClone REasy Schema Acquisition")
        print(f"Repository: {REPOSITORY}")
        print(f"Revision: {REVISION}")
        print(f"Selected schemas: {len(entries)}")

        results = []

        for entry in entries:
            result = acquire_schema(
                entry,
                force=args.force,
            )

            results.append(result)

        total_bytes = sum(
            result["size_bytes"]
            for result in results
        )

        report = {
            "report_version": 1,
            "repository": REPOSITORY,
            "revision": REVISION,
            "representation": "full",
            "available_schema_count": len(SCHEMAS),
            "verified_schema_count": len(results),
            "total_bytes": total_bytes,
            "complete_inventory_acquired": (
                len(results) == len(SCHEMAS)
            ),
            "schemas": results,
        }

        report_bytes = (
            json.dumps(report, indent=4) + "\n"
        ).encode("utf-8")

        atomic_write(
            REPORT_PATH,
            report_bytes,
        )

        print("\nAcquisition summary")

        print(
            f"Verified schemas: "
            f"{len(results)}/{len(entries)}"
        )

        print(f"Total bytes: {total_bytes}")

        print(f"Report: {REPORT_PATH}")

        return 0

    except (OSError, ValueError, RuntimeError) as error:
        print(
            f"Acquisition failed: {error}",
            file=sys.stderr,
        )

        return 1


if __name__ == "__main__":
    sys.exit(main())
