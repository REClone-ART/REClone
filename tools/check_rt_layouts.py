"""Offline structure checks limited to observed RE3 RT layouts. No engine registration."""
import argparse
from collections import Counter
import json
from pathlib import Path
import struct

LIMIT = 32 << 20


def require(condition, reason):
    if not condition:
        raise ValueError(reason)


def read(data, offset, fmt):
    record = struct.Struct("<" + fmt)
    require(0 <= offset <= len(data) - record.size, "Truncated record")
    return record.unpack_from(data, offset)


def check_module(data, model):
    # A byte count, a SPIR-V module, then the entry point as an ASCII C string.
    size, magic, version, _, bound, schema = read(data, 0, "6I")
    end = size + 4
    require(20 <= size and size % 4 == 0 and end < len(data), "Module length")
    require((magic, version, schema) == (0x07230203, 0x10000, 0) and bound, "Module header")
    suffix = data[end:]
    require(len(suffix) > 1 and suffix.isascii() and suffix.index(0) == len(suffix) - 1,
            "Entry point suffix")
    found = False
    pos = 24
    while pos < end:
        word, = read(data, pos, "I")
        stop = pos + (word >> 16) * 4
        require(pos < stop <= end, "Instruction length")
        if word & 0xffff == 15:  # OpEntryPoint
            require(stop >= pos + 16, "Short entry point")
            stage, entry = read(data, pos + 4, "II")
            if data.startswith(suffix, pos + 12, stop):
                require(stage == model and 0 < entry < bound, "Entry point model or ID")
                found = True
        pos = stop
    require(found, "Unmatched entry point")


def mmtr(data):
    magic, targets, count, start = read(data, 0, "4sHHQ")
    strings = 16 + targets * count * 264
    require((magic, targets) == (b"SDF\0", 5) and count and strings < start < len(data),
            "Expected five target tables")
    ranges = {}
    names = []
    for row in range(targets * count):
        target, index = divmod(row, count)
        at = 16 + row * 264
        name, *offsets = read(data, at, "8Q")
        if target == 0:
            require(strings <= name < start and data.find(b"\0", name, min(name + 1024, start)) > name,
                    "Missing program name")
            names.append(name)
        require(name == names[index], "Program order differs across targets")
        for slot, (offset, size) in enumerate(zip(offsets, read(data, at + 184, "7I"))):
            if offset == size == 0:
                continue
            require(start <= offset < offset + size <= len(data), "Invalid payload range")
            kind = "dxbc" if target < 4 else "spirv" if slot else "signature"
            description = (kind, slot if kind == "spirv" else None)
            require(ranges.setdefault((offset, size), description) == description, "Inconsistent alias")

    counts = Counter()
    cursor = start
    for (offset, size), (kind, slot) in sorted(ranges.items()):
        require(offset == cursor, "Gap or overlap in payloads")
        cursor += size
        payload = data[offset:cursor]
        if kind == "dxbc":
            require(read(payload, 0, "4s20xI") == (b"DXBC", size), "Container header")
        elif kind == "spirv":
            check_module(payload, slot - 1)
        counts[kind] += 1
    require(cursor == len(data), "Unreferenced tail")
    return {"targets": targets, "rows_per_target": count, "ranges": dict(counts)}


def joint(data, start, end):
    for pos in range(start, min(start + 1024, end - 1), 2):
        if data[pos:pos + 2] == b"\0\0":
            require(pos > start, "Empty joint name")
            return data[start:pos].decode("utf-16le")
    raise ValueError("Missing joint name terminator")


def chain(data):
    version, magic, table, count = read(data, 0, "I4s32xQ24xB")
    require((version, magic) == (46, b"chan") and table >= 73 and count, "Expected CHAIN.46 groups")
    total = 0
    previous_end = None
    for i in range(count):
        name, nodes, size = read(data, table + i * 88, "QQ4xB")
        require(table + count * 88 <= name < nodes and size and nodes + size * 80 <= len(data),
                "Invalid chain node range")
        require(previous_end is None or name == previous_end, "Unexpected node stride")
        joint(data, name, nodes)
        previous_end = nodes + size * 80
        total += size
    return {"groups": count, "nodes": total}


def jcns(data):
    require(read(data, 0, "I4s8xQ8x3Q8xQ") == (19, b"jcns", 48, 64, 1, 15, 80),
            "Expected one JCNS.19 type 15 table")
    table, count = read(data, 88, "Q50xH")
    end = table + count * 72
    require(160 <= table and count and end <= len(data), "Constraint output range")
    names = set()
    for i in range(count):
        name, = read(data, table + i * 72 + 16, "Q")
        require(name >= end, "Name inside table")
        names.add(joint(data, name, len(data)))
    return {"outputs": count, "distinct_joints": len(names)}


if __name__ == "__main__":
    probes = {"mmtr.2109101635": mmtr, "chain.46": chain, "jcns.19": jcns}
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("layout", choices=probes)
    parser.add_argument("file", type=Path)
    args = parser.parse_args()
    try:
        with args.file.open("rb") as stream:
            contents = stream.read(LIMIT + 1)
        require(len(contents) <= LIMIT, "Input exceeds research limit")
        print(json.dumps(probes[args.layout](contents)))
    except (OSError, ValueError) as error:
        parser.error(str(error))
