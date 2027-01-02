"""Independent MDF2.10 byte fixture and no-clobber creation checks."""
import json
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import unittest

from mdf10_edit import PROFILES

CLI = Path(sys.argv.pop(1)).resolve()
BITS = [0x80000000, 1, 0x7f7fffff, 0x80000001]


def specification():
    return {"materials": [
        dict(name="A", master_path="M.mmtr", shader_type=7, flags=0xffffffff, textures=[],
             properties=[dict(name="Tint", component_bits=BITS), dict(name="Gain", values=[2.5, -1])]),
        dict(name="B", master_path="M.mmtr", shader_type=0x80000000, flags=0,
             textures=[dict(name="Color", path="Map.tex")],
             properties=[dict(name="Tint", values=[-0.0])])]}


def expected():
    # Fixed independent offsets. The first empty texture row points at the
    # next descriptor. Repeated master and property copies still occupy bytes.
    data = bytearray(382)
    struct.pack_into("<4sHHQ", data, 0, b"MDF\0", 1, 2, 0)
    struct.pack_into("<Q6I4Q", data, 16, 240, 0x7cce0caa, 32, 2, 0, 7, 0xffffffff, 168, 144, 334, 244)
    struct.pack_into("<Q6I4Q", data, 80, 258, 0x7d679265, 16, 1, 1, 0x80000000, 0, 216, 144, 366, 244)
    struct.pack_into("<QIIQ", data, 144, 276, 0x9774a64a, 0x430bc704, 288)
    struct.pack_into("<Q4I", data, 168, 304, 0x0097ed3d, 0xe35adaa2, 4, 0)
    struct.pack_into("<Q4I", data, 192, 314, 0x28e5f232, 0x479aecdf, 2, 16)
    struct.pack_into("<Q4I", data, 216, 304, 0x0097ed3d, 0xe35adaa2, 1, 0)
    data[240:334] = "A\0M.mmtr\0B\0M.mmtr\0Color\0Map.tex\0Tint\0Gain\0Tint\0".encode("utf-16le")
    struct.pack_into("<4I2f", data, 334, *BITS, 2.5, -1)
    struct.pack_into("<I", data, 366, 0x80000000)
    return bytes(data)


class Create(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)
        self.src = self.root / "fields.json"
        self.dst = self.root / "new.mdf2.10"

    def invoke(self, *args, reject=False):
        def contents():
            return {p.name: p.read_bytes() for p in self.root.iterdir()}
        before = contents()
        result = subprocess.run([CLI, "asset", *args], cwd=self.root, capture_output=True, timeout=20)
        if reject:
            self.assertGreater(result.returncode, 0)
            self.assertTrue(result.stderr)
            self.assertFalse(result.stdout)
            self.assertEqual(contents(), before)
            return
        self.assertEqual(result.returncode, 0, result.stderr[:300])
        self.assertFalse(result.stderr)
        return json.loads(result.stdout)

    def create(self, spec, profile="re2-legacy", reject=False):
        self.src.write_bytes(spec if isinstance(spec, bytes) else json.dumps(spec).encode())
        before = self.src.read_bytes()
        result = self.invoke("create-materials", self.src, "--profile", profile, "--output", self.dst, reject=reject)
        self.assertEqual(self.src.read_bytes(), before)
        return result

    def test_exact_bytes_and_dependencies(self):
        for profile, (tex, master) in PROFILES.items():
            with self.subTest(profile=profile):
                self.assertEqual(self.create(specification(), profile),
                                 dict(profile=profile, materials=2, bytes=382, reopened=True))
                self.assertEqual(self.dst.read_bytes(), expected())
                args = ("materials", self.dst, "--profile", profile)
                rows = self.invoke(*args)["materials"]
                self.assertEqual(rows[0]["master"], f"natives/x64/m.mmtr.{master}")
                self.assertEqual(rows[1]["textures"]["Color"], f"natives/x64/map.tex.{tex}")
                layout = self.invoke(*args, "--layout")["layout"]["rows"]
                self.assertEqual(layout[0]["properties"][0]["component_bits"], BITS)
                self.assertEqual(layout[1]["properties"][0]["component_bits"], [0x80000000])
                self.create(specification(), profile, reject=True)
                self.dst.unlink()

    def test_names_and_padding(self):
        for n in range(1, 5):
            spec = specification()
            row = spec["materials"][0]
            row["name"] = "Tint"  # first string shared with properties
            row["properties"] = [dict(name="Tint", values=list(range(n)))]
            row["textures"] = [dict(name="Tint", path=r"Paint\Sky.rtex")]
            self.create(spec)
            a, b = self.invoke("materials", self.dst, "--profile", "re2-legacy", "--layout")["layout"]["rows"]
            self.assertEqual(a["name_offset"], a["textures"][0]["name_offset"])
            self.assertEqual(a["name_offset"], b["properties"][0]["name_offset"])
            self.assertEqual(a["textures"][0]["key"], "natives/x64/paint/sky.rtex.4")
            self.assertEqual(a["value_size"], 16)
            self.assertEqual(self.dst.read_bytes()[a["value_offset"]+4*n:b["value_offset"]], bytes(16-4*n))
            self.dst.unlink()

    def test_invalid_specs(self):
        for bad in [b"{}", b"[]", b'{"materials":[]}', b'{"materials":null}',
                    b"[" * 2000, b'{"materials":[],"materials":' + json.dumps(specification()["materials"]).encode() + b"}",
                    json.dumps(specification()).encode() + b"\0{}"]:
            self.create(bad, reject=True)
        for key, value in [("flags", -1), ("flags", True), ("shader_type", 2**32), ("shader_type", 2.0),
                           ("name", "B"), ("name", ""), ("name", "a\0b"), ("name", "x"*1024),
                           ("name", "\u00e9"), ("master_path", "../m.mmtr"), ("master_path", "a.mmtr.1"),
                           ("textures", [dict(name="Color", path="a.dds")]),
                           ("textures", [dict(name="Color", path="a.tex")]*2), ("textures", {}),
                           ("properties", []), ("properties", [dict(name="A", values=[1])]*2),
                           ("name_hash", 1)]:
            with self.subTest(key=key):
                spec = specification()
                spec["materials"][0][key] = value
                self.create(spec, reject=True)
        for fields in [dict(values=v) for v in ([], [True], ["1"], [1e50], [1e-50], [1]*5, 1)] + [
                dict(component_bits=[v]) for v in (-1, 2**32, 1.0, 0x7f800000, 0xffc00001)] + [
                dict(values=[1], component_bits=[0]), dict(relative_offset=0)]:
            spec = specification()
            spec["materials"][0]["properties"] = [dict(name="A", **fields)]
            self.create(spec, reject=True)

    def test_dispatch_and_destination(self):
        for profile in ("re3-legacy", "re3-rt", "unknown"):
            self.create(specification(), profile, reject=True)
        self.invoke("create-materials", self.src, "--output", self.dst, reject=True)
        self.invoke("create-materials", self.src, "--profile", "dmc5", "--output",
                    self.dst.with_suffix(".13"), reject=True)
        self.dst.write_bytes(b"untouched")
        self.create(specification(), reject=True)


if __name__ == "__main__":
    unittest.main()
