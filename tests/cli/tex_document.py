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
