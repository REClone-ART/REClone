"""Pack TEX headers and pixel data independently from the C++ implementation."""
import hashlib
import json
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import unittest

cli = sys.argv.pop(1)
suffix = ".tex.190820018"


def document(w, h, z, count, fmt, pitch, size, data, cube=0):
    header = struct.pack("<4sI3HBBIiII", b"TEX\0", 190820018, w, h, z, 1, count, fmt, -1, cube, 0)
    return header + b"".join(struct.pack("<QII", 32 + 16*count + size*i, pitch, size)
                             for i in range(count)) + data


class TestTex(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name)
        self.src = self.root / ("input" + suffix)
        self.dst = self.root / ("output" + suffix)
        self.raw = self.root / "pixels"

    def run_cli(self, *args, bad=False):
        r = subprocess.run([cli, "tex", *map(str, args)], capture_output=True, timeout=15)
        self.assertEqual(r.returncode, int(bad), r.stderr)
        if not bad:
            return json.loads(r.stdout)

    def test_create_edit_reopen(self):
        raw = bytes(range(24))
        self.raw.write_bytes(raw)
        self.assertTrue(self.run_cli("create-rgba8", self.raw, 3, 2, self.src)["reopened"])
        expected = document(3, 2, 1, 1, 28, 12, 24, raw)
        self.assertEqual(self.src.read_bytes(), expected)
        self.run_cli("create-rgba8", self.raw, 3, 2, self.src, bad=True)
        self.run_cli("create-rgba8", self.raw, 4, 2, self.dst, bad=True)
        self.raw.write_bytes(raw[::-1])
        self.run_cli("replace", self.src, 0, self.raw, self.dst)
        self.assertEqual(self.dst.read_bytes(), expected[:-24]+raw[::-1])
        self.assertEqual(self.src.read_bytes(), expected)

    def test_cube_volume_and_array(self):
        self.src.write_bytes(document(4, 4, 1, 6, 95, 16, 16, bytes(96), 4))
        digest = hashlib.sha256(struct.pack("<4f", 0, 0, 0, 1)*16).hexdigest()
        self.assertEqual(self.run_cli("inspect", self.src, 5, 0, 0)["rgba32f_sha256"], digest)
        self.run_cli("inspect", self.src, 6, 0, 0, bad=True)
        for depth, count in [(2, 1), (1, 2)]:
            self.src.write_bytes(document(1, 1, depth, count, 29, 4, 4, b"aaaabbbb"))
            doc = self.run_cli("inspect", self.src, count-1, 0, depth-1)
            self.assertEqual(doc["rgba8_sha256"], hashlib.sha256(b"bbbb").hexdigest())
            self.run_cli("inspect", self.src, 0, 0, depth, bad=True)

    def test_floats(self):
        values = (2.5, -1.0, 2**-24, 0.125)
        self.src.write_bytes(document(1, 1, 1, 1, 10, 8, 8, struct.pack("<4e", *values)))
        self.run_cli("copy", self.src, self.dst)
        self.assertEqual(self.src.read_bytes(), self.dst.read_bytes())
        self.assertEqual(self.run_cli("inspect", self.dst)["rgba32f_sha256"],
                         hashlib.sha256(struct.pack("<4f", *values)).hexdigest())

    @staticmethod
    def rt(width=8, height=8, count=2, mips=2, fmt=83, flags=0):
        header = struct.pack("<4sI3HBBIiII8x", b"TEX\0", 34, width, height, 1, count, 16*mips,
                             fmt, -1, 0, flags)
        directory, body = bytearray(), bytearray()
        for image in range(count):
            for level in range(mips):
                w, h = max(1, width >> level), max(1, height >> level)
                block = bytes([20+image, 0]) + bytes(6) + bytes([h+1, 0]) + bytes(6)
                if fmt in (71, 72):
                    block = bytes.fromhex("00f8000000000000")
                if fmt in (98, 99):
                    block = bytes([64]) + bytes(15)
                pitch = ((w+3)//4)*len(block)
                size = pitch*((h+3)//4)
                directory += struct.pack("<QII", 40+16*count*mips+len(body), pitch, size)
                body += block*(size//len(block))
        return header + directory + body

    def test_rt_arrays_and_block_formats(self):
        src, dst = self.root/"a.tex.34", self.root/"b.tex.34"
        src.write_bytes(self.rt(32, 32, 32, 3))
        self.run_cli("copy", src, dst)
        self.assertEqual(dst.read_bytes(), src.read_bytes())
        doc = self.run_cli("inspect", dst, 31, 2, 0)
        self.assertEqual((doc["images"], doc["mips"], doc["slice_width"]), (32, 3, 8))
        self.assertEqual(doc["rgba8_sha256"], hashlib.sha256(bytes([51, 9, 0, 255])*64).hexdigest())
        self.run_cli("inspect", src, 32, 0, 0, bad=True)
        self.run_cli("inspect", src, 0, 3, 0, bad=True)
        for fmt in (71, 72, 98, 99):
            src.write_bytes(self.rt(5, 3, 1, 2, fmt))
            self.assertEqual(self.run_cli("inspect", src)["format"], fmt)
        src.write_bytes(self.rt(3, 2, 1, 1, 72))
        self.assertEqual(self.run_cli("inspect", src)["rgba8_sha256"],
                         hashlib.sha256(bytes([255, 0, 0, 255])*6).hexdigest())

    def test_rt_bc1_unorm_copy_and_replace(self):
        src, dst = self.root/"mask.tex.34", self.root/"copy.tex.34"
        original = self.rt(7, 5, 1, 2, 71, flags=0x481)
        src.write_bytes(original)
        self.run_cli("copy", src, dst)
        self.assertEqual(dst.read_bytes(), original)

        # A 3x2 mip occupies one BC1 block. Selector 3 is transparent when c0 <= c1.
        block = struct.pack("<HHI", 0, 0xf800, 0xb4b4b4b4)
        edited = self.root/"edited.tex.34"
        self.raw.write_bytes(block)
        self.run_cli("replace", src, 1, self.raw, edited)
        self.assertEqual(edited.read_bytes(), original[:-8]+block)
        doc = self.run_cli("inspect", edited, 0, 1, 0)
        self.assertEqual((doc["format"], doc["flags"]), (71, 0x481))
        row = bytes.fromhex("000000ff ff0000ff 00000000")
        self.assertEqual(doc["rgba8_sha256"], hashlib.sha256(row*2).hexdigest())

    def test_rt_bc1_companions_require_matching_color_space(self):
        low, high = self.root/"base.tex.34", self.root/"streaming.tex.34"
        low.write_bytes(self.rt(8, 8, 1, 2, 71, flags=0x481))
        high.write_bytes(self.rt(16, 16, 1, 3, 71, flags=0x480))
        self.assertEqual(self.run_cli("pair", low, high)["shared_levels"], 2)
        high.write_bytes(self.rt(16, 16, 1, 3, 72, flags=0x480))
        self.run_cli("pair", low, high, bad=True)

    def test_rt_bc1_round_after_interpolation(self):
        src = self.root / "a.tex.34"
        doc = bytearray(self.rt(4, 4, 1, 1, 72))
        # Repeated row of selectors 0,1,2,3. Compare against linear interpolation
        # of the unexpanded RGB565 endpoints before rounding once to UNORM8.
        doc[-8:] = struct.pack("<HHI", (5 << 11) + (9 << 5) + 2, 0, 0xe4e4e4e4)
        src.write_bytes(doc)
        row = bytearray()
        for scale in (3, 0, 2, 1):
            row.extend(round(255 * scale * value / (3 * limit))
                       for value, limit in ((5, 31), (9, 63), (2, 31)))
            row.append(255)
        self.assertEqual(self.run_cli("inspect", src)["rgba8_sha256"], hashlib.sha256(row*4).hexdigest())

    def test_rt_edit_one_array_level(self):
        src, dst = self.root/"a.tex.34", self.root/"b.tex.34"
        original = self.rt()
        src.write_bytes(original)
        self.raw.write_bytes(bytes(16))
        self.run_cli("replace", src, 1, self.raw, dst)
        self.assertEqual(dst.read_bytes(), original[:168]+bytes(16)+original[184:])
        self.assertEqual(src.read_bytes(), original)
        self.run_cli("copy", src, self.dst, bad=True)
        self.run_cli("replace", src, 4, self.raw, self.root/"c.tex.34", bad=True)

    def test_rt_pair_checks_all_layers(self):
        low, high = self.root/"a.tex.34", self.root/"b.tex.34"
        low.write_bytes(self.rt(flags=1))
        high.write_bytes(self.rt(16, 16, 2, 3))
        self.assertEqual(self.run_cli("pair", low, high)["shared_levels"], 4)
        self.run_cli("pair", high, low, bad=True)
        for wrong in (self.rt(16, 16, 2, 3, flags=128), self.rt(16, 16, 1, 3),
                      self.rt(16, 16, 2, 3, 98), self.rt(16, 16, 2, 2),
                      high.read_bytes()[:-1]+b"\x01"):
            high.write_bytes(wrong)
            self.run_cli("pair", low, high, bad=True)

    def test_rt_pairs_with_two_extra_mips(self):
        low, high = self.root/"a.tex.34", self.root/"b.tex.34"
        for fmt, flags in ((98, 0x180), (99, 0x100)):
            low.write_bytes(self.rt(8, 8, 2, 2, fmt, flags | 1))
            pair = self.rt(32, 32, 2, 4, fmt, flags)
            high.write_bytes(pair)
            self.assertEqual(self.run_cli("pair", low, high)["shared_levels"], 4)
            for index in (2, 3, 6, 7):
                bad = bytearray(pair)
                offset, = struct.unpack_from("<Q", bad, 40+16*index)
                bad[offset+1] ^= 1  # Valid BC7 mode, different shared data.
                high.write_bytes(bad)
                self.run_cli("pair", low, high, bad=True)
            for width, mips in ((16, 4), (8, 2), (64, 5)):
                high.write_bytes(self.rt(width, width, 2, mips, fmt, flags))
                self.run_cli("pair", low, high, bad=True)

    def test_rt_linear_planes(self):
        src, dst = self.root / "source.tex.34", self.root / "copy.tex.34"
        for fmt, pixel, decoded, images, depth, cube in (
            (49, b"\x31\x82", b"\x31\x82\0\xff", 2, 1, 0),
            (61, b"\x17", b"\x17\0\0\xff", 2, 1, 0),
            (28, b"abcd", b"abcd", 1, 1, 0),
            (29, b"abcd", b"abcd", 1, 2, 0),
            (10, struct.pack("<4e", 1, -3, 0.5, 2), struct.pack("<4f", 1, -3, 0.5, 2), 1, 2, 0),
            (10, bytes(8), bytes(16), 6, 1, 4),
        ):
            with self.subTest(fmt=fmt, depth=depth, images=images):
                header = struct.pack("<4sI3HBBIiII8x", b"TEX\0", 34, 2, 2, depth, images, 16,
                                     fmt, -1, cube, 0)
                size = 4 * len(pixel)
                table = b"".join(struct.pack("<QII", 40+16*images+size*i, size//2, size)
                                 for i in range(images))
                src.write_bytes(header + table + bytes(size*(images*depth-1)) + pixel*4)
                self.run_cli("copy", src, dst)
                self.assertEqual(dst.read_bytes(), src.read_bytes())
                dst.unlink()
                doc = self.run_cli("inspect", src, images-1, 0, depth-1)
                key = "rgba32f_sha256" if fmt == 10 else "rgba8_sha256"
                self.assertEqual(doc[key], hashlib.sha256(decoded*4).hexdigest())
                self.assertEqual(doc["cube"], bool(cube))
                self.run_cli("inspect", src, images-1, 0, depth, bad=True)
                self.run_cli("inspect", src, images, 0, 0, bad=True)
                src.write_bytes(src.read_bytes()[:-1])
                self.run_cli("inspect", src, bad=True)

    def test_rt_bc4_volume_and_bc6h_cube(self):
        src = self.root / "source.tex.34"
        volume = struct.pack("<4sI3HBBIiII8xQII", b"TEX\0", 34, 4, 4, 2, 1, 16, 80, -1,
                             0, 0x300, 56, 8, 8)
        src.write_bytes(volume + bytes(8) + b"\x48" + bytes(7))
        doc = self.run_cli("inspect", src, 0, 0, 1)
        self.assertEqual(doc["rgba8_sha256"], hashlib.sha256(b"\x48\0\0\xff"*16).hexdigest())
        # Record size describes one slice, even in a volume.
        src.write_bytes(volume[:-4] + struct.pack("<I", 16) + bytes(16))
        self.run_cli("inspect", src, bad=True)
        header = struct.pack("<4sI3HBBIiII8x", b"TEX\0", 34, 4, 4, 1, 6, 16, 95, -1, 4, 0x700)
        cube = header + b"".join(struct.pack("<QII", 136+16*i, 16, 16) for i in range(6)) + bytes(96)
        src.write_bytes(cube)
        doc = self.run_cli("inspect", src, 5, 0, 0)
        self.assertTrue(doc["cube"])
        self.assertEqual(doc["rgba32f_sha256"],
                         hashlib.sha256(struct.pack("<4f", 0, 0, 0, 1)*16).hexdigest())
        for at, v in ((14, 5), (16, 98), (12, 2), (216, 0x13)):
            bad = bytearray(cube)
            bad[at] = v
            src.write_bytes(bad)
            self.run_cli("inspect", src, bad=True)

    def test_rt_invalid(self):
        src, dst = self.root/"a.tex.34", self.root/"b.tex.34"
        original = self.rt()
        for offset, value in ((4, 10), (12, 2), (14, 0), (15, 17), (15, 0), (16, 28),
                              (20, 0), (24, 4), (28, 2), (32, 1), (39, 1), (40, 0),
                              (48, 0), (52, 1), (56, 104), (72, 255)):
            with self.subTest(offset=offset):
                src.write_bytes(original[:offset]+bytes([value])+original[offset+1:])
                self.run_cli("copy", src, dst, bad=True)
                self.assertFalse(dst.exists())
        for data in (original[:39], original[:-1], original+b"\0", self.rt(1, 1, 1, 2)):
            src.write_bytes(data)
            self.run_cli("inspect", src, bad=True)

    def test_invalid(self):
        sample = document(4, 4, 1, 1, 95, 16, 16, bytes(16))
        for i, x in [(0, 0), (4, 10), (12, 2), (14, 15), (15, 0), (24, 4), (32, 49),
                     (40, 4), (44, 8), (48, 0x13)]:
            self.src.write_bytes(sample[:i]+bytes([x])+sample[i+1:])
            self.run_cli("copy", self.src, self.dst, bad=True)
            self.assertFalse(self.dst.exists())
        for data in (sample[:30], sample[:-1], sample+b"\0"):
            self.src.write_bytes(data)
            self.run_cli("inspect", self.src, bad=True)


if __name__ == "__main__":
    unittest.main()
