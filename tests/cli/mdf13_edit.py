"""Verify an RE3 MDF2.13 parameter edit against independent little-endian bytes."""
import json
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import unittest

from static_model_tests import material_fixture


CLI = Path(sys.argv.pop(1)).resolve()


def textured(names=("Stone", "Steel")):
    data = material_fixture(names=names, version=13)
    # Nonzero hashes, shader, flags and opaque gaps must survive a float edit.
    for row, texture, prop in ((16, 144, 208), (80, 176, 232)):
        struct.pack_into("<I", data, row + 8, 0xabcdef00 + row)
        struct.pack_into("<II", data, row + 24, 7, 0x80000001)
        struct.pack_into("<II", data, texture + 8, 12, 34)
        struct.pack_into("<II", data, prop + 8, 56, 78)
    data[-32:-28] = b"gap!"
    data[-16:-12] = b"keep"
    return data


def adjacent():
    # Reuse the string pool and two 16-byte value blocks. Both rows are
    # textureless and share a cursor, property names and a master path.
    data = material_fixture(version=13)
    slot, = struct.unpack_from("<Q", data, 144)
    tint, = struct.unpack_from("<Q", data, 208)
    for row, prop in ((16, 144), (80, 192)):
        struct.pack_into("<II", data, row + 16, 2, 0)
        struct.pack_into("<QQ", data, row + 32, prop, 144)
        # Reverse physical order. Tint uses [4,16), ColorMap uses [0,4).
        struct.pack_into("<QIIII", data, prop, tint, 11, 12, 4, 3)
        struct.pack_into("<QIIII", data, prop + 24, slot, 13, 14, 0, 1)
    return data


class Mdf13Edit(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name)
        self.src = self.root / "source material.mdf2.13"
        self.dst = self.root / "edited material.mdf2.13"
        self.src.write_bytes(textured())

    def command(self, material="Steel", key="Tint", index=1, value="-2.5e-1",
                profile="re3-legacy", src=None, dst=None):
        return ["set-parameter", src or self.src, "--profile", profile, "--material", material,
                "--property", key, "--component", index, "--value", value, "--output", dst or self.dst]

    def invoke(self, args, status=0):
        before = {p.name: p.read_bytes() for p in self.root.iterdir()}
        result = subprocess.run([CLI, "asset", *map(str, args)], cwd=self.root, capture_output=True,
                                timeout=15)
        self.assertEqual(result.returncode, status, (args, result.stderr[:400]))
        self.assertFalse(list(self.root.glob(".reclone-*.tmp")))
        if status:
            self.assertTrue(result.stderr)
            self.assertFalse(result.stdout)
            self.assertEqual({p.name: p.read_bytes() for p in self.root.iterdir()}, before)
            return
        self.assertEqual(self.src.read_bytes(), before[self.src.name])
        return json.loads(result.stdout)

    def assert_edit(self, original, material, key, index, value, offset):
        self.src.write_bytes(original)
        result = self.invoke(self.command(material, key, index, value))
        self.assertIs(result["reopened"], True)
        self.assertEqual((result["profile"], result["material"], result["property"], result["component"]),
                         ("re3-legacy", material, key, index))
        word = struct.pack("<f", float(value))
        self.assertEqual(struct.pack("<f", result["value"]), word)
        expected = bytearray(original)
        struct.pack_into("<f", expected, offset, float(value))
        self.assertEqual(self.dst.read_bytes(), expected)
        rows = self.invoke(["materials", self.dst, "--profile", "re3-legacy"])["materials"]
        row, = [r for r in rows if r["name"] == material]
        self.assertEqual(struct.pack("<f", row["properties"][key][index]), word)
        self.assertEqual(self.dst.read_bytes(), expected)
        self.dst.unlink()

    def test_exact_component_and_noop(self):
        self.assert_edit(textured(), "Steel", "Tint", 1, "-2.5e-1", -8)
        self.assert_edit(textured(), "Steel", "Tint", 2, "1", -4)
        self.assert_edit(textured(), "Stone", "Tint", 2, "-0", -20)
        self.assert_edit(textured(("Steel", "Stone")), "Steel", "Tint", 0, "0.1", -28)

    def test_packed_values_after_utf16_strings(self):
        data = textured(("Copper", "Steel"))
        base, = struct.unpack_from("<Q", data, 64)
        self.assertEqual(base % 4, 2)
        self.assert_edit(data, "Copper", "Tint", 0, "0.375", base + 4)
        self.assert_edit(data, "Steel", "Tint", 2, "-0", base + 28)
        # An odd start cannot follow a UTF-16 pool. Keep the two rows in
        # step so the rejection cannot be attributed to an overlapping row.
        data[base:base] = b"x"
        struct.pack_into("<Q", data, 64, base + 1)
        struct.pack_into("<Q", data, 128, base + 17)
        self.src.write_bytes(data)
        self.invoke(self.command(), 1)

    def test_shared_strings_and_adjacent_ranges(self):
        self.assert_edit(adjacent(), "Stone", "Tint", 0, "2", -28)
        self.assert_edit(adjacent(), "Steel", "ColorMap", 0, "-3", -16)
        self.src.write_bytes(adjacent())
        self.invoke(self.command(key="ColorMap", index=1), 1)

    def test_aliases_and_ambiguous_names(self):
        # Exact alias, partial overlap in both orders, and the same name twice.
        # Reject each defect even if it is in the other material.
        for prop in (144, 192):
            for kind in ("exact", "partial", "reverse", "duplicate"):
                with self.subTest(prop=prop, kind=kind):
                    data = adjacent()
                    if kind == "duplicate":
                        data[prop + 24:prop + 32] = data[prop:prop + 8]
                    elif kind == "reverse":
                        struct.pack_into("<II", data, prop + 16, 0, 2)
                        struct.pack_into("<II", data, prop + 40, 4, 2)
                    else:
                        span = (4, 3) if kind == "exact" else (0, 2)
                        struct.pack_into("<II", data, prop + 40, *span)
                    self.src.write_bytes(data)
                    if kind == "exact":
                        rows = self.invoke(["materials", self.src, "--profile", "re3-legacy"])["materials"]
                        fields = rows[int(prop == 192)]["properties"]
                        self.assertEqual(fields["Tint"], fields["ColorMap"])
                    self.invoke(self.command(), 1)
        self.src.write_bytes(textured(("Steel", "Steel")))
        self.invoke(self.command(), 1)

    def test_invalid_tables_and_other_material(self):
        original = textured()
        # Material table, texture descriptors, property descriptors, value blocks.
        for offset, fmt, value in ((4, "H", 2), (6, "H", 0), (8, "Q", 1), (16, "Q", 257),
                                   (112, "Q", 208), (120, "Q", 144), (128, "Q", len(original) - 20),
                                   (168, "Q", 1), (208, "Q", 2**64 - 1), (224, "I", 2),
                                   (224, "I", 8), (228, "I", 0), (228, "I", 5),
                                   (228, "I", 0x10003), (-28, "I", 0x7fc00000)):
            with self.subTest(offset=offset, value=value):
                data = original.copy()
                struct.pack_into("<" + fmt, data, offset, value)
                self.src.write_bytes(data)
                self.invoke(self.command(), 1)
        unaligned = original[:-16] + b"xx" + original[-16:]
        struct.pack_into("<Q", unaligned, 128, len(unaligned) - 16)
        for bad in (unaligned, original[:143], original[:207], original[:255], original[:-1],
                    material_fixture(version=10)):
            self.src.write_bytes(bad)
            self.invoke(self.command(), 1)

    def test_hidden_descriptors(self):
        for at in (32, 96):
            data = adjacent()
            struct.pack_into("<I", data, at, 1)
            self.src.write_bytes(data)
            self.invoke(self.command(), 1)
        data = textured()
        struct.pack_into("<H", data, 6, 1)
        self.src.write_bytes(data)
        self.invoke(self.command(material="Stone"), 1)

    def test_exact_names_and_numeric_arguments(self):
        for field, values in (("material", ("steel", "Missing")), ("key", ("tint", "Missing")),
                              ("index", ("-1", "3", "4294967296", "0.5", "1x")),
                              ("value", ("nan", "inf", "-inf", "1e999", "1e-999",
                                         "1.5f", "1,5", "0x1p0", " 1", "1 "))):
            for value in values:
                with self.subTest(field=field, value=value):
                    self.invoke(self.command(**{field: value}), 1)

    def test_fixed_grammar_and_profile(self):
        args = self.command()
        for bad in (args[:-1], args[:-2], args + args[-2:], args[:4] + args[6:8] + args[4:6] + args[8:]):
            self.invoke(bad, 2)
        for profile in ("re2-rt", "unknown"):
            self.invoke(self.command(profile=profile), 2)
        # Valid editors for other suffixes reject the .13 input.
        for profile in ("re2-legacy", "dmc5", "re3-rt"):
            self.invoke(self.command(profile=profile), 1)

    def test_suffix_and_output_protection(self):
        for suffix in (".mdf2.10", ".mdf2.21", ".mdf2.013", ".mdf2.13.bak"):
            other = self.root / ("other" + suffix)
            self.invoke(self.command(dst=other), 1)
            other.write_bytes(self.src.read_bytes())
            self.invoke(self.command(src=other), 1)
        self.invoke(self.command(dst=self.src), 1)
        self.invoke(self.command(dst=self.root / "missing" / self.dst.name), 1)
        self.dst.write_bytes(b"existing destination")
        self.invoke(self.command(), 1)


if __name__ == "__main__":
    unittest.main()
