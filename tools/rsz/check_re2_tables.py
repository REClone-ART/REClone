"""Audit legacy RE2 container tables locally. Output counts only, never payloads."""

import argparse
from collections import Counter
import hashlib
import json
from pathlib import Path
import re
import struct

from schema_document import parse_class_id, read_classes, reject_duplicate_keys


RESOURCES = Path(__file__).resolve().parents[2] / "resources"
LIMIT = 64 * 1024 * 1024
MAX_DEPTH = 16
RSZ = struct.Struct("<4s5I3Q")
UVAR = struct.Struct("<I4s5QIHH")


def check(ok, reason):
    if not ok:
        raise ValueError(reason)


def pinned(root, name, pin, size_key):
    raw = (root / name).read_bytes()
    check(len(raw) == pin[size_key] and hashlib.sha256(raw).hexdigest() == pin["sha256"],
          "Bundled metadata mismatch")
    return raw


def load_manager_crcs(classes):
    path = Path(__file__).with_name("re2_manager_crcs.json")
    entries = json.loads(path.read_bytes(), object_pairs_hook=reject_duplicate_keys)
    check(isinstance(entries, dict) and len(entries) == 3, "Invalid RE2 manager CRC table")
    compatible = set()
    for key, entry in entries.items():
        type_id = parse_class_id(key)
        check(isinstance(entry, dict) and set(entry) == {"name", "schema_crc", "compatible_crc"}
              and type_id and key in classes
              and classes[key]["name"] == entry["name"] and classes[key]["crc"] == entry["schema_crc"],
              "RE2 manager entry disagrees with pinned schema")
        baseline = int(entry["schema_crc"], 16)
        alternate = parse_class_id(entry["compatible_crc"])
        check(alternate and alternate != baseline, "Invalid RE2 manager CRC")
        compatible.add((type_id, baseline, alternate))
    return frozenset(compatible)


def load_profile(*, include_manager_crcs=False):
    folder = RESOURCES / "format_profiles/re2"
    manifest = json.loads((folder / "manifest.json").read_bytes(), object_pairs_hook=reject_duplicate_keys)
    name = "file_extensions.json"
    raw = pinned(folder, name, manifest["files"][name], "size")
    data = json.loads(raw, object_pairs_hook=reject_duplicate_keys)
    versions = data["Versions"]
    check(versions == {k: v["Version"] for k, v in data["Info"].items()}, "Conflicting versions")
    check(all(versions[k] == v for k, v in dict(scn=19, pfb=16, wcc=2, uvar=2).items()),
          "Unsupported RE2 versions")
    folder = RESOURCES / "metadata"
    metadata = json.loads((folder / "manifest.json").read_bytes(), object_pairs_hook=reject_duplicate_keys)
    name = metadata["games"]["RE2"]["schema"]
    classes = read_classes(pinned(folder, name, metadata["files"][name], "bytes"), "reasy_json")
    schema = {parse_class_id(k): int(v["crc"], 16) for k, v in classes.items()}
    if include_manager_crcs:
        return versions, schema, load_manager_crcs(classes)
    return versions, schema


def read_rsz(data, schema, totals, depth=0, *, manager_crcs=()):
    check(depth <= MAX_DEPTH and len(data) >= RSZ.size, "Invalid RSZ extent or nesting")
    magic, version, objects, count, users, _, table, payload, refs = RSZ.unpack_from(data)
    check((magic, version) == (b"RSZ\0", 8), "Expected RSZ v8")
    check(RSZ.size + 4 * objects <= table and count > 0 and
          table + 8 * count <= refs <= refs + 24 * users <= payload <= len(data),
          "Invalid RSZ table ranges")
    check(struct.unpack_from("<II", data, table) == (0, 0), "Missing RSZ null instance")
    for (index,) in struct.iter_unpack("<I", data[RSZ.size:RSZ.size + 4 * objects]):
        check(0 < index < count, "Invalid object index")
    for type_id, crc in struct.iter_unpack("<II", data[table + 8:table + 8 * count]):
        baseline = schema.get(type_id)
        check(type_id and baseline is not None, "RE2 type or CRC mismatch")
        if baseline != crc:
            check((type_id, baseline, crc) in manager_crcs, "RE2 type or CRC mismatch")
            totals["compatible_manager_records"] += 1
    totals.update(rsz_blocks=1, instance_records=count - 1, embedded_rsz=users)
    # Older user data embeds child RSZ files. Bound every child to its own extent.
    end = refs + 24 * users
    for index, type_id, _, size, start in struct.iter_unpack("<4IQ", data[refs:end]):
        check(0 < index < count and struct.unpack_from("<I", data, table + 8 * index)[0] == type_id,
              "Invalid embedded RSZ owner")
        check(end <= start and start + size <= payload, "Invalid embedded RSZ range")
        end = start + size
        read_rsz(data[start:end], schema, totals, depth + 1)


def check_index(data, table, count, values, indices, width, field):
    check(UVAR.size <= values and values + count * width <= len(data) and
          UVAR.size <= indices and indices + count * 4 <= len(data), "Invalid UVAR index range")
    seen = set()
    for i, (row,) in enumerate(struct.iter_unpack("<I", data[indices:indices + count * 4])):
        check(row < count and row not in seen, "Invalid UVAR index permutation")
        seen.add(row)
        a, b = values + width * i, table + 48 * row + field
        check(data[a:a + width] == data[b:b + width], "UVAR index disagrees with record")


def read_uvar(data, totals, depth=0):
    check(depth <= MAX_DEPTH and len(data) >= UVAR.size, "Invalid UVAR extent or nesting")
    version, magic, strings, table, children, hashes, _, _, count, nested = UVAR.unpack_from(data)
    check((version, magic) == (2, b"uvar"), "Expected UVAR v2")
    check(count <= 32767 and nested <= 32767, "Unsupported UVAR count")
    check(not strings or UVAR.size <= strings <= len(data) - 2, "Invalid UVAR string offset")
    totals.update(uvar_blocks=1, variable_records=count, embedded_uvar=nested)
    if count:
        check(UVAR.size <= table and table + 48 * count <= hashes <= len(data) - 32,
              "Invalid UVAR table ranges")
        for i in range(count):
            name, value, expression = struct.unpack_from("<3Q", data, table + 48 * i + 16)
            for offset in (name, value, expression):
                check(not offset or UVAR.size <= offset < len(data), "Invalid UVAR record offset")
        guids, guid_map, names, name_map = struct.unpack_from("<4Q", data, hashes)
        check_index(data, table, count, guids, guid_map, 16, 0)
        check_index(data, table, count, names, name_map, 4, 44)
    if nested:
        end = hashes or len(data)
        check(UVAR.size <= children and children + 8 * nested <= end <= len(data),
              "Invalid UVAR child table")
        offsets = struct.unpack_from(f"<{nested}Q", data, children)
        check(children >= table + count * 48 and offsets[0] >= children + 8 * nested,
              "UVAR child overlaps table")
        for start, stop in zip(offsets, offsets[1:] + (end,)):
            check(start < stop <= end, "Invalid UVAR child range")
            read_uvar(data[start:stop], totals, depth + 1)


def load_dictionary():
    folder = RESOURCES / "metadata"
    pins = json.loads((folder / "ekey.json").read_bytes(), object_pairs_hook=reject_duplicate_keys)
    profile = pins["profiles"]["re2-legacy"]
    name = profile["list"]
    raw = pinned(folder, name, pins["files"][name], "bytes")
    names = {path.lower() for path in raw.decode("utf-8-sig").splitlines()}
    check(profile["root"] == "x64" and len(names) == profile["count"], "Unexpected RE2 dictionary")
    return names


def check_resources(data, offsets, end, versions, dictionary, totals):
    # SCN supplies a sequence of offsets. PFB supplies the first and then inline paths.
    cursor = 0
    budget = LIMIT
    for offset in offsets:
        if offset is not None:
            cursor = offset
        start = cursor
        while cursor + 2 <= end and cursor - start < 8192 and budget >= 2:
            cursor += 2
            budget -= 2
            if data[cursor - 2] == data[cursor - 1] == 0:
                break
        else:
            raise ValueError("Invalid resource path extent or budget exceeded")
        check(cursor > start + 2, "Empty resource path")
        # Never pass names from a game file to a filesystem API.
        raw = bytes(data[start:cursor - 2])
        name = raw.decode("utf-16le", errors="surrogatepass")
        if not name.isascii():
            totals["unlisted_resources"] += 1
            continue
        name = name.replace("\\", "/").lower()
        suffix = versions.get(name.rsplit(".", 1)[-1])
        candidate = "natives/x64/" + name
        if suffix is not None:
            candidate += f".{suffix}"
        totals["listed_resources" if candidate in dictionary else "unlisted_resources"] += 1


def inspect(kind, data, schema, totals, versions, dictionary, *, manager_crcs=()):
    if kind == "uvar":
        read_uvar(data, totals)
        return
    if kind == "scn":
        check(len(data) >= 64 and data[:4] == b"SCN\0", "Expected SCN.19")
        objects, resources, folders, users, prefabs, f, r, p, u, start = struct.unpack_from("<5I5Q", data, 4)
        end = 64 + objects * 32
        for offset, count, stride in ((f, folders, 8), (r, resources, 8), (p, prefabs, 8), (u, users, 16)):
            if count:
                check(end <= offset, "Overlapping SCN tables")
                end = offset + count * stride
        check(end <= start <= len(data), "Invalid SCN table ranges")
        if resources:
            def scene_offsets():
                for (offset,) in struct.iter_unpack("<Q", data[r:r + resources * 8]):
                    check(end <= offset < start, "Invalid SCN resource path offset")
                    yield offset
            check_resources(data, scene_offsets(), start, versions, dictionary, totals)
    elif kind == "pfb":
        check(len(data) >= 40 and data[:4] == b"PFB\0", "Expected PFB.16")
        objects, resources, refs, a, r, start = struct.unpack_from("<3I3Q", data, 4)
        end = 40 + objects * 12
        if refs:
            check(end <= a, "Overlapping PFB tables")
            end = a + refs * 16
        check(end <= start <= len(data), "Invalid PFB table ranges")
        if resources:
            # PFB.16 stores inline UTF-16 paths, unlike the offset table in SCN.19.
            check(end <= r and r + resources * 2 <= start and (start - r) % 2 == 0,
                  "Invalid PFB resource area")
            offsets = (r if i == 0 else None for i in range(resources))
            check_resources(data, offsets, start, versions, dictionary, totals)
    else:
        check(kind == "wcc", "Unknown container")
        start = 0
    # Only the outer SCN.19 and PFB.16 tables have evidence for these manager variants.
    read_rsz(data[start:], schema, totals, manager_crcs=manager_crcs if kind in ("scn", "pfb") else ())


def audit(paths):
    versions, schema, manager_crcs = load_profile(include_manager_crcs=True)
    dictionary = load_dictionary()
    seen = set()
    totals = Counter()
    for number, path in enumerate(paths, 1):
        try:
            # Browser downloads can insert a copy number before the last suffix.
            match = re.search(r"\.(scn|pfb|wcc|uvar)(?: \([0-9]+\))?\.([0-9]+)$", path.name.lower())
            check(match and match[2] == str(versions[match[1]]), "Unsupported RE2 suffix")
            check(not path.is_symlink() and path.is_file(), "Expected a regular file")
            with path.open("rb") as stream:
                raw = stream.read(LIMIT + 1)
            check(len(raw) <= LIMIT, "Sample exceeds 64 MiB")
            key = (match[1], hashlib.sha256(raw).digest())
            if key in seen:
                totals["duplicates"] += 1
                continue
            seen.add(key)
            inspect(match[1], memoryview(raw), schema, totals, versions, dictionary,
                    manager_crcs=manager_crcs)
            totals[match[1]] += 1
        except OSError:
            raise ValueError(f"Input {number} could not be read") from None
        except ValueError as exc:
            raise ValueError(f"Input {number} failed ({exc})") from None
    return dict(totals, unique_files=len(seen))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("samples", type=Path, nargs="+")
    try:
        print(json.dumps(audit(parser.parse_args().samples), sort_keys=True))
    except ValueError as exc:
        parser.error(str(exc))
