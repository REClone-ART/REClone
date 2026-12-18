"""Pack RE3 SCN.20 controls independently of the schema loader and decoder."""

import argparse
import hashlib
import json
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import unittest

from resource_tests import pak
from scene_inspector_tests import empty_scene, scene

TOOLS = Path(__file__).resolve().parents[2] / "tools/rsz"
sys.path.insert(0, str(TOOLS))
from check_scene_fields import field_schema, verify_trace


def field_scene(base=0x97e, fov=63.5):
    # No schema-driven writing. Independently specified IDs, values and widths.
    # Object-table order intentionally differs from instance order.
    ids = [
        (0, 0), (0xaea2d9cc, 0x0eadf2b7), (0xc902a417, 0x76c2780f),
        (0xdfac3046, 0x68096f8c), (0x04a26743, 0xb1ec747d),
        (0xd0742287, 0x43607f87), (0xb4cfb086, 0xfccb1678),
        (0x13f6424f, 0xa88692d9), (0x175cf5fd, 0xf6b51a67),
        (0x1b145022, 0x7362d4d3), (0x76a7565b, 0xa614018c),
        (0x1013c73b, 0x2b0dfbee),
    ]
    buf = bytearray(base)
    struct.pack_into("<4s5I5Q", buf, 0, b"SCN\0", 1, 0, 1, 0, 0, 96, 0, 0, 0, base)
    struct.pack_into("<16siihHi", buf, 64, bytes(range(16)), 0, 4, 3, 0, -1)
    struct.pack_into("<ii", buf, 96, 4, -1)
    text = "target.user\0".encode("utf-16le")
    start = (base + 192 + len(text) + 15) & ~15
    buf += struct.pack("<4s5I3Q5I", b"RSZ\0", 16, 5, len(ids), 1, 0, 80,
                       start - base, 176, 2, 3, 4, 5, 1)
    buf += bytes(12) + b"".join(struct.pack("<II", *pair) for pair in ids)
    buf += struct.pack("<IIQ", 6, 0x9032, 192) + text
    buf += bytes(start - len(buf))

    def string(value):
        raw = (value + "\0").encode("utf-16le")
        return struct.pack("<I", len(raw) // 2) + raw

    # Folder 0..31, GameObject 32..55, padding 56..63. All offsets are
    # payload-relative. Keep nonzero alignment bytes and vector fourth lanes.
    data = bytearray(string("Lab") + struct.pack("<I3B", 0, 1, 0, 1) + b"\xae")
    data += string("A.B")  # 12 bytes
    data += string("C📷") + struct.pack("<I2B2sf", 0, 0, 1, b"\xfa\xfb", 2.5)
    assert len(data) == 56
    data += b"\xbc" * 8
    data += struct.pack("<12f", 4, -7, 1.5, 99, 0, 1, 0, 0, 2, 3, 4, 101)
    data += string("Arm") + bytes([1, 0, 0xaa, 0x55])
    assert len(data) == 128
    data += struct.pack("<3fB3x2fiB", fov, 0.125, 1024, 1, 1.5, 16, -2, 0)
    # ToneMapping has two different EchoPrevRate values at ordinals 20 and 24.
    data += b"\x01\x00\x00" + struct.pack("<8f2i7f", *range(1, 18))
    data += struct.pack("<IB3xf3i5f", 0, 1, 0.125, 1, 2, 3, 0.875, 4, 5, 6, 7)
    assert len(data) == 272
    data += bytes(range(16))
    # External instance 6 occupies no inline bytes. UserData references it.
    data += struct.pack("<II", 6, 2) + string("xx") + b"\xde\xad" + string("tex")
    assert len(data) == 320
    data += struct.pack("<I12x8f", 2, 1, 2, 3, 90, 4, 5, 6, 91)
    data += struct.pack("<4If2B2xI2B2xI", 0, 0, 0, 0, -0.0, 0, 1, 0, 1, 1, 0)
    data += struct.pack("<4I", 3, 10, 0, 10)
    assert len(data) == 420
    return bytes(buf + data)


class Fields(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)
        self.file = self.root / "sample.scn.20"

    def run_cli(self, *args, code=0):
        proc = subprocess.run([cli, *args, "--profile", "re3-legacy"],
                              cwd=self.root, capture_output=True, timeout=100)
        self.assertEqual(proc.returncode, code, proc.stderr[:600])
        if code in (1, 2):
            self.assertFalse(proc.stdout)
            self.assertTrue(proc.stderr)
            return json.loads(proc.stderr)["error"] if code == 1 else None
        self.assertFalse(proc.stderr)
        return json.loads(proc.stdout)

    def decode(self, data, *extra, code=0):
        self.file.write_bytes(data)
        report = self.run_cli("scene", "inspect", self.file, "--fields", *extra, code=code)
        self.assertEqual(self.file.read_bytes(), data)
        return report

    def test_trace(self):
        data = field_scene()
        report = self.decode(data, "--bundled")
        self.assertEqual(report["sha256"], hashlib.sha256(data).hexdigest())
        self.assertTrue(report["bytes_preserved"])
        self.assertEqual(report["catalog"]["status"], "non-rt-candidate")
        rsz = report["rsz"]
        self.assertTrue(rsz["fields_decoded"])
        self.assertEqual(rsz["field_trace"]["consumed_bytes"], 420)
        rows = rsz["instances"]
        self.assertEqual(rows[1]["fields"][5]["value"], "A.B")
        self.assertEqual(rows[2]["fields"][0]["value"], "C📷")
        self.assertEqual(rows[2]["fields"][4]["value"], 2.5)
        transform = rows[3]["fields"]
        self.assertEqual([f["value"] for f in transform],
                         [[4, -7, 1.5], [0, 1, 0, 0], [2, 3, 4], "Arm", True, False])
        self.assertEqual(transform[0]["gap_hex"], "bc" * 8)
        self.assertEqual(transform[0]["size"], 16)
        self.assertEqual(rows[4]["fields"][0]["value"], 63.5)
        self.assertEqual(rows[4]["fields"][6]["value"], -2)
        repeated = [f for f in rows[5]["fields"] if f["name"] == "EchoPrevRate"]
        self.assertEqual([(f["ordinal"], f["payload_offset"], f["value"]) for f in repeated],
                         [(20, 236, 0.125), (24, 252, 0.875)])
        self.assertEqual(rows[5]["fields"][29]["value"], "03020100-0504-0706-0809-0a0b0c0d0e0f")
        self.assertEqual(rows[6]["external_row"], 0)
        self.assertEqual(rows[6]["fields"], [])
        ref = rows[7]["fields"][0]
        self.assertEqual((ref["value"], ref["reference"]["relation"]), (6, "exact"))
        self.assertEqual(ref["reference"]["external_row"], 0)
        strings = rows[8]["fields"][0]
        self.assertEqual([v["value"] for v in strings["elements"]], ["xx", "tex"])
        self.assertEqual(strings["elements"][1]["gap_hex"], "dead")
        vectors = rows[9]["fields"][0]
        self.assertEqual(vectors["count"], 2)
        self.assertEqual([e["value"] for e in vectors["elements"]], [[1, 2, 3], [4, 5, 6]])
        self.assertEqual(vectors["elements"][0]["payload_offset"], 336)
        self.assertEqual(rows[10]["fields"][4]["raw_hex"], "00000080")
        refs = rows[11]["fields"][0]["elements"]
        self.assertEqual([e["reference"]["relation"] for e in refs], ["exact", "null", "exact"])
        self.assertEqual([e["value"] for e in refs], [10, 0, 10])

        # Verify the exact partition of the input, including counts and gaps.
        cursor = len(data) - 420
        for row in rows:
            for ordinal, field in enumerate(row["fields"]):
                self.assertEqual(field["ordinal"], ordinal)
                for value in [field, *field.get("elements", [])]:
                    gap = bytes.fromhex(value["gap_hex"])
                    self.assertEqual(data[cursor:cursor + len(gap)], gap)
                    cursor += len(gap)
                    self.assertEqual(value["file_offset"], cursor)
                    self.assertEqual(value["rsz_offset"], cursor - 0x97e)
                    size = value["size"]
                    self.assertEqual(data[cursor:cursor + size].hex(), value["raw_hex"])
                    cursor += size
        self.assertEqual(cursor, len(data))
        schema = field_schema()
        self.assertEqual(verify_trace(data, report, schema)["value_count"], 73)
        # Reaching the correct endpoint alone cannot establish field identity.
        repeated[0]["value"] = repeated[1]["value"]
        with self.assertRaisesRegex(ValueError, "value disagrees"):
            verify_trace(data, report, schema)
        repeated[0]["value"] = 0.125
        repeated[0]["ordinal"] = 24
        with self.assertRaisesRegex(ValueError, "identity disagrees"):
            verify_trace(data, report, schema)

    def test_private_folder_summary(self):
        self.file.write_bytes(field_scene())
        (self.root / "empty.scn.20").write_bytes(empty_scene())
        result = subprocess.run(
            [sys.executable, TOOLS / "validate_re3_scenes.py", self.root, "--cli", cli, "--fields"],
            capture_output=True, timeout=220)
        self.assertEqual(result.returncode, 0, result.stdout[:500] + result.stderr[:500])
        report = json.loads(result.stdout)
        self.assertEqual(report["failed"], 0)
        self.assertEqual(report["totals"]["verified_field_traces"], 1)
        self.assertEqual(report["totals"]["empty_scenes"], 1)
        self.assertEqual(report["totals"]["value_count"], 73)
        self.assertNotIn(b"raw_hex", result.stdout)

    def test_mounted_and_changed_value(self):
        data = field_scene(513, 87.25)
        plain = self.decode(data)
        self.assertEqual(plain["rsz"]["instances"][4]["fields"][0]["value"], 87.25)
        args = ["resource", "inspect"]
        mounted = self.run_cli(*args, self.file.name, "--stm", self.root, "--scene", "--fields")
        self.assertEqual(mounted["inspection"], plain)
        archive = self.root / "scenes.pak"
        archive.write_bytes(pak((0xB259191E8C56006E, 0, data, len(data))))
        key = "escape/scene/location/clocktower/aimap.scn.20"
        packed = self.run_cli(*args, key, "--pak", archive, "--scene", "--bundled", "--fields")
        self.assertEqual(packed["inspection"], plain)
        self.run_cli(*args, self.file.name, "--stm", self.root, "--fields", code=2)

    def test_graph(self):
        data = field_scene()
        self.file.write_bytes(data)
        report = self.run_cli("scene", "inspect", self.file, "--graph")
        graph = report["graph"]
        self.assertEqual(graph["roots"], [4])
        folder, node = graph["nodes"]
        self.assertEqual((folder["name"], folder["children"]), ("Lab", [0]))
        self.assertEqual((node["name"], node["slot"], node["instance"]), ("C📷", 0, 2))
        self.assertEqual((node["update"], node["draw"], node["time_scale"]), (False, True, 2.5))
        self.assertEqual([c["instance"] for c in node["components"]], [3, 4, 5])
        self.assertEqual(node["components"][1]["camera"]["fov"], 63.5)
        self.assertEqual(node["transform"]["world"],
                         [-2, 0, 0, 0, 0, 3, 0, 0, 0, 0, -4, 0, 4, -7, 1.5, 1])
        self.assertEqual([r["element"] for r in graph["references"] if r["instance"] == 11], [0, 2])
        self.assertEqual(graph["references"][0]["external_row"], 0)
        self.assertEqual(graph["resources"][0]["path"], "A.B")
        self.assertNotIn("fields", report["rsz"]["instances"][2])
        (self.root / "a.b").write_bytes(b"resource")
        mounted = self.run_cli("resource", "inspect", self.file.name, "--stm", self.root,
                               "--scene", "--fields", "--graph")["inspection"]
        self.assertEqual(mounted["graph"]["resources"][0]["match"]["status"], "unique")
        self.assertEqual(mounted["rsz"]["instances"][2]["fields"][0]["value"], node["name"])
        self.assertEqual(self.file.read_bytes(), data)
        self.run_cli("scene", "inspect", self.file, "--graph", "--catalog", self.root, code=2)
        bad = bytearray(data)
        struct.pack_into("<4f", bad, len(data) - 420 + 80, 0, 0, 0, 0)
        self.file.write_bytes(bad)
        error = self.run_cli("scene", "inspect", self.file, "--graph", code=1)
        self.assertEqual(error["section"], "graph")
        self.file.write_bytes(scene(variant="rt"))
        self.assertNotIn("graph", self.run_cli("scene", "inspect", self.file, "--graph", code=3))

    def test_gate(self):
        self.decode(field_scene(), "--catalog", self.root, code=2)
        self.decode(field_scene(), "--fields", code=2)
        for data in [scene(variant="rt"), empty_scene(), scene()[:0x97e+92] +
                     bytes(4) + scene()[0x97e+96:]]:
            report = self.decode(data, code=3)
            self.assertFalse(report["rsz"]["fields_decoded"])
            self.assertNotIn("fields", report["rsz"]["instances"][0])

    def test_reject_broken_payload(self):
        data = field_scene()
        bad = bytearray(data)
        struct.pack_into("<I", bad, len(data)-4, 12)
        for blob, code in [(data[:-1], "truncated"), (data+b"\x00", "tail"), (bad, "reference")]:
            error = self.decode(blob, code=1)
            self.assertEqual(error["code"], code)
            self.assertEqual(error["section"], "fields")
            self.assertGreaterEqual(error["file_offset"], len(data) - 420)


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--cli", type=Path, required=True)
    cli = parser.parse_args().cli.resolve()
    unittest.main(argv=[__file__], verbosity=2)
