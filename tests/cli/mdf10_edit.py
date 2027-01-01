"""Generate an MDF2.10 with an independent offset map for RE2 and DMC5 edits."""
import json
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import unittest

from static_model_tests import material_fixture


PROFILES = {"re2-legacy": (10, 1808160001), "dmc5": (11, 1808168797)}


def model():
    # Two 64-byte rows, two 24-byte textures, four 24-byte properties.
    # Shared strings and opaque flags, hashes, gaps and tail padding.
    data = bytearray(288)
    struct.pack_into("<4shhQ", data, 0, b"MDF\0", 1, 2, 0)

    def label(text):
        start = len(data)
        data.extend((text + "\0").encode("utf-16le"))
        return start

    names = [label("Stone"), label("Glass")]
    master = label("Library/Surface.mmtr")
    slot, path = label("ColorMap"), label("Paint/Color.tex")
    keys = [label("Gain"), label("Tint")]
    if len(data) % 4 == 0:
        data.extend(bytes(2))
    base = len(data)
    for i, name in enumerate(names):
        start = len(data)
        texture, props = 144 + 24 * i, 192 + 48 * i
        struct.pack_into("<Q6I4Q", data, 16 + 64 * i, name, 0x1234, 32, 2, 1, 3, 0x80900000,
                         props, texture, start, master)
        struct.pack_into("<QIIQ", data, texture, slot, 123, 456, path)
        # Descending value positions, with count before offset in each row.
        struct.pack_into("<QIIII", data, props, keys[1], 111, 222, 4, 12)
        struct.pack_into("<QIIII", data, props + 24, keys[0], 333, 444, 1, 4)
        data.extend(struct.pack("<4sf4s4f4s", b"raw!", 1.0, b"\xff" * 4, 3.5, 0.125, -1.0, 0, b"end!"))
    return data, base


class Mdf10Edit(unittest.TestCase):
    def setUp(self):
        work = tempfile.TemporaryDirectory()
        self.addCleanup(work.cleanup)
        self.root = Path(work.name)
        self.src, self.dst = (self.root / (name + ".mdf2.10") for name in ("source", "new material"))
        self.data, self.base = model()
        self.src.write_bytes(self.data)

    def write(self, profile, name="Glass", key="Tint", index=2, value="-0.5", *, status=0, dst=None):
        before = {p.name: p.read_bytes() for p in self.root.iterdir()}
        args = [CLI, "asset", "set-parameter", self.src, "--profile", profile, "--material", name,
                "--property", key, "--component", str(index), "--value", value, "--output", dst or self.dst]
        result = subprocess.run(args, cwd=self.root, capture_output=True, timeout=15)
        self.assertEqual(result.returncode, status, result.stderr[:400])
        if status:
            self.assertTrue(result.stderr)
            self.assertFalse(result.stdout)
            self.assertEqual(before, {p.name: p.read_bytes() for p in self.root.iterdir()})
            return
        self.assertFalse(result.stderr)
        self.assertEqual(json.loads(result.stdout), dict(profile=profile, material=name, property=key,
                         component=index, value=float(value), reopened=True))
        self.assertEqual(self.src.read_bytes(), before[self.src.name])
        self.assertFalse(list(self.root.glob(".reclone-*.tmp")))

    def test_exact_edits_and_profile_keys(self):
        self.assertEqual(self.base % 4, 2)
        for profile, (tex, mmtr) in PROFILES.items():
            for row, name in enumerate(("Stone", "Glass")):
                for key, lane, value, offset in (("Gain", 0, "1", 4), ("Gain", 0, "2", 4),
                                                  ("Tint", 2, "-0.5", 20), ("Tint", 3, "-0", 24)):
                    with self.subTest(profile=profile, name=name, key=key, lane=lane):
                        self.write(profile, name, key, lane, value)
                        expected = self.data.copy()
                        struct.pack_into("<f", expected, self.base + row * 32 + offset, float(value))
                        self.assertEqual(self.dst.read_bytes(), expected)
                        read = subprocess.check_output([CLI, "asset", "materials", self.dst,
                                                        "--profile", profile], cwd=self.root, timeout=15)
                        material = json.loads(read)["materials"][row]
                        self.assertEqual(material["master"], f"natives/x64/library/surface.mmtr.{mmtr}")
                        self.assertEqual(material["textures"]["ColorMap"], f"natives/x64/paint/color.tex.{tex}")
                        observed = material["properties"][key][lane]
                        self.assertEqual(struct.pack("<f", observed), struct.pack("<f", float(value)))
                        self.dst.unlink()

    def test_invalid_layouts(self):
        for profile in PROFILES:
            for at, fmt, value in ((48, "Q", 176), (56, "Q", 80), (64, "Q", self.base + 1),
                                   (128, "Q", self.base + 28), (128, "Q", self.base + 34),
                                   (144, "Q", self.base), (168, "Q", 2**64 - 1),
                                   (208, "I", 0x10004), (208, "I", 0), (212, "I", 2),
                                   (212, "I", 0xfffffffc), (236, "I", 12), (284, "I", 16),
                                   (self.base + 4, "I", 0x7f800000)):
                with self.subTest(profile=profile, at=at, value=value):
                    bad = self.data.copy()
                    struct.pack_into("<" + fmt, bad, at, value)
                    self.src.write_bytes(bad)
                    self.write(profile, status=1)
            for bad in (material_fixture(version=13), material_fixture(names=("Glass", "Glass")),
                        self.data[:191], self.data[:287], self.data[:-1]):
                self.src.write_bytes(bad)
                self.write(profile, status=1)

    def test_counts_cannot_hide_complete_records(self):
        for at, fmt in ((6, "H"), (32, "I"), (96, "I")):
            data = self.data.copy()
            struct.pack_into("<" + fmt, data, at, 1)
            self.src.write_bytes(data)
            # The target remains in the first retained row in all three cases.
            self.write("re2-legacy", name="Stone", status=1)

    def test_adjacent_values_and_shared_storage(self):
        data = self.data.copy()
        # Expand Gain to two floats at [4,12), immediately before Tint.
        struct.pack_into("<I", data, 232, 2)
        struct.pack_into("<f", data, self.base + 8, 0.125)
        self.src.write_bytes(data)
        for profile in PROFILES:
            self.write(profile, name="Stone", key="Gain", index=1)
            expected = data.copy()
            struct.pack_into("<f", expected, self.base + 8, -0.5)
            self.assertEqual(self.dst.read_bytes(), expected)
            self.dst.unlink()

        # Moving Gain one float forward aliases part of Tint. Existing
        # inspection stays available, but even an edit to Glass must fail.
        struct.pack_into("<I", data, 236, 8)
        self.src.write_bytes(data)
        for profile in PROFILES:
            read = subprocess.check_output([CLI, "asset", "materials", self.src,
                                            "--profile", profile], cwd=self.root, timeout=15)
            self.assertEqual(json.loads(read)["materials"][0]["properties"]["Gain"], [0.125, 3.5])
            self.write(profile, status=1)

    def test_wrong_texture_stride_even_with_symmetric_property_words(self):
        # A relabelled .13 can have the same valid count and offset (4, 4)
        # for both readers. The 32-byte texture records still expose the mismatch.
        data = material_fixture(version=13)
        data[-16:-16] = bytes(4)
        data.extend(bytes(4))
        for row, prop in ((16, 208), (80, 232)):
            struct.pack_into("<I", data, row + 12, 20)
            struct.pack_into("<II", data, prop + 16, 4, 4)
        struct.pack_into("<Q", data, 128, len(data) - 20)
        self.src.write_bytes(data)
        for profile in PROFILES:
            self.write(profile, name="Steel", status=1)

    def test_rejections_do_not_publish(self):
        for profile in PROFILES:
            for args in (dict(key="Gain", index=1), dict(key="tint"), dict(name="glass"),
                         dict(value="nan"), dict(value="1e100"), dict(index=2**32),
                         dict(dst=self.src), dict(dst=self.root / "wrong.mdf2.13")):
                self.write(profile, status=1, **args)
        self.write("re3-legacy", status=1)
        self.write("re3-rt", status=1)
        for profile in ("re2-rt", "re2", "unknown", ""):
            self.write(profile, status=2)
        self.dst.write_bytes(b"keep")
        self.write("re2-legacy", status=1)


if __name__ == "__main__":
    CLI = Path(sys.argv.pop(1)).resolve()
    unittest.main()
