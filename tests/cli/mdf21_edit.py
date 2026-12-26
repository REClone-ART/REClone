"""Verify RE3 RT MDF2.21 edits against independently located binary32 words."""
import json
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import unittest

from mdf21_read import fixture
from skeleton_tests import material_mesh, rt_materials


class Mdf21Edit(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name)
        self.src = self.root / "source material.mdf2.21"
        self.dst = self.root / "edited material.mdf2.21"
        self.src.write_bytes(fixture())

    def invoke(self, *args, status=0, output=None):
        def contents():
            return {p.name: p.read_bytes() for p in self.root.iterdir()}

        expected = contents()
        if output is not None:
            path, data = output
            self.assertNotIn(path.name, expected)
            expected[path.name] = data
        proc = subprocess.run([CLI, "asset", *map(str, args)], cwd=self.root, timeout=15,
                              capture_output=True)
        self.assertEqual(proc.returncode, status, (args, proc.stderr[:400]))
        self.assertEqual(contents(), expected)
        if status:
            self.assertTrue(proc.stderr)
            self.assertFalse(proc.stdout)
            return
        self.assertFalse(proc.stderr)
        return json.loads(proc.stdout)

    def edit(self, material="Glaze", key="Tint", index=1, value="-0.25", *, profile="re3-rt",
             src=None, dst=None, status=1, expected=None):
        destination = dst or self.dst
        report = self.invoke("set-parameter", src or self.src, "--profile", profile,
                             "--material", material, "--property", key, "--component", index,
                             "--value", value, "--output", destination,
                             status=status if expected is None else 0,
                             output=None if expected is None else (destination, expected))
        if expected is not None:
            self.assertIs(report["reopened"], True)
            self.assertEqual((report["profile"], report["material"], report["property"], report["component"]),
                             (profile, material, key, index))
            self.assertEqual(struct.pack("<f", report["value"]), struct.pack("<f", float(value)))

    def test_exact_edits_and_restore(self):
        # Both rows use the same property names. The second block starts 32 bytes
        # after the first. Its descriptors are in a different order.
        for key, base in (("Mix", 536), ("Gain", 538)):
            original = fixture(key)
            self.assertEqual(len(original), base + 64)
            self.src.write_bytes(original)
            for name, field, index, at, value in (
                    ("Glaze", "Tint", 3, 28, "1"),      # byte-identical no-op
                    ("Glaze", "Tint", 0, 16, "0"),      # negative zero to positive zero
                    ("Glaze", key, 1, 12, "0.1"),
                    ("Clay", key, 0, 36, "-2.5e-1"),
                    ("Clay", "Tint", 1, 56, "-0")):
                with self.subTest(base=base, name=name, field=field, index=index):
                    offset = base + at
                    previous, = struct.unpack_from("<f", original, offset)
                    expected = original.copy()
                    struct.pack_into("<f", expected, offset, float(value))
                    self.edit(name, field, index, value, expected=expected)
                    rows = self.invoke("materials", self.dst, "--profile", "re3-rt")["materials"]
                    row, = [r for r in rows if r["name"] == name]
                    self.assertEqual(struct.pack("<f", row["properties"][field][index]),
                                     expected[offset:offset + 4])
                    restored = self.root / "restored.mdf2.21"
                    self.edit(name, field, index, repr(previous), src=self.dst, dst=restored,
                              expected=original)
                    restored.unlink()
                    self.dst.unlink()

    def test_reversed_mesh_slots(self):
        mesh = self.root / "model.mesh.2109108288"
        mesh.write_bytes(material_mesh())
        original = rt_materials()
        self.src.write_bytes(original)
        expected = original.copy()
        # File row 1 is textureless and becomes mesh slot 0. Its final float
        # is at EOF - 4. File row 0 also has Tint and must stay unchanged.
        struct.pack_into("<f", expected, -4, 0.375)
        self.edit("b", "Tint", 2, "0.375", expected=expected)
        args = ("skeleton", mesh, "--profile", "re3-rt", "--material")
        before = self.invoke(*args, self.src)
        after = self.invoke(*args, self.dst)
        self.assertEqual(before["material_names"], ["b", "a"])
        self.assertEqual([r["mdf_index"] for r in before["materials"]], [1, 0])
        tint = before["materials"][0]["properties"]["Tint"]
        self.assertEqual(tint, [0.125, 0.5, 1])
        tint[2] = 0.375
        self.assertEqual(after, before)

    def test_malformed_descriptors_and_non_target_row(self):
        # Keep the requested component in row zero valid while corrupting a
        # different descriptor or a directory boundary in the final row.
        for at, fmt, *values in (
                (112, "I", 1), (116, "I", 0), (120, "I", 1), (124, "I", 1),
                (136, "Q", 296), (152, "Q", 370), (160, "Q", 564),
                (312, "II", 16, 4), (312, "II", 12, 2),   # exact and partial aliases
                (336, "I", 24), (364, "I", 0x10003), (596, "I", 0x7f800000)):
            with self.subTest(at=at, values=values):
                data = fixture()
                struct.pack_into("<" + fmt, data, at, *values)
                self.src.write_bytes(data)
                self.edit()
        for data in (fixture()[:-1], fixture() + bytes(2), rt_materials(("Glaze", "Glaze"))):
            self.src.write_bytes(data)
            self.edit()

    def test_profile_selection_and_output_protection(self):
        self.edit(profile="re2-rt", status=2)
        self.edit(profile="re7-rt", status=2)
        self.edit(profile="re3-legacy")
        self.edit(material="glaze")
        self.edit(key="tint")
        self.edit(material="Clay", index=3)
        self.edit(value="inf")
        self.edit(dst=self.src)
        other = self.root / "wrong.mdf2.13"
        self.edit(dst=other)
        other.write_bytes(fixture())
        self.edit(src=other)
        self.dst.write_bytes(b"keep existing output")
        self.edit()


if __name__ == "__main__":
    CLI = Path(sys.argv.pop(1)).resolve()
    unittest.main()
