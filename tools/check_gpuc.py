"""Experimental structural cross-check for one observed GCLO v5 layout.

This offline probe tests relationships inferred from one distinct file. It
does not register a loader, change format metadata or simulate cloth.
"""
import argparse
import json
import math
from pathlib import Path
import struct

LIMIT = 16 << 20


def require(ok, message):
    if not ok:
        raise ValueError(message)


def groups(rows, sizes):
    require(sum(sizes) == len(rows), "Group sizes do not cover the records")
    at = 0
    for size in sizes:
        seen = set()
        for row in rows[at:at+size]:
            for point in row:
                require(point not in seen, "Repeated control point in a group")
                seen.add(point)
        at += size


def probe(data):
    require(160 <= len(data) <= LIMIT, "Unsupported input size")
    header = struct.unpack_from("<4s11I", data)
    magic, points, triangles, links = header[:4]
    tri_groups, link_groups, pair_groups = header[8:11]
    require(magic == b"GCLO" and 3 <= points <= 1024 and 0 < triangles <= 65536
            and 0 < links <= 65536, "Unsupported GCLO counts")
    require(all(0 < n <= 256 for n in (tri_groups, link_groups, pair_groups)),
            "Unsupported group counts")
    point_at, link_at, tri_at, tg, lg, pg, pairs, tail, _, _ = struct.unpack_from("<10Q", data, 80)
    require(point_at == 160 and point_at + points*96 == link_at and
            link_at + links*12 == pairs and pairs + pair_groups*1024 <= tri_at and
            tri_at + triangles*4 == tg and tg + tri_groups*4 == lg and
            lg + link_groups*4 == pg and pg + pair_groups*4 <= tail <= len(data),
            "Inconsistent GCLO table extents")

    faces = []
    edges = set()
    for (word,) in struct.iter_unpack("<I", data[tri_at:tg]):
        face = tuple((word >> shift) & 1023 for shift in (0, 10, 20))
        require(word >> 30 == 0 and max(face) < points, "Invalid packed triangle")
        faces.append(face)
        for i in range(3):
            edges.add(tuple(sorted((face[i-1], face[i]))))
    groups(faces, struct.unpack_from(f"<{tri_groups}I", data, tg))

    endpoints = []
    ones = set()
    for a, b, distance, factor in struct.iter_unpack("<HHff", data[link_at:pairs]):
        require(a < points and b < points and a != b and math.isfinite(distance)
                and distance > 0 and 0 <= factor <= 1, "Invalid link")
        endpoints.append((a, b))
        if factor == 1:
            ones.add(tuple(sorted((a, b))))
    groups(endpoints, struct.unpack_from(f"<{link_groups}I", data, lg))
    known = set(endpoints)
    require(len(known) == links and edges == ones, "Link and triangle edges disagree")

    sizes = struct.unpack_from(f"<{pair_groups}I", data, pg)
    for i, size in enumerate(sizes):
        require(size <= 256, "Pair group too large")
        start = pairs + i*1024
        block = list(struct.iter_unpack("<HH", data[start:start+1024]))
        require(all(pair in known for pair in block[:size]) and
                all(pair == (65535, 65535) for pair in block[size:]), "Unexpected grouped pair")
        groups(block[:size], [size])
    return {"status": "experimental", "points": points, "triangles": triangles,
            "links": links, "unique_edges": len(edges), "grouped_pairs": sum(sizes)}


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("path", type=Path)
    path = parser.parse_args().path
    try:
        require(path.name.endswith(".gpuc.5") and not path.is_symlink() and path.is_file(),
                "Expected a regular .gpuc.5 file")
        with path.open("rb") as stream:
            print(json.dumps(probe(stream.read(LIMIT + 1))))
    except (ValueError, OSError) as exc:
        parser.error(str(exc))
