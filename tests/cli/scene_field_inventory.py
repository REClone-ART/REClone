"""Exercise supported layouts in the bundled RE3 schema using generated SCN.20 files."""

import argparse
from collections import Counter
import json
from pathlib import Path
import struct
import subprocess
import sys
import tempfile

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "tools/rsz"))
from check_scene_fields import field_schema, verify_trace


def supported(field):
    # No nested structure writer, malformed token or short U64 workaround.
    return (field["type"] not in ("Struct", " Quaternion")
            and (field["type"] != "U64" or field["size"] == 8))


def pack(classes):
    data = bytearray(struct.pack("<4s5I5Q", b"SCN\0", 0, 0, 0, 0, 0, 0, 0, 0, 0, 64))

    def align(boundary):
        data.extend(b"\xcd" * (-len(data) % boundary))

    count = 1 + len(classes)
    offset = (48 + count * 8 + 15) & ~15
    data.extend(struct.pack("<4s5I3QII", b"RSZ\0", 16, 0, count, 0, 0, 48, offset, 0, 0, 0))
    for key, cls in classes:
        data.extend(struct.pack("<II", key, int(cls["crc"], 16)))
    align(16)

    for _, cls in classes:
        for field in cls["fields"]:
            if field["array"]:
                align(4)
                data.extend(struct.pack("<I", 2))
            for i in range(2 if field["array"] else 1):
                align(field["align"])
                token = field["type"]
                if token in ("String", "Resource"):
                    raw = "Lamp 💡\0".encode("utf-16-le")
                    data.extend(struct.pack("<I", len(raw) // 2) + raw)
                elif token in ("Object", "UserData"):
                    data.extend(struct.pack("<I", 0))
                elif token == "Bool":
                    data.append(i)
                else:
                    data.extend(bytes([0x3e + i]) * field["size"])
    return bytes(data)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--cli", type=Path, required=True)
    cli = parser.parse_args().cli.resolve()
    schema = field_schema()
    classes = []
    skipped = []
    for key, cls in schema.items():
        if key and cls["fields"]:
            if all(supported(f) for f in cls["fields"]):
                classes.append((key, cls))
            else:
                skipped.append(cls["name"])

    totals = Counter()
    with tempfile.TemporaryDirectory() as tmp:
        path = Path(tmp) / "generated.scn.20"
        # Keep individual JSON reports small enough for routine CI.
        for start in range(0, len(classes), 1700):
            data = pack(classes[start:start + 1700])
            path.write_bytes(data)
            output = subprocess.check_output(
                [cli, "scene", "inspect", path, "--profile", "re3-legacy", "--fields"],
                timeout=150)
            totals.update(verify_trace(data, json.loads(output), schema))

    print(json.dumps(dict(generated_classes=len(classes), skipped=skipped, totals=totals)))
    if (len(classes), len(skipped), totals["field_count"], totals["value_count"],
            totals["opaque_count"]) != (13258, 8, 48267, 50734, 449):
        raise SystemExit("Generated coverage differs from the pinned RE3 inventory")


if __name__ == "__main__":
    main()
