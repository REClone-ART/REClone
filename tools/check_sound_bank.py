"""Check the observed four-chunk BNK.2 layout and direct embedded play events offline."""
import argparse
import json
from pathlib import Path
import struct

LIMIT = 32 << 20
MAX_RECORDS = 100_000


def require(condition, reason):
    if not condition:
        raise ValueError(reason)


def chunks(data):
    pos = 0
    result = {}
    for expected in (b"BKHD", b"DIDX", b"DATA", b"HIRC"):
        require(pos + 8 <= len(data), "Truncated chunk header")
        tag, size = struct.unpack_from("<4sI", data, pos)
        pos += 8
        require(tag == expected and size <= len(data) - pos, "Unexpected or truncated chunk")
        result[tag] = data[pos:pos + size]
        pos += size
    require(pos == len(data), "Unexpected trailing bytes")
    return result


def media_index(index, data):
    require(0 < len(index) <= 12 * MAX_RECORDS and len(index) % 12 == 0, "Invalid DIDX size")
    sizes = {}
    ranges = []
    for source, start, size in struct.iter_unpack("<III", index):
        require(source not in sizes, "Duplicate media ID")
        require(12 <= size <= len(data) - start, "Invalid DATA range")
        header = struct.unpack_from("<4sI4s", data, start)
        require(header == (b"RIFF", size - 8, b"WAVE"), "Invalid embedded WAVE envelope")
        ranges.append((start, start + size))
        sizes[source] = size
    ranges.sort()
    require(all(a[1] <= b[0] for a, b in zip(ranges, ranges[1:])), "Overlapping media")
    return sizes


def hierarchy(data):
    require(len(data) >= 4, "Missing HIRC count")
    count, = struct.unpack_from("<I", data)
    require(0 < count <= min(MAX_RECORDS, (len(data) - 4) // 9), "Invalid HIRC count")
    pos = 4
    objects = {}
    for _ in range(count):
        require(pos + 9 <= len(data), "Truncated HIRC header")
        kind, size, ident = struct.unpack_from("<BII", data, pos)
        pos += 5  # Object length includes its ID.
        require(4 <= size <= len(data) - pos, "Invalid HIRC span")
        key = (kind, ident)
        require(key not in objects, "Duplicate HIRC identity")
        objects[key] = data[pos + 4:pos + size]
        pos += size
    require(pos == len(data), "Unexpected HIRC tail")
    return objects


def inspect(raw):
    require(len(raw) <= LIMIT, "Bank exceeds probe limit")
    bank = chunks(memoryview(raw))
    header = bank[b"BKHD"]
    require(len(header) == 32 and struct.unpack_from("<I", header)[0] == 132,
            "Expected a 32-byte v132 bank header")
    sizes = media_index(bank[b"DIDX"], bank[b"DATA"])
    objects = hierarchy(bank[b"HIRC"])
    events = []
    for (kind, ident), event in objects.items():
        if kind != 4:
            continue
        # The one-action count fits in one byte. Reject other event graphs.
        require(len(event) == 5 and event[0] == 1, "Expected a single-action event")
        action_id, = struct.unpack_from("<I", event, 1)
        action = objects.get((3, action_id))
        require(action is not None and len(action) >= 6, "Missing or short action")
        opcode, target = struct.unpack_from("<HI", action)
        require(opcode == 0x0403, "Unsupported action")
        sound = objects.get((2, target))
        require(sound is not None and len(sound) >= 14, "Missing or short sound")
        storage, source, size = struct.unpack_from("<BII", sound, 4)
        require(storage == 0 and sizes.get(source) == size, "Unresolved embedded source")
        events.append({"event": ident, "action": action_id, "sound": target, "source": source})
    require(events, "No direct events")
    return {"version": 132, "objects": len(objects), "media": len(sizes),
            "media_bytes": sum(sizes.values()), "direct_events": events}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("bank", type=Path)
    args = parser.parse_args()
    try:
        with args.bank.open("rb") as stream:
            print(json.dumps(inspect(stream.read(LIMIT + 1)), indent=2))
    except (ValueError, OSError) as exc:
        parser.error(str(exc))


if __name__ == "__main__":
    main()
