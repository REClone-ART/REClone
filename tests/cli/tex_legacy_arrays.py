"""Independent, image-major BC7 arrays for the read-only legacy pair command."""
import json
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import unittest

CLI = sys.argv.pop(1)


def pack(version, images, high, *, extra=2, width=9, height=6, fmt=98):
    shift = extra if high else 0
    mips = 3 + shift
    flags = (0 if version == 10 else 0x580) | int(not high)
    header = struct.pack("<4sI3H2B4I", b"TEX\0", version, width << shift, height << shift,
                         1, mips, images, fmt, 0xffffffff, 0, flags)
    table, body = bytearray(), bytearray()
    for image in range(images):
        for mip in range(mips):
            w, h = max(1, (width << shift) >> mip), max(1, (height << shift) >> mip)
            pitch = 16 * ((w + 3) // 4)
            size = pitch * ((h + 3) // 4)
            table += struct.pack("<QII", 32 + 16 * images * mips + len(body), pitch, size)
            # Distinct valid mode-6 blocks ensure a wrong image or mip cannot match.
            for block in range(size // 16):
                body += struct.pack("<4B12x", 64, image, mip + 3 - shift, block)
    return bytearray(header + table + body)


def record(data, image, mip):
    return struct.unpack_from("<QII", data, 32 + 16 * (image * data[14] + mip))


class LegacyArrays(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name)

    def cli(self, *args, bad=False):
        result = subprocess.run([CLI, "tex", *map(str, args)], capture_output=True, timeout=15)
        self.assertEqual(result.returncode, int(bad), result.stderr)
        if bad:
            self.assertFalse(result.stdout)
            self.assertTrue(result.stderr)
        else:
            return json.loads(result.stdout)

    def pair(self, version, images):
        low, high = (self.root / f"{s}.tex.{version}" for s in ("low", "high"))
        low.write_bytes(pack(version, images, False))
        high.write_bytes(pack(version, images, True))
        return low, high

    def test_summary_and_layout(self):
        for version in (10, 190820018):
            for images in (32, 64):
                with self.subTest(version=version, images=images):
                    low, high = self.pair(version, images)
                    a, b = low.read_bytes(), high.read_bytes()
                    summary = self.cli("pair", low, high)
                    self.assertNotIn("levels", summary)
                    detail = self.cli("pair", low, high, "--layout")
                    levels = detail.pop("levels")
                    self.assertEqual(summary, detail)
                    self.assertEqual((detail["version"], detail["format"], detail["images"]),
                                     (version, 98, images))
                    self.assertEqual((detail["width"], detail["height"], detail["mips"]), (9, 6, 3))
                    self.assertEqual((detail["companion_width"], detail["companion_height"],
                                      detail["companion_mips"]), (36, 24, 5))
                    self.assertEqual((detail["flags"], detail["companion_flags"]),
                                     (1, 0) if version == 10 else (0x581, 0x580))
                    self.assertEqual((detail["leading_mips"], detail["shared_levels"], len(levels)),
                                     (2, images * 3, images * 3))
                    self.assertEqual(detail["shared_bytes"], len(a) - 32 - 16 * images * 3)
                    for i, row in enumerate(levels):
                        image, mip = divmod(i, 3)
                        offset, pitch, size = record(a, image, mip)
                        other, _, _ = record(b, image, mip + 2)
                        self.assertEqual(row, dict(image=image, mip=mip, companion_mip=mip+2,
                            width=9 >> mip, height=6 >> mip, pitch=pitch, size=size,
                            offset=offset, companion_offset=other))
                    self.assertEqual((low.read_bytes(), high.read_bytes()), (a, b))

    def test_checks_every_image(self):
        low, high = self.pair(10, 64)
        good = high.read_bytes()
        for image, mip in ((0, 2), (32, 3), (63, 4), (0, 0), (63, 1)):
            data = bytearray(good)
            off, _, size = record(data, image, mip)
            if mip < 2:
                data[off + size - 16] = 0  # Invalid BC7 mode in a leading mip.
            else:
                data[off + size - 1] ^= 1  # Valid block, wrong final byte.
            high.write_bytes(data)
            self.cli("pair", low, high, "--layout", bad=True)

    def test_version_and_scope(self):
        low, high = self.pair(190820018, 32)
        other, _ = self.pair(10, 32)
        self.cli("pair", other, high, bad=True)
        self.cli("pair", high, low, bad=True)
        self.cli("pair", low, high, "--storage", "inline", bad=True)
        self.cli("pair", low, high, "--layout", "--layout", bad=True)
        for kwargs in (dict(extra=1), dict(extra=3), dict(width=8), dict(fmt=99)):
            high.write_bytes(pack(190820018, 32, True, **kwargs))
            self.cli("pair", low, high, bad=True)
        high.write_bytes(pack(190820018, 64, True))
        self.cli("pair", low, high, bad=True)
        low.write_bytes(pack(190820018, 32, False, fmt=99))
        high.write_bytes(pack(190820018, 32, True, fmt=99))
        self.cli("pair", low, high, bad=True)
        for n in (1, 9, 31, 33, 65):
            self.cli("pair", *self.pair(10, n), bad=True)
        self.cli("copy", other, self.root / "out.tex.10", bad=True)
        self.assertFalse((self.root / "out.tex.10").exists())

    def test_directory_and_flags(self):
        low, high = self.pair(190820018, 32)
        original = high.read_bytes()
        last = 32 + (32 * 5 - 1) * 16
        for offset, fmt, val in ((4, "I", 10), (28, "I", 0x581), (28, "I", 0x480),
                                 (last, "Q", 2**64 - 1), (last + 8, "I", 0),
                                 (last + 12, "I", 0xffffffff)):
            data = bytearray(original)
            struct.pack_into("<" + fmt, data, offset, val)
            high.write_bytes(data)
            self.cli("pair", low, high, bad=True)
        for data in (original[:last+15], original[:-1], original+b"\0"):
            high.write_bytes(data)
            self.cli("pair", low, high, bad=True)


if __name__ == "__main__":
    unittest.main()
