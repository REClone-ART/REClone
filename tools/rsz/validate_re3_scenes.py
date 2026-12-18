"""Inspect a private SCN.20 folder offline. Print a local JSON report only."""

import argparse
import hashlib
import json
import os
import struct
import subprocess
import sys
from collections import Counter
from pathlib import Path

from check_scene_fields import field_schema, verify_trace
from compare_parent_links import load_index
from download_schemas import DEFAULT_MANIFEST, load_manifest


def load_catalog(root):
    # Load each verified non-RT inventory just once across the entire folder.
    for name, manifest, directory, fmt in (
        ("REasy", DEFAULT_MANIFEST.with_name("reasy_manifest.json"),
         root / "reasy/schemas", "reasy_json"),
        ("RE_RSZ", DEFAULT_MANIFEST, root / "schemas", "re_rsz_json"),
    ):
        source = load_manifest(manifest)
        entry, = [e for e in source["schemas"] if e["id"] == "re3-legacy"]
        identities, _, _ = load_index(source, entry, directory, fmt)
        yield name, identities


def scenes(root):
    def fail(error):
        raise error

    for folder, dirs, names in os.walk(root, onerror=fail, followlinks=False):
        dirs.sort()
        for name in sorted(names):
            if name.lower().endswith(".scn.20"):
                path = Path(folder) / name
                if path.is_symlink() or not path.is_file():
                    raise ValueError(f"Expected a regular scene file at {path}")
                yield path


def digest(path):
    result = hashlib.sha256()
    with path.open("rb") as stream:
        while chunk := stream.read(1024 * 1024):
            result.update(chunk)
    return result.hexdigest()


def inspect(cli, path, catalog, schema=None):
    if path.stat().st_size > 64 * 1024 * 1024:
        raise ValueError("File exceeds the inspector budget")
    before = digest(path)
    command = [cli, "scene", "inspect", path, "--profile", "re3-legacy", "--json"]
    if schema is not None:
        command.append("--fields")
    result = subprocess.run(command, capture_output=True, timeout=120)
    if before != digest(path):
        raise ValueError("Scene changed during inspection")
    if result.returncode and not (result.returncode == 3 and schema is not None):
        raise ValueError(result.stderr.decode("utf-8", "replace").strip() or "Inspector failed")
    report = json.loads(result.stdout)
    if not report["bytes_preserved"] or report["sha256"] != before:
        raise ValueError("Retained scene bytes failed verification")

    with path.open("rb") as stream:
        magic, objects, resources, folders, prefabs, userdata, base = struct.unpack(
            "<4s5I32xQ", stream.read(64))
    counts = report["counts"]
    expected = (objects, resources, folders, prefabs, userdata)
    if (magic != b"SCN\0" or base != report["file_offsets"]["rsz"]
            or expected != tuple(counts[k] for k in (
                "game_objects", "resources", "folders", "prefabs", "userdata"))):
        raise ValueError("Scene header disagrees with the CLI report")

    rows = report["rsz"]["instances"][1:]
    counts["non_null_instances"] = len(rows)
    if schema is not None:
        status = report["catalog"]["status"]
        if status == "no-evidence" and not rows and report["rsz"]["payload_size"] == 0:
            counts["empty_scenes"] = 1
        elif status == "non-rt-candidate" and not result.returncode:
            data = path.read_bytes()
            if hashlib.sha256(data).hexdigest() != before:
                raise ValueError("Scene changed before field verification")
            counts.update(verify_trace(data, report, schema))
            counts["verified_field_traces"] = 1
        else:
            raise ValueError(f"Field decoding unavailable for {status}")
    mismatches = {
        source: sum(
            identities.get(int(row["type_id"], 16), (None, None))[1] != int(row["crc"], 16)
            for row in rows
        )
        for source, identities in catalog.items()
    }
    return {"sha256": before, "counts": counts, "mismatches": mismatches}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("folder", type=Path)
    parser.add_argument("--cli", required=True, type=Path)
    parser.add_argument("--catalog", type=Path, help="Cache containing both non-RT RE3 pins")
    parser.add_argument("--fields", action="store_true",
                        help="Verify bundled RE3 field values against the original scene bytes")
    args = parser.parse_args()
    if not args.folder.is_dir() or not args.cli.is_file():
        parser.error("Provide a scene directory and a built CLI executable")
    totals = Counter()
    files = []
    failed = 0
    try:
        catalog = dict(load_catalog(args.catalog)) if args.catalog else {}
        schema = field_schema() if args.fields else None
        for path in scenes(args.folder):
            row = {"file": path.relative_to(args.folder).as_posix()}
            try:
                row.update(inspect(args.cli.resolve(), path, catalog, schema))
                totals.update(row["counts"])
                if any(row["mismatches"].values()):
                    failed += 1
            except (OSError, ValueError, KeyError, struct.error, subprocess.TimeoutExpired) as error:
                row["error"] = str(error)
                failed += 1
            files.append(row)
    except (OSError, ValueError, KeyError) as error:
        parser.error(str(error))
    print(json.dumps({"scene_count": len(files), "failed": failed,
                      "checked_sources": sorted(catalog), "totals": totals, "files": files},
                     indent=2))
    return 0 if files and not failed else 1


if __name__ == "__main__":
    sys.exit(main())
