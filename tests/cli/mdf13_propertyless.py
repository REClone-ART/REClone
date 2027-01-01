"""Standalone RE3 legacy inspection of a named material with no descriptors."""
import json
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import unittest

from static_model_tests import mesh_fixture

CLI = Path(sys.argv.pop(1)).resolve()


def material(name="Stone", master="Library/Surface.mmtr", before=0, gap=0, tail=0, scalar=False):
    data = bytearray(80)
    struct.pack_into("<4sHHQ", data, 0, b"MDF\0", 1, 1, 0)
    if scalar:
        data.extend(bytes(24))

    def string(text, padding):
        data.extend(bytes(padding))
        offset = len(data)
        data.extend((text + "\0").encode("utf-16le"))
        return offset

    label = string(name, before)
    path = string(master, gap)
    if scalar:
        struct.pack_into("<QIIII", data, 80, string("Scale", 0), 0, 0, 0, 1)
    data.extend(bytes(tail))
    struct.pack_into("<Q6I4Q", data, 16, label, 17, 4 if scalar else 0, int(scalar),
                     0, 3, 0x80000001, 80, 80, len(data), path)
    if scalar:
        data.extend(struct.pack("<f", 0.5))
    return data


class Propertyless(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name)
        self.src = self.root / "source.mdf2.13"

    def run_asset(self, *args, status=0):
        before = {p.name: p.read_bytes() for p in self.root.iterdir()}
        run = subprocess.run([CLI, "asset", *args], cwd=self.root, capture_output=True, timeout=15)
        self.assertEqual(run.returncode, status, (args, run.stderr[:300]))
        self.assertEqual({p.name: p.read_bytes() for p in self.root.iterdir()}, before)
        if status:
            self.assertTrue(run.stderr)
            self.assertFalse(run.stdout)
            return
        self.assertFalse(run.stderr)
        return json.loads(run.stdout)

    def test_exact_string_pool_and_no_edit(self):
        master = "natives/stm/library/surface.mmtr.1905100741"
        for name, remainder in (("Stone", 2), ("Rock", 0)):
            with self.subTest(name=name):
                data = material(name)
                self.assertEqual(len(data) % 4, remainder)
                self.src.write_bytes(data)
                result = self.run_asset("materials", self.src, "--profile", "re3-legacy")
                self.assertEqual(result["profile"], "re3-legacy")
                self.assertEqual(result["materials"], [
                    dict(mdf_index=0, name=name, master=master, properties={}, textures={})])
                self.assertEqual(list(result["listed"]), [master])
                self.run_asset("set-parameter", self.src, "--profile", "re3-legacy", "--material", name,
                               "--property", "Scale", "--component", "0", "--value", "1",
                               "--output", self.root / "out.mdf2.13", status=1)

    def test_standalone_only(self):
        self.src.write_bytes(material())
        layout = self.run_asset("materials", self.src, "--profile", "re3-legacy", "--layout")["layout"]
        self.assertEqual(layout["rows"][0]["value_offset"], self.src.stat().st_size)
        other = self.root / "other.mdf2.10"
        other.write_bytes(self.src.read_bytes())
        for profile in ("re2-legacy", "dmc5"):
            self.run_asset("materials", other, "--profile", profile, status=1)
            self.run_asset("materials", other, "--profile", profile, "--layout", status=1)
        # One named slot, shared by both draws. Prove the mesh and name match
        # with an ordinary scalar material before removing its descriptor.
        mesh = mesh_fixture()
        mesh[18] = mesh[137] = 1
        mesh[304] = mesh[320] = 0
        path = self.root / "one.mesh.1902042334"
        path.write_bytes(mesh)
        args = ("inspect", path, "--material", self.src, "--profile", "re3-legacy")
        self.src.write_bytes(material(scalar=True))
        self.assertEqual(self.run_asset(*args)["materials"][0]["properties"], {"Scale": [0.5]})
        self.src.write_bytes(material())
        self.run_asset(*args, status=1)

    def test_reject_gaps_aliases_and_inconsistent_tables(self):
        def reject(data):
            self.src.write_bytes(data)
            self.run_asset("materials", self.src, "--profile", "re3-legacy", status=1)
            self.run_asset("materials", self.src, "--profile", "re3-legacy", "--layout", status=1)

        for field in ("before", "gap", "tail"):
            for count in (1, 2, 24, 32):
                with self.subTest(field=field, count=count):
                    reject(material(**{field: count}))
        for data in (material(""), material(master=""), material(master="Library/Surface.tex"),
                     material(master="../Surface.mmtr"), material()[:-2] + b"x\0"):
            reject(data)
        for offset, fmt, value in ((6, "H", 2), (16, "Q", 82), (28, "I", 4), (32, "I", 1),
                                   (36, "I", 1), (48, "Q", 0), (56, "Q", 82), (64, "Q", 80),
                                   (72, "Q", 80), (72, "Q", 93), (72, "Q", 2**64 - 1)):
            with self.subTest(offset=offset, value=value):
                data = material()
                struct.pack_into("<" + fmt, data, offset, value)
                reject(data)


if __name__ == "__main__":
    unittest.main()
