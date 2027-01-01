"""Generated RGBA8 pixels and BC1, BC4 and BC7 blocks. No third-party image library or game files needed."""
import argparse
import hashlib
import json
from pathlib import Path
import struct
import subprocess
import tempfile
import unittest


def block(color):
    # Mode 6 stores two RGBA endpoints, one p-bit per endpoint, then weights.
    # Equal endpoints let us predict all pixels directly, including alpha.
    bits = 1 << 6
    for i, channel in enumerate(color):
        bits |= ((channel >> 1) * 129) << (7 + 14 * i)
    bits |= (color[0] & 1) * 3 << 63
    return bits.to_bytes(16, "little")


RED = bytes((255, 1, 1, 127))
BLUE = bytes((0, 0, 254, 128))


def texture(high=False, fmt=99):
    levels = [(3, 2, block(RED)), (1, 1, block(BLUE))]
    if high:
        levels.insert(0, (6, 4, block(RED) + block(BLUE)))
    if fmt in (71, 72, 80):
        red = bytes((255, 0)) + bytes(6) if fmt == 80 else struct.pack("<HHI", 0xf800, 0, 0)
        clear = bytes(8) if fmt == 80 else struct.pack("<HHI", 0, 0xffff, 0xffffffff)
        levels = [(3, 2, red), (1, 1, clear)]
        if high:
            levels.insert(0, (6, 4, red + clear))
    data = bytearray(struct.pack("<4sI3H2BIiII", b"TEX\0", 10, *levels[0][:2], 1,
                                 len(levels), 1, fmt, -1, 0, int(not high)))
    start = 32 + 16 * len(levels)
    for w, _, blocks in levels:
        data.extend(struct.pack("<QII", start, ((w + 3) // 4) * (8 if fmt in (71, 72, 80) else 16), len(blocks)))
        start += len(blocks)
    return data + b"".join(row[2] for row in levels)


def prepend_mip(chain):
    """Prepend one uniform 2D level to a generated legacy companion."""
    w, h = struct.unpack_from("<HH", chain, 8)
    w, h = 2 * w, 2 * h
    fmt, = struct.unpack_from("<I", chain, 16)
    count = chain[14]
    start = 32 + 16 * count
    stride = 4 if fmt == 28 else (16 if fmt in (98, 99) else 8)
    edge = 1 if fmt == 28 else 4
    pitch = ((w + edge - 1) // edge) * stride
    size = pitch * ((h + edge - 1) // edge)
    data = chain[:32]
    struct.pack_into("<HH", data, 8, w, h)
    data[14] += 1
    data += struct.pack("<QII", start + 16, pitch, size)
    for i in range(count):
        offset, row, length = struct.unpack_from("<QII", chain, 32 + 16 * i)
        data += struct.pack("<QII", offset + 16 + size, row, length)
    return data + chain[start:start + stride] * (size // stride) + chain[start:]


class LegacyTexture(unittest.TestCase):
    def run_texture(self, base, high=None, error=False, version=10):
        with tempfile.TemporaryDirectory() as work:
            folder = Path(work)
            path = folder / f"test.tex.{version}"
            path.write_bytes(base)
            args = [cli, "metadata", "texture", path]
            if high is not None:
                sibling = folder / f"large.tex.{version}"
                sibling.write_bytes(high)
                args.extend(["--streaming", sibling])
            result = subprocess.run(args, cwd=folder, capture_output=True, timeout=30)
            self.assertEqual(path.read_bytes(), base)
            if high is not None:
                self.assertEqual(sibling.read_bytes(), high)
            if error:
                self.assertEqual(result.returncode, 1)
                self.assertFalse(result.stdout)
                self.assertTrue(result.stderr)
                return
            self.assertEqual(result.returncode, 0, result.stderr)
            return json.loads(result.stdout)

    def test_linear_and_srgb(self):
        for fmt in (98, 99):
            base, high = texture(False, fmt), texture(True, fmt)
            result = self.run_texture(base, high)
            self.assertEqual(result["srgb"], fmt == 99)
            self.assertTrue(result["paired"])
            expected = [(6, 4, (RED * 4 + BLUE * 2) * 4), (3, 2, RED * 6), (1, 1, BLUE)]
            self.assertEqual(result["mips"], [
                {"width": w, "height": h, "rgba_sha256": hashlib.sha256(pixels).hexdigest()}
                for w, h, pixels in expected])
            self.assertEqual(self.run_texture(base)["mips"], result["mips"][1:])
            self.assertEqual(self.run_texture(high)["mips"], result["mips"])

    def test_eight_byte_blocks(self):
        for fmt in (71, 72, 80):
            with self.subTest(fmt=fmt):
                low, high = texture(False, fmt), texture(True, fmt)
                result = self.run_texture(low, high)
                red = bytes((255, 0, 0, 255))
                clear = bytes((0, 0, 0, 255 if fmt == 80 else 0))
                pixels = [(red * 4 + clear * 2) * 4, red * 6, clear]
                self.assertEqual(result["srgb"], fmt == 72)
                self.assertEqual([x["rgba_sha256"] for x in result["mips"]],
                                 [hashlib.sha256(x).hexdigest() for x in pixels])
                self.assertEqual(self.run_texture(low)["mips"], result["mips"][1:])
                self.run_texture(low[:-1], error=True)
                self.run_texture(low, texture(True, 71 if fmt != 71 else 72), error=True)
                high[-1] ^= 1
                self.run_texture(low, high, error=True)
                struct.pack_into("<I", low, 40, 16)
                self.run_texture(low, error=True)

    def test_re3_streaming_type_and_version(self):
        version = 190820018
        low, high = texture(), texture(True)
        for data, flags in [(low, 1281), (high, 1280)]:
            struct.pack_into("<I", data, 4, version)
            struct.pack_into("<I", data, 28, flags)
        doc = self.run_texture(low, high, version=version)
        self.assertEqual(doc, self.run_texture(texture(), texture(True)))
        self.run_texture(low, error=True)
        self.run_texture(texture(), version=version, error=True)
        self.run_texture(low, texture(True), version=version, error=True)
        struct.pack_into("<I", high, 28, 1408)
        self.run_texture(low, high, version=version, error=True)
        for flags in (2, 64, 4096, 0x80000000):
            struct.pack_into("<I", high, 28, flags)
            self.run_texture(high, version=version, error=True)

    def test_re3_rgba(self):
        version = 190820018
        data = bytearray(struct.pack("<4sI3H2BIiIIQII", b"TEX\0", version, 3, 2, 1, 1, 1,
                                     28, -1, 0, 640, 48, 12, 24) + bytes(range(24)))
        doc = self.run_texture(data, version=version)
        self.assertFalse(doc["srgb"])
        self.assertEqual(doc["mips"][0]["rgba_sha256"], hashlib.sha256(bytes(range(24))).hexdigest())
        self.run_texture(data[:-1], version=version, error=True)
        for off, value in [(16, 95), (40, 16), (44, 23)]:
            bad = bytearray(data)
            struct.pack_into("<I", bad, off, value)
            self.run_texture(bad, version=version, error=True)
        struct.pack_into("<I", data, 4, 10)
        struct.pack_into("<I", data, 28, 0)
        self.run_texture(data, error=True)

    def test_mismatch(self):
        base, high = texture(), texture(True)
        self.run_texture(high, base, error=True)
        self.run_texture(base, texture(True, 98), error=True)
        self.run_texture(base, b"", error=True)
        self.run_texture(base, base, error=True)
        high[-16:] = block(RED)
        self.run_texture(base, high, error=True)

    def test_two_extra_levels(self):
        for version, flags in ((10, 0), (190820018, 1408)):
            for fmt in (71, 72, 80, 98, 99):
                with self.subTest(version=version, fmt=fmt):
                    low, high = texture(False, fmt), prepend_mip(texture(True, fmt))
                    for data, bits in ((low, flags | 1), (high, flags)):
                        struct.pack_into("<I", data, 4, version)
                        struct.pack_into("<I", data, 28, bits)
                    result = self.run_texture(low, high, version=version)
                    self.assertTrue(result["paired"])
                    self.assertEqual(result["mips"], self.run_texture(high, version=version)["mips"])
                    self.assertEqual(result["mips"][2:], self.run_texture(low, version=version)["mips"])
                    self.assertEqual([(m["width"], m["height"]) for m in result["mips"]],
                                     [(12, 8), (6, 4), (3, 2), (1, 1)])

    def test_two_extra_levels_validate_every_shared_mip(self):
        base, high = texture(), prepend_mip(texture(True))
        for i in (2, 3):
            bad = high.copy()
            offset, = struct.unpack_from("<Q", bad, 32 + i * 16)
            bad[offset:offset + 16] = block(BLUE if i == 2 else RED)
            self.run_texture(base, bad, error=True)
        wide = base.copy()
        struct.pack_into("<H", wide, 8, 4)  # Same BC7 block size, different width.
        self.run_texture(wide, high, error=True)
        self.run_texture(base, prepend_mip(high), error=True)
        same = base.copy()
        struct.pack_into("<I", same, 28, 0)
        self.run_texture(base, same, error=True)
        self.run_texture(same, high, error=True)
        self.run_texture(base, prepend_mip(texture(True, 98)), error=True)
        struct.pack_into("<I", high, 28, 1)
        self.run_texture(base, high, error=True)

    def test_two_extra_rgba_levels_keep_type(self):
        version = 190820018
        low = bytearray(struct.pack("<4sI3H2BIiIIQII", b"TEX\0", version, 3, 2, 1, 1, 1,
                                    28, -1, 0, 641, 48, 12, 24) + bytes(range(24)))
        high = prepend_mip(prepend_mip(low))
        struct.pack_into("<I", high, 28, 640)
        result = self.run_texture(low, high, version=version)
        self.assertEqual([m["rgba_sha256"] for m in result["mips"]], [
            hashlib.sha256(pixels).hexdigest() for pixels in
            (bytes(range(4)) * 96, bytes(range(4)) * 24, bytes(range(24)))])
        struct.pack_into("<I", high, 28, 768)
        self.run_texture(low, high, version=version, error=True)

    def test_bad_layout(self):
        for offset, fmt, value in ((0, "I", 1), (4, "I", 34), (8, "H", 4097), (10, "H", 0),
                                   (12, "H", 2), (14, "B", 0), (15, "B", 2), (16, "I", 71),
                                   (20, "I", 0), (24, "I", 1), (28, "I", 2), (32, "Q", 2**64 - 1),
                                   (40, "I", 32), (44, "I", 0), (48, "Q", 64), (64, "B", 0)):
            with self.subTest(offset=offset):
                bad = texture()
                struct.pack_into("<" + fmt, bad, offset, value)
                self.run_texture(bad, error=True)
        for bad in (b"", texture()[:31], texture()[:50], texture()[:-1], texture() + b"x"):
            self.run_texture(bad, error=True)


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--cli", type=Path, required=True)
    cli = parser.parse_args().cli.resolve()
    unittest.main(argv=[__file__])
