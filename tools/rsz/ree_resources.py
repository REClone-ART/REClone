"""Import the pinned RE3 reference files offline and compare patch names without applying them."""

import argparse
import hashlib
import json
import shutil
import zipfile
from collections import Counter, defaultdict
from pathlib import Path
from tempfile import TemporaryDirectory

from download_schemas import DEFAULT_MANIFEST, load_manifest, read_cached_schema, verify_schema
from schema_document import read_classes, reject_duplicate_keys


REFERENCE = Path(__file__).resolve().parents[2] / "resources/format_profiles"
FILES = ("efx_structs.json", "file_extensions.json", "il2cpp_cache.json",
         "pfb_ref_props.json", "rsz_patch.json")


def load_pins():
    pins = json.loads((REFERENCE / "manifest.json").read_bytes(),
                      object_pairs_hook=reject_duplicate_keys)
    if pins["profile"] != "re3-legacy" or set(pins["files"]) != set(FILES):
        raise ValueError("Expected five RE3 non-RT resource pins")
    return pins


def verified(stream, name, pin):
    raw = stream.read(pin["size"] + 1)
    if len(raw) != pin["size"] or hashlib.sha256(raw).hexdigest() != pin["sha256"]:
        raise ValueError(f"{name}: size or SHA-256 mismatch")
    return raw


def read_archive(path, pins):
    # GitHub uses the branch or the commit as the top-level directory.
    # Never extract paths from the archive or follow links in resource-info.json.
    roots = ("REE-Lib-Resources-master", "REE-Lib-Resources-" + pins["revision"])
    with zipfile.ZipFile(path) as archive:
        members = archive.infolist()
        candidates = [r for r in roots if any(m.filename.startswith(r + "/re3/") for m in members)]
        if len(candidates) != 1:
            raise ValueError("Expected one REE-Lib-Resources RE3 folder")
        prefix = candidates[0] + "/re3/"
        result = {}
        for name in FILES:
            matches = [m for m in members if m.filename == prefix + name]
            pin = pins["files"][name]
            if len(matches) != 1 or matches[0].file_size != pin["size"]:
                raise ValueError(f"{name}: missing, duplicate or wrong size")
            with archive.open(matches[0]) as stream:
                result[name] = verified(stream, name, pin)
        return result


def read_cache(root, pins):
    result = {}
    for name in FILES:
        path = root / "re3" / name
        if not path.is_file() or path.is_symlink():
            raise ValueError(f"Expected regular file {path}")
        with path.open("rb") as stream:
            result[name] = verified(stream, name, pins["files"][name])
    return result


def import_references(root, pins, archive=None):
    if archive is None:
        files = read_cache(root, pins)
    else:
        files = read_archive(archive, pins)
    extensions = json.loads(files["file_extensions.json"], object_pairs_hook=reject_duplicate_keys)
    versions = {k: v["Version"] for k, v in extensions["Info"].items()}
    if extensions["Versions"] != versions or versions != pins["versions"]:
        raise ValueError("RE3 version map disagrees with the compiled profile")
    # In this specific snapshot the listed locales occur after .stm.
    # Retain exact physical spellings separately from version candidates.
    qualified = sorted(
        f"{ext}.{info['Version']}.stm" + ("" if tag == "stm" else "." + tag)
        for ext, info in extensions["Info"].items() for tag in info["Locales"]
    )
    if qualified != pins["qualified_suffixes"]:
        raise ValueError("RE3 qualified suffixes disagree with the compiled profile")
    if archive is not None:
        if root.exists():
            # A complete matching cache may be reused. Never repair in place.
            read_cache(root, pins)
        else:
            root.parent.mkdir(parents=True, exist_ok=True)
            with TemporaryDirectory(dir=root.parent) as temp:
                staged = Path(temp) / "references"
                (staged / "re3").mkdir(parents=True)
                for name, raw in files.items():
                    (staged / "re3" / name).write_bytes(raw)
                shutil.copyfile(REFERENCE / "LICENSE", staged / "LICENSE")
                read_cache(staged, pins)
                staged.rename(root)
    return json.loads(files["rsz_patch.json"], object_pairs_hook=reject_duplicate_keys)


def compare_names(patches, classes, details=False):
    """Match only the original name. Preserve repeated labels and replacement evidence."""
    records = defaultdict(list)
    for type_id, record in classes.items():
        if record["name"] in patches:
            records[record["name"]].append((type_id, record["fields"]))
    counts = Counter()
    rows = []
    for name, group in patches.items():
        matches = records[name]
        indices = defaultdict(list)
        if len(matches) == 1:
            for ordinal, field in enumerate(matches[0][1]):
                indices[field["name"]].append(ordinal)
        for index, patch in enumerate(group["FieldPatches"]):
            original = indices.get(patch["Name"], [])
            replacement = indices.get(patch.get("ReplaceName"), [])
            if len(matches) != 1:
                status = "ambiguous_class" if matches else "missing_class"
            elif original:
                status = "unique_name" if len(original) == 1 else "repeated_name"
            else:
                status = "replacement_only" if replacement else "missing_name"
            counts[status] += 1
            if details:
                rows.append({"class": name, "type_ids": [m[0] for m in matches],
                             "patch_index": index, "suggestion": patch, "status": status,
                             "original_ordinals": original, "replacement_ordinals": replacement})
    result = {"counts": dict(counts)}
    if details:
        result["fields"] = rows
    return result


def audit(catalog, patches, details=False):
    for name, manifest, directory, fmt in (
        ("RE_RSZ", DEFAULT_MANIFEST, "schemas", "re_rsz_json"),
        ("REasy", DEFAULT_MANIFEST.with_name("reasy_manifest.json"), "reasy/schemas", "reasy_json"),
    ):
        source = load_manifest(manifest)
        entry, = [e for e in source["schemas"] if e["id"] == "re3-legacy"]
        if source["sources"][entry["source"]]["metadata_format"] != fmt or not entry.get("sha256"):
            raise ValueError(f"Expected pinned {name} schema")
        raw = read_cached_schema(catalog / directory / entry["filename"])
        verify_schema(raw, entry)
        yield name, {"sha256": entry["sha256"],
                     **compare_names(patches, read_classes(raw, fmt), details)}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--archive", type=Path, help="GitHub ZIP to import. Omit to verify a local folder.")
    parser.add_argument("--root", type=Path, default=Path("validation/ree-lib"),
                        help="Folder containing re3/ (default: validation/ree-lib)")
    parser.add_argument("--catalog", type=Path, help="Compare names with both verified RE3 schemas")
    parser.add_argument("--details", action="store_true", help="Include every patch and field ordinal")
    args = parser.parse_args()
    if args.details and not args.catalog:
        parser.error("--details requires --catalog")
    try:
        pins = load_pins()
        patches = import_references(args.root, pins, args.archive)
        report = {"profile": pins["profile"], "revision": pins["revision"],
                  "verified_files": list(FILES), "versions": len(pins["versions"]),
                  "qualified_suffixes": len(pins["qualified_suffixes"]),
                  "patch_classes": len(patches), "patches_applied": 0}
        if args.catalog:
            report["name_comparison"] = dict(audit(args.catalog, patches, args.details))
    except (OSError, ValueError, RuntimeError, zipfile.BadZipFile) as exc:
        parser.error(str(exc))
    print(json.dumps(report, indent=2))


if __name__ == "__main__":
    main()
