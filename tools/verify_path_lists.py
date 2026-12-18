"""Exercise installed dictionaries against synthetic KPKA indexes (requires mmh3)."""

import argparse
import json
from pathlib import Path
import struct
import subprocess
import tempfile

import mmh3


def key(name):
    upper = mmh3.hash(name.upper().encode("utf-16le"), 0xffffffff, signed=False)
    lower = mmh3.hash(name.lower().encode("utf-16le"), 0xffffffff, signed=False)
    return upper << 32 | lower


def verify(cli, profile, row, archive):
    path = cli.parent / "resources/metadata" / row["list"]
    names = path.read_text(encoding="utf-8-sig").splitlines()
    count = len(names)
    if count != row["count"] or not all(n.startswith("natives/" + row["root"] + "/") for n in names):
        raise ValueError(f"{profile} count or root mismatch")
    with archive.open("wb") as stream:
        stream.write(struct.pack("<4sBBHII", b"KPKA", 4, 0, 0, count, 0))
        start = 16 + 48 * count
        keys = set()
        for i, name in enumerate(names):
            value = key(name)
            if value in keys:
                raise ValueError(f"{profile} duplicate hash for {name}")
            keys.add(value)
            stream.write(struct.pack("<6Q", value, start + i, 1, 1, 0, 0))
        stream.write(bytes(count))
    result = json.loads(subprocess.check_output(
        [cli, "resource", "inspect", names[0], "--profile", profile,
         "--pak", archive, "--bundled-names"], timeout=180))
    if (result["entry_count"] != count or result["duplicate_names"] or result["unmatched_names"]
            or result["entry"]["name_candidates"] != [names[0]]):
        raise ValueError(f"{profile} lookup mismatch")
    print(f"{profile} verified {count} paths")
    return count


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--cli", type=Path, required=True)
    parser.add_argument("--profile", action="append", help="Repeat to limit the run to selected profiles")
    args = parser.parse_args()
    cli = args.cli.resolve()
    rows = json.loads(subprocess.check_output([cli, "resource", "profiles"]))["profiles"]
    with tempfile.TemporaryDirectory() as temp:
        total = sum(verify(cli, p, rows[p], Path(temp) / "index.pak") for p in args.profile or rows)
    print(f"Verified {total} paths in synthetic indexes")


if __name__ == "__main__":
    main()
