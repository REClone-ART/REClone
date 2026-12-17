"""Measure cross-source endpoint agreement without importing any parent links."""

import argparse
import json
from collections import Counter
from pathlib import Path

from compare_schemas import require_string, require_unsigned
from download_schemas import (
    DEFAULT_MANIFEST,
    DEFAULT_OUTPUT,
    load_manifest,
    read_cached_schema,
    verify_schema,
)
from schema_document import parse_class_id, read_classes


def index_classes(classes):
    identities = {}
    names = {}
    parents = {}
    for raw_id, record in classes.items():
        type_id = parse_class_id(raw_id)
        name = require_string(record["name"], "Class name")
        crc = record["crc"]
        crc = parse_class_id(crc) if isinstance(crc, str) else require_unsigned(crc, "CRC")
        if type_id in identities or (name and name in names):
            raise ValueError(f"Ambiguous class identity at {raw_id}")
        identities[type_id] = (name, crc)
        if name:
            names[name] = type_id
        if "parent" in record:
            parent = require_string(record["parent"], "Parent name")
            if not parent:
                raise ValueError(f"Empty parent at {raw_id}")
            parents[type_id] = parent
    return identities, names, parents


def compare_links(legacy, reasy):
    left, _, legacy_parents = legacy
    right, names, parents = reasy
    missing = 0
    matched = 0
    for child, name in parents.items():
        parent = names.get(name)
        if parent is None:
            missing += 1
        elif left.get(child) == right[child] and left.get(parent) == right[parent]:
            matched += 1
    return {
        "re_rsz_links": len(legacy_parents),
        "reasy_links": len(parents),
        "missing_reasy_targets": missing,
        "both_endpoints_match": matched,
        "endpoint_mismatch": len(parents) - missing - matched,
    }


def load_index(manifest, entry, directory, expected_format):
    source = manifest["sources"][entry["source"]]
    if source["metadata_format"] != expected_format or not entry.get("sha256"):
        raise ValueError("Expected a pinned input in the requested format")
    data = read_cached_schema(directory / entry["filename"])
    verify_schema(data, entry)
    return index_classes(read_classes(data, expected_format))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--re-rsz", type=Path, default=DEFAULT_OUTPUT)
    parser.add_argument("--reasy", type=Path, default=Path("validation/reasy/schemas"))
    args = parser.parse_args()
    legacy = load_manifest(DEFAULT_MANIFEST)
    reasy = load_manifest(DEFAULT_MANIFEST.with_name("reasy_manifest.json"))
    by_id = {entry["id"]: entry for entry in reasy["schemas"]}
    rows = {}
    totals = Counter()
    for entry in legacy["schemas"]:
        key = entry["id"]
        other = by_id.pop(key, None)
        if not other or any(entry[k] != other[k] for k in ("game", "variant")):
            parser.error(f"Missing or mismatched variant for {key}")
        row = compare_links(
            load_index(legacy, entry, args.re_rsz, "re_rsz_json"),
            load_index(reasy, other, args.reasy, "reasy_json"),
        )
        rows[key] = row
        totals.update(row)
    if by_id:
        parser.error(f"Unpaired REasy variants: {sorted(by_id)}")
    print(json.dumps({
        "re_rsz_sources": legacy["sources"],
        "reasy_sources": reasy["sources"],
        "variants": rows,
        "total": totals,
    }, indent=2))


if __name__ == "__main__":
    main()
