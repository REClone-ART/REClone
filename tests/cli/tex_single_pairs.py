"""Independent, generated single-image TEX pairs with three extra streaming levels."""
import json
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import unittest

CLI = sys.argv.pop(1)
LEGACY = 190820018
# Raw type bits from the two header layouts. No game identity is inferred.
CASES = ((LEGACY, 71, 0x400), (LEGACY, 98, 0x580), (LEGACY, 99, 0x500),
         (34, 71, 0x480), (34, 98, 0x600), (34, 99, 0x580))


def make(version, fmt, flags, extra=0, width=9, height=5, images=1):
    mips = 3 + extra
    counts = (images, 16 * mips) if version == 34 else (mips, images)
    header = struct.pack("<4sI3H2B4I", b"TEX\0", version, width << extra, height << extra,
                         1, *counts, fmt, 0xffffffff, 0, flags)
    if version == 34:
        header += bytes(8)
    directory = bytearray()
    data = bytearray()
    for i in range(images):
        for j in range(mips):
            w, h = max(1, (width << extra) >> j), max(1, (height << extra) >> j)
            unit = 8 if fmt in (71, 72, 80) else 16
            pitch = ((w + 3) // 4) * unit
            size = pitch * ((h + 3) // 4)
            offset = len(header) + 16 * mips * images + len(data)
            directory += struct.pack("<QII", offset, pitch, size)
            block = struct.pack("<BBHI", 0x40, i, 4 + j - extra, 0x12345678)
            data += block * (size // 8)
    return bytearray(header + directory + data)


class TestSinglePairs(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)

    def pair(self, v, low, high, *args, bad=False, other=None):
        a = self.root / f"base.tex.{v}"
        b = self.root / f"full.tex.{other or v}"
        a.write_bytes(low)
        b.write_bytes(high)
        p = subprocess.run([CLI, "tex", "pair", a, b, *args], capture_output=True, timeout=15)
        self.assertEqual(p.returncode, int(bad), p.stderr)
        self.assertEqual((a.read_bytes(), b.read_bytes()), (low, high))
        self.assertEqual(set(self.root.iterdir()), {a, b})
        a.unlink()
        b.unlink()
        if bad:
            self.assertTrue(p.stderr)
            self.assertFalse(p.stdout)
        else:
            return json.loads(p.stdout)

    def test_summary_and_layout(self):
        for v, fmt, bits in CASES:
            with self.subTest(version=v, fmt=fmt):
                a, b = make(v, fmt, bits | 1), make(v, fmt, bits, 3)
                summary = self.pair(v, a, b)
                layout = self.pair(v, a, b, "--layout")
                rows = layout.pop("levels")
                unit = 8 if fmt == 71 else 16
                self.assertEqual(layout, summary)
                self.assertEqual(summary, dict(version=v, format=fmt, images=1, flags=bits | 1,
                    width=9, height=5, mips=3, companion_width=72, companion_height=40,
                    companion_flags=bits, companion_mips=6, leading_mips=3, shared_levels=3,
                    shared_bytes=8 * unit))
                start = 40 if v == 34 else 32
                # The leading 72x40, 36x20, 18x10 levels occupy 180 + 45 + 15 blocks.
                self.assertEqual(rows, [dict(image=0, mip=j, companion_mip=j + 3, width=w, height=h,
                    pitch=pitch * unit, size=size * unit, offset=start + 48 + at * unit,
                    companion_offset=start + 96 + (240 + at) * unit)
                    for j, (w, h, pitch, size, at) in enumerate(
                        ((9, 5, 3, 6, 0), (4, 2, 1, 1, 6), (2, 1, 1, 1, 7)))])

    def test_mismatch_and_invalid_modes(self):
        for v, fmt, bits in CASES:
            start = 40 if v == 34 else 32
            a, b = make(v, fmt, bits | 1), make(v, fmt, bits, 3)
            for m in range(3, 6):
                bad = b.copy()
                offset, _, size = struct.unpack_from("<QII", bad, start + m * 16)
                bad[offset + size - 1] ^= 1
                self.pair(v, a, bad, bad=True)
                self.pair(v, a, bad, "--layout", bad=True)
            if fmt != 71:
                for m in range(3):
                    bad = b.copy()
                    offset, _, size = struct.unpack_from("<QII", bad, start + m * 16)
                    bad[offset + size - 16] = 0
                    self.pair(v, a, bad, "--layout", bad=True)
                # Equal bytes alone cannot make an invalid BC7 mode valid.
                a[-16] = b[-16] = 0
                self.pair(v, a, b, bad=True)

    def test_scope_and_structure(self):
        for v in (LEGACY, 34):
            a, b = make(v, 99, 0x501), make(v, 99, 0x500, 3)
            self.pair(v, b, a, bad=True)
            for wrong in (make(v, 98, 0x500, 3), make(v, 99, 0x580, 3), make(v, 99, 0x501, 3),
                          make(v, 99, 0x500, 3, width=10), make(v, 99, 0x500, 4), b[:-1], b + b"\0"):
                self.pair(v, a, wrong, "--layout", bad=True)
            for fmt, images in ((72, 1), (80, 1), (99, 2)):
                self.pair(v, make(v, fmt, 1, images=images), make(v, fmt, 0, 3, images=images), bad=True)
            for delta in (1, 2):
                ordinary = make(v, 99, 0x500, delta)
                self.pair(v, a, ordinary, "--layout", bad=True)
                self.pair(v, a, ordinary, bad=v != 34)
        for v in (10, 11):
            self.pair(v, make(v, 71, 1), make(v, 71, 0, 3), bad=True)

    def test_headers_and_extents(self):
        for v in (LEGACY, 34):
            low, high = make(v, 71, 0x401), make(v, 71, 0x400, 3)
            start = 40 if v == 34 else 32
            for offset in (0, 4, 12, 14, 15, 20, 24, 28, start, start + 16 * 2 + 12):
                with self.subTest(version=v, offset=offset):
                    broken = low.copy()
                    broken[offset] ^= 1
                    self.pair(v, broken, high, bad=True)
            for end in (7, start - 1, start + 16 * 6 - 1, len(high) - 1):
                self.pair(v, low, high[:end], "--layout", bad=True)
            # Matching reserved bits are still invalid, even when bit 0 is correct.
            self.pair(v, make(v, 71, 0x2401), make(v, 71, 0x2400, 3), bad=True)
            if v == 34:
                high[39] = 1
                self.pair(v, low, high, "--layout", bad=True)

    def test_versions(self):
        self.pair(LEGACY, make(LEGACY, 71, 1), make(34, 71, 0, 3), other=34, bad=True)


if __name__ == "__main__":
    unittest.main()
