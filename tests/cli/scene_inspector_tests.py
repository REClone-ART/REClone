"""Independent SCN.20 controls. Generated tables and deliberately opaque fields."""

import argparse
import hashlib
import json
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import unittest


def scene(base=0x97e, variant="legacy"):
    # Synthetic fixture with the number of objects and resources and the
    # shifted RSZ base reported for the camera sample. No original data.
    buf = bytearray(b"\xcc" * base)
    struct.pack_into("<4s5I5Q", buf, 0, b"SCN\0", 3, 21, 1, 2, 1, 160, 176, 352, 368, base)
    for i, row in enumerate(((1, 0, 2, 0x70, 0), (4, 1, 0, 0, 0), (5, -1, 0, 0, -1))):
        struct.pack_into("<16siihHi", buf, 64 + i * 32, bytes(range(16)), *row)
    struct.pack_into("<ii", buf, 160, 0, -1)
    strings = ["path/é🌲.tex", "props/item.pfb", "outer.user"]
    cursor = 384
    starts = []
    for value in strings:
        encoded = (value + "\0").encode("utf-16le")
        starts.append(cursor)
        buf[cursor:cursor + len(encoded)] = encoded
        cursor += len(encoded)
    for i in range(21):
        struct.pack_into("<Q", buf, 176 + 8*i, starts[0] if i else 0)
    struct.pack_into("<IiIi", buf, 352, starts[1], 0, 0, -1)
    struct.pack_into("<IIQ", buf, 368, 0x35, 0x1234, starts[2])

    ids = [0, 0xc902a417, 0xaea2d9cc, 0xdfac3046, 0x04a26743,
           0xc902a417, 0xc902a417, 0xd0742287]
    crc = [0, 0x76c2780f, 0x0eadf2b7, 0x68096f8c, 0xb1ec747d,
           0x76c2780f, 0x76c2780f, 0x43607f87]
    if variant == "rt":
        crc = [0, 0x0ce8a1f8, 0x7e7045c5, 0x239d8ecd, 0x64562846,
               0x0ce8a1f8, 0x0ce8a1f8, 0x225be706]
    slots = [2, 1, 3, 4, 5, 6]
    text = "inner.user\0".encode("utf-16le")
    buf += struct.pack("<4s5I3Q6I", b"RSZ\0", 16, 6, 8, 1, 0,
                       80, 160 + len(text), 144, *slots)
    buf += b"\xa5" * 8
    buf += b"".join(struct.pack("<II", key, stamp) for key, stamp in zip(ids, crc))
    buf += struct.pack("<IIQ", 7, 0x9999, 160) + text + b"\x11\x33\xff"
    return bytes(buf)


def empty_scene():
    return (struct.pack("<4s5I5Q", b"SCN\0", 0, 0, 0, 0, 0, 0, 0, 0, 0, 64)
            + struct.pack("<4s5I3QII", b"RSZ\0", 16, 0, 1, 0, 0, 48, 56, 0, 0, 0))


class Scenes(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name)
        self.file = self.root / "sample scene.scn.20"
        self.file.write_bytes(scene())

    def invoke(self, *args, code=0):
        before = self.file.read_bytes()
        result = subprocess.run([cli, *args], capture_output=True, timeout=120)
        self.assertEqual(self.file.read_bytes(), before)
        self.assertEqual(result.returncode, code, result.stderr[:500])
        if code in (1, 2):
            self.assertFalse(result.stdout)
            self.assertTrue(result.stderr)
            return json.loads(result.stderr)["error"] if code == 1 else None
        self.assertFalse(result.stderr)
        return json.loads(result.stdout)

    def inspect(self, *extra, code=0):
        return self.invoke("scene", "inspect", self.file, "--profile", "re3-legacy",
                           "--json", *extra, code=code)

    def test_offsets_and_references(self):
        for base in (0x97e, 513, 1024):
            self.file.write_bytes(scene(base))
            report = self.inspect()
            self.assertEqual(report["sha256"], hashlib.sha256(self.file.read_bytes()).hexdigest())
            self.assertTrue(report["bytes_preserved"])
            self.assertEqual(report["file_offsets"]["rsz"], base)
            self.assertEqual(report["counts"], dict(game_objects=3, components=2, folders=1,
                             resources=21, prefabs=2, userdata=1, external_userdata=1,
                             unclaimed_slots=0))
            self.assertEqual(report["folders"], [{"id": 0, "parent_id": -1, "instance": 2}])
            obj, child, other = report["game_objects"]
            self.assertEqual(obj["guid_bytes"], list(range(16)))
            self.assertEqual(obj["components"], [{"slot": 2, "instance": 3},
                                                 {"slot": 3, "instance": 4}])
            self.assertEqual(child["parent_id"], obj["id"])
            self.assertEqual(other["prefab_id"], -1)
            self.assertEqual(report["prefabs"][child["prefab_id"]]["path"]["text"], "props/item.pfb")
            self.assertIsNone(report["resources"][0])
            self.assertEqual(report["resources"][20], {"file_offset": 384, "text": "path/é🌲.tex"})
            self.assertEqual(report["userdata"][0]["path"]["text"], "outer.user")
            rsz = report["rsz"]
            self.assertEqual(rsz["external_userdata"][0]["path"],
                             {"file_offset": base + 160, "text": "inner.user"})
            self.assertEqual(rsz["object_table"], [2, 1, 3, 4, 5, 6])
            self.assertEqual(rsz["instances"][7]["type_id"], "0xd0742287")
            self.assertFalse(rsz["fields_decoded"])
            self.assertEqual(rsz["payload_size"], 3)
            self.assertEqual(report["catalog"]["status"], "unchecked")

    def test_empty(self):
        self.file.write_bytes(empty_scene())
        report = self.inspect()
        self.assertFalse(any(report["counts"].values()))
        self.assertEqual(report["rsz"]["instance_count"], 1)

    def test_explicit_mounted_inspection(self):
        args = ["resource", "inspect", self.file.name, "--stm", self.root, "--profile", "re3-legacy"]
        self.assertNotIn("inspection", self.invoke(*args))
        self.assertEqual(self.invoke(*args, "--scene")["inspection"], self.inspect())
        self.file.write_bytes(b"SCN")
        self.assertEqual(self.invoke(*args, "--scene", code=1)["code"], "header")

    def test_failures(self):
        for offset, fmt, value, code in (
            (0, "I", 0, "header"), (24, "Q", 2**64 - 1, "extent"),
            (84, "i", 4, "cycle"), (176, "Q", 0x97e, "path-range"),
            (0x97e + 4, "I", 8, "rsz"), (0x97e + 152, "Q", 0x97e + 160, "rsz"),
        ):
            data = bytearray(scene())
            struct.pack_into("<" + fmt, data, offset, value)
            self.file.write_bytes(data)
            error = self.inspect(code=1)
            self.assertEqual(error["code"], code)
            self.assertIsInstance(error["file_offset"], int)
            self.assertTrue(error["section"] and error["message"])
        self.invoke("scene", "inspect", self.file, code=2)
        for args in (("--profile", "re3-legacy"), ("--json",), ("--catalog",), ("--write",)):
            self.inspect(*args, code=2)

    def audit(self, *args, code=0):
        tool = Path(__file__).resolve().parents[2] / "tools/rsz/validate_re3_scenes.py"
        run = subprocess.run([sys.executable, tool, self.root, "--cli", cli, *args],
                             capture_output=True, timeout=120)
        self.assertEqual(run.returncode, code, run.stderr)
        return json.loads(run.stdout)

    def test_folder_audit(self):
        nested = self.root / "sub"
        nested.mkdir()
        (nested / "empty.SCN.20").write_bytes(empty_scene())
        report = self.audit()
        self.assertEqual(report["scene_count"], 2)
        self.assertEqual(report["totals"]["non_null_instances"], 7)
        self.assertEqual(report["totals"]["game_objects"], 3)
        self.assertEqual(report["checked_sources"], [])
        self.file.write_bytes(b"bad")
        self.assertEqual(self.audit(code=1)["failed"], 1)

    def test_catalog(self):
        if not catalog:
            self.skipTest("requires authenticated RE3 catalog")
        report = self.inspect("--catalog", catalog)
        self.assertEqual(report["catalog"]["status"], "non-rt-candidate")
        for entry in report["catalog"]["snapshots"]:
            legacy = entry["variant"] == "re3-legacy"
            self.assertEqual(entry["matched"], 7 if legacy else 0)
            self.assertEqual(entry["crc_mismatches"], 0 if legacy else 7)
        self.assertEqual(report["rsz"]["instances"][3]["reasy_name"], "via.Transform")
        audited = self.audit("--catalog", catalog)
        self.assertEqual(audited["files"][0]["mismatches"], {"REasy": 0, "RE_RSZ": 0})
        self.file.write_bytes(scene(variant="rt"))
        self.assertEqual(self.audit("--catalog", catalog, code=1)["failed"], 1)
        report = self.inspect("--catalog", catalog, code=3)
        self.assertEqual(report["catalog"]["status"], "rt-only")
        self.assertNotIn("reasy_name", report["rsz"]["instances"][3])
        self.assertEqual(self.inspect("--catalog", self.root, code=1)["code"], "input")


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--cli", type=Path, required=True)
    parser.add_argument("--catalog", type=Path)
    args = parser.parse_args()
    cli, catalog = args.cli, args.catalog
    unittest.main(argv=[__file__], verbosity=2)
