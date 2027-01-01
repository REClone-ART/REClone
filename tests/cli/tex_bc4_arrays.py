"""Generated nine-image BC4 array pairs with distinct data for each image and mip."""
import json
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import unittest

CLI = sys.argv.pop(1)
TYPES = {10: 0, 190820018: 0x180, 34: 0x200}


def texture(version, high, *, images=9, extra=3, width=9, height=5, fmt=80, flags=None):
    skip = extra if high else 0
    mips = 3 + skip
    counts = (images, 16 * mips) if version == 34 else (mips, images)
    if flags is None:
        flags = TYPES[version] | int(not high)
    header = struct.pack("<4sI3H2B4I", b"TEX\0", version, width << skip, height << skip,
                         1, *counts, fmt, 0xffffffff, 0, flags)
    if version == 34:
        header += bytes(8)
    directory = bytearray()
    payload = bytearray()
    for i in range(images):
        for m in range(mips):
            w = max(1, (width << skip) >> m)
            h = max(1, (height << skip) >> m)
            pitch = ((w + 3) // 4) * 8
            size = pitch * ((h + 3) // 4)
            off = len(header) + 16 * mips * images + len(payload)
            directory += struct.pack("<QII", off, pitch, size)
            payload += struct.pack("<BBHI", i, m + 4 - skip, w, h) * (size // 8)
    return bytearray(header + directory + payload)


class TestBC4ArrayPairs(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)

    def cli(self, v, low, high, *options, bad=False):
        a, b = [self.root / f"{n}.tex.{v}" for n in ("resident", "companion")]
        a.write_bytes(low)
        b.write_bytes(high)
        p = subprocess.run([CLI, "tex", "pair", a, b, *options], capture_output=True, timeout=15)
        self.assertEqual(p.returncode, int(bad), p.stderr)
        self.assertEqual((a.read_bytes(), b.read_bytes()), (low, high))
        if bad:
            self.assertTrue(p.stderr)
            self.assertFalse(p.stdout)
        else:
            return json.loads(p.stdout)

    def test_summary_and_layout(self):
        for v, flags in TYPES.items():
            with self.subTest(version=v):
                a, b = texture(v, False), texture(v, True)
                plain = self.cli(v, a, b)
                full = self.cli(v, a, b, "--layout")
                rows = full.pop("levels")
                self.assertEqual(plain, full)
                self.assertEqual(plain, dict(version=v, format=80, images=9, width=9, height=5,
                    mips=3, flags=flags | 1, companion_width=72, companion_height=40,
                    companion_mips=6, companion_flags=flags, leading_mips=3,
                    shared_levels=27, shared_bytes=9 * 64))
                start = 40 if v == 34 else 32
                self.assertEqual(len(rows), 27)
                for k, row in enumerate(rows):
                    i, m = divmod(k, 3)
                    w, h, pitch, size = [(9, 5, 24, 48), (4, 2, 8, 8), (2, 1, 8, 8)][m]
                    off = struct.unpack_from("<Q", a, start + k * 16)[0]
                    other = struct.unpack_from("<Q", b, start + (i * 6 + 3 + m) * 16)[0]
                    self.assertEqual(row, dict(image=i, mip=m, companion_mip=m + 3, width=w,
                        height=h, pitch=pitch, size=size, offset=off, companion_offset=other))

    def test_no_general_three_mip_rule(self):
        for v in TYPES:
            for opts in (dict(images=1), dict(images=8), dict(images=10), dict(fmt=71)):
                with self.subTest(version=v, opts=opts):
                    a, b = texture(v, False, **opts), texture(v, True, **opts)
                    self.cli(v, a, b, bad=True)
                    self.cli(v, a, b, "--layout", bad=True)
            a = texture(v, False)
            self.cli(v, a, texture(v, True, extra=4), bad=True)
            self.cli(v, a, texture(v, True, images=8), bad=True)
            self.cli(v, a, texture(v, True, fmt=71), bad=True)
            for extra in (1, 2):
                b = texture(v, True, extra=extra)
                # The existing general TEX.34 operation still accepts one or two.
                self.cli(v, a, b, bad=v != 34)
                self.cli(v, a, b, "--layout", bad=True)

    def test_invalid_leading_or_shared_rows(self):
        for v in TYPES:
            a, b = texture(v, False), texture(v, True)
            start = 40 if v == 34 else 32
            for m in range(3):
                broken = b.copy()
                struct.pack_into("<I", broken, start + 16 * (8 * 6 + m) + 8, 0)
                self.cli(v, a, broken, "--layout", bad=True)
            for i, m in [(0, 3), (4, 4), (8, 5)]:
                broken = b.copy()
                off, _, size = struct.unpack_from("<QII", broken, start + 16 * (i * 6 + m))
                broken[off + size - 1] ^= 1
                self.cli(v, a, broken, bad=True)
            self.cli(v, a, b[:-1], bad=True)
            self.cli(v, a + b"\0", b, bad=True)
            self.cli(v, a, texture(v, True, flags=TYPES[v] ^ 0x80), bad=True)
            self.cli(v, b, a, bad=True)
        for pos in (15, 32, 39):
            broken = texture(34, True)
            broken[pos] |= 1
            self.cli(34, texture(34, False), broken, "--layout", bad=True)


if __name__ == "__main__":
    unittest.main()
