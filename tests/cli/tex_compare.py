"""Independent single-image controls for the read-only RE3 TEX comparison."""
import json
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import unittest

CLI = sys.argv.pop(1)
PROFILES = {34: "re3-rt", 190820018: "re3-legacy"}


def bc7(r=0, g=0, b=0, a=0):
    # Mode 6, two identical endpoints, even components, zero p-bits and indices.
    bits = 1 << 6
    for i, value in enumerate((r, g, b, a)):
        bits |= (value // 2) * 129 << (7 + 14 * i)
    return bits.to_bytes(16, "little")


def chain(v, fmt, flags, gap=0, width=5, height=3, images=1):
    mips = 2 + gap
    counts = (images, 16 * mips) if v == 34 else (mips, images)
    data = bytearray(struct.pack("<4sI3H2B4I", b"TEX\0", v, width << gap, height << gap,
                                 1, *counts, fmt, 0xffffffff, 0, flags))
    if v == 34:
        data += bytes(8)
    start = len(data)
    data += bytes(16 * images * mips)
    block = bytes(8) if fmt in (71, 72, 80) else bc7()
    levels = []
    for i in range(images * mips):
        w = max(1, (width << gap) >> (i % mips))
        h = max(1, (height << gap) >> (i % mips))
        pitch = ((w + 3) // 4) * len(block)
        size = pitch * ((h + 3) // 4)
        levels.append(dict(width=w, height=h, pitch=pitch, size=size, offset=len(data)))
        struct.pack_into("<QII", data, start + 16 * i, len(data), pitch, size)
        data += block * (size // len(block))
    return data, dict(flags=flags, levels=levels)


class Comparison(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)

    def invoke(self, v, low, high, *options, fail=False, other=None, action="compare"):
        paths = self.root / f"a.tex.{v}", self.root / f"b.tex.{other or v}"
        for path, data in zip(paths, (low, high)):
            path.write_bytes(data)
        proc = subprocess.run([CLI, "tex", action, *paths, *options], capture_output=True, timeout=20)
        self.assertEqual(proc.returncode, int(fail), proc.stderr)
        self.assertEqual({*self.root.iterdir()}, set(paths))
        for path, data in zip(paths, (low, high)):
            self.assertEqual(path.read_bytes(), data)
            path.unlink()
        if fail:
            self.assertTrue(proc.stderr)
            self.assertFalse(proc.stdout)
        else:
            self.assertFalse(proc.stderr)
            return json.loads(proc.stdout)

    def compare(self, v, a, b, **kwargs):
        return self.invoke(v, a, b, "--profile", PROFILES[v], **kwargs)

    def test_directories_and_differences(self):
        for v in PROFILES:
            bits = 0x600 if v == 34 else 0x580
            for gap in (1, 2, 3):
                with self.subTest(version=v, gap=gap):
                    a, resident = chain(v, 98, bits | 1)
                    b, companion = chain(v, 98, bits, gap)
                    # Only the rightmost three pixels of the 5x3 image change.
                    off = companion["levels"][gap]["offset"] + 16
                    b[off:off+16] = bc7(10, 0, 20, 200)
                    x = self.compare(v, a, b)
                    self.assertEqual((x["version"], x["format"], x["profile"]), (v, 98, PROFILES[v]))
                    self.assertEqual((x["stored_type"], x["type_value"], x["type_name"]),
                                     (bits >> 7, 12, "NormalRoughness"))
                    self.assertEqual((x["resident"], x["companion"]), (resident, companion))
                    self.assertEqual(x["leading_mips"], gap)
                    self.assertFalse(x["encoded_equal"])
                    self.assertFalse(x["decoded_equal"])
                    delta = dict(changed_blocks=1, changed_pixels=3,
                                 changed_channels=[3, 0, 3, 3], max_delta=[10, 0, 20, 200])
                    self.assertEqual(x["totals"], dict(blocks=3, pixels=17, **delta))
                    self.assertEqual(x["levels"][0], dict(mip=0, companion_mip=gap, blocks=2, pixels=15, **delta))
                    self.assertEqual(x["levels"][1], dict(mip=1, companion_mip=gap+1, blocks=1, pixels=2,
                                      changed_blocks=0, changed_pixels=0, changed_channels=[0]*4, max_delta=[0]*4))
                    for opts in ((), ("--layout",)):
                        self.invoke(v, a, b, *opts, action="pair", fail=True)

    def test_independent_equality(self):
        for v in PROFILES:
            for fmt in (71, 98, 99):
                a, _ = chain(v, fmt, 0xf81)
                b, other = chain(v, fmt, 0xf80, 3)
                # Change a valid leading block, outside the shared levels.
                b[other["levels"][0]["offset"] + 1] ^= 2
                x = self.compare(v, a, b)
                self.assertEqual(x["stored_type"], 31)
                self.assertIsNone(x["type_name"])
                self.assertIsNone(x["type_value"])
                self.assertTrue(x["encoded_equal"] and x["decoded_equal"])
                # Different indices outside the logical 2x1 pixels, unchanged decoded colors.
                b[-1] ^= 1
                x = self.compare(v, a, b)
                self.assertFalse(x["encoded_equal"])
                self.assertTrue(x["decoded_equal"])
                self.assertEqual(x["totals"]["changed_blocks"], 1)
                self.assertEqual(x["totals"]["changed_pixels"], 0)
                self.invoke(v, a, b, action="pair", fail=True)

    def test_invalid_inputs(self):
        for v in PROFILES:
            start = 40 if v == 34 else 32
            a, x = chain(v, 98, 1)
            b, y = chain(v, 98, 0, 3)
            for bad in (chain(v, 98, 0, 0)[0], chain(v, 98, 0, 4)[0],
                        chain(v, 99, 0, 3)[0], chain(v, 98, 0, 3, width=6)[0],
                        chain(v, 98, 128, 3)[0], chain(v, 98, 1, 3)[0],
                        b[:-1], b + b"\0", b[:start+63]):
                self.compare(v, a, bad, fail=True)
            self.compare(v, b, a, fail=True)
            # A real difference followed by a malformed row cannot yield a partial report.
            b[y["levels"][3]["offset"] + 1] ^= 1
            for data, layout in ((a, x), (b, y)):
                for row in layout["levels"]:
                    offset = row["offset"] + row["size"] - 16
                    original = data[offset]
                    data[offset] = 0
                    self.compare(v, a, b, fail=True)
                    data[offset] = original
                for off in (0, 4, 12, 14, 15, 20, 24, 28, start+4, start+8, start+12):
                    data[off] ^= 1
                    self.compare(v, a, b, fail=True)
                    data[off] ^= 1
            for fmt, images in ((72, 1), (80, 9), (98, 2)):
                self.compare(v, chain(v, fmt, 1, images=images)[0], chain(v, fmt, 0, 3, images=images)[0], fail=True)
            for flag in (1 << 6, 1 << 12, 1 << 13, 1 << 31):
                self.compare(v, chain(v, 98, flag | 1)[0], chain(v, 98, flag, 3)[0], fail=True)
            if v == 34:
                b[39] = 1
                self.compare(v, a, b, fail=True)

    def test_profile_is_explicit(self):
        a, _ = chain(34, 98, 1)
        b, _ = chain(34, 98, 0, 3)
        for opts in ((), ("--profile",), ("--profile", "re3-legacy"), ("--profile", "re2-rt"),
                     ("--profile", "re3-rt", "--layout"), ("--profile", "re3-rt", "--storage", "inline")):
            self.invoke(34, a, b, *opts, fail=True)
        self.compare(34, a, b, other=190820018, fail=True)


if __name__ == "__main__":
    unittest.main()
