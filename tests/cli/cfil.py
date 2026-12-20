"""Independent CFIL serialization, opaque byte and rejection tests."""
import json
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import unittest
from uuid import UUID

cli = sys.argv.pop(1)
ids = [UUID(bytes=bytes(range(i,i+16))) for i in range(5)]


def v7(attrs=0):
    return struct.pack("<4sIII16s16sQQ", b"CFIL", 1, attrs, 0xabcdef10, ids[0].bytes_le,
                       ids[1].bytes_le, 64, 80) + ids[2].bytes_le + ids[3].bytes_le*attrs


class Cfil(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name)

    def cli(self, *args, bad=False):
        result = subprocess.run([cli, "cfil", *map(str,args)], cwd=self.root, capture_output=True, timeout=8)
        self.assertEqual(result.returncode, int(bad), result.stderr)
        if not bad:
            return json.loads(result.stdout)

    def test_create(self):
        for masks in [[], [3], [0,1,2,255], [3]*255]:
            path = self.root / f"{len(masks)}.cfil.3"
            self.assertTrue(self.cli("create", path, 12, *masks)["reopened"])
            table = bytes(masks)+bytes((-len(masks))%4) if masks else b"\xff"*4
            self.assertEqual(path.read_bytes(), b"CFIL"+bytes([12,len(masks),0,0])+table+bytes(16))
            self.assertEqual(self.cli("inspect", path)["masks"], masks)
        path = self.root / "created.cfil.7"
        self.cli("create", path, ids[0], ids[2])
        self.assertEqual(path.read_bytes(), struct.pack("<4sI8x16s16xQQ16s", b"CFIL", 1,
                                                        ids[0].bytes_le, 64, 80, ids[2].bytes_le))
        self.cli("create", path, ids[0], bad=True)
        self.cli("create", "overflow.cfil.3", 1, *([2]*256), bad=True)

    def test_preserve_bytes(self):
        blob = b"CFIL"+bytes([2,1,90,91,92,93,94,95])+bytes(range(16))
        source = self.root / "a.cfil.3"
        source.write_bytes(blob)
        self.cli("edit", source, "mask:0", 27, "b.cfil.3")
        self.assertEqual((self.root/"b.cfil.3").read_bytes(), blob[:8]+bytes([27])+blob[9:])
        for n in (0,1):
            src = self.root / f"a{n}.cfil.7"
            src.write_bytes(v7(n))
            result = self.cli("copy", src, f"copy{n}.cfil.7")
            self.assertEqual(result["status_raw"], 0xabcdef10)
            self.assertEqual(result["attributes"], [str(ids[3])]*n)
            self.assertEqual((self.root/f"copy{n}.cfil.7").read_bytes(), v7(n))
            self.cli("edit", src, "layer", ids[4], f"out{n}.cfil.7")
            self.assertEqual((self.root/f"out{n}.cfil.7").read_bytes(),
                             v7(n)[:16]+ids[4].bytes_le+v7(n)[32:])
            self.cli("edit", src, "mask:1", ids[4], "bad.cfil.7", bad=True)
            self.assertEqual(src.read_bytes(),v7(n))
        self.cli("edit", src, "attribute:0", ids[0], "edited.cfil.7")
        self.assertEqual((self.root/"edited.cfil.7").read_bytes(), v7(1)[:-16]+ids[0].bytes_le)

    def test_reject_ambiguous(self):
        path = self.root / "input.cfil.7"
        for off, value in [(0,0),(4,2**32-1),(8,1),(48,32),(48,80),(56,64),(56,96),(60,1)]:
            data = bytearray(v7())
            struct.pack_into("<I",data,off,value)
            path.write_bytes(data)
            self.cli("copy",path,"bad.cfil.7",bad=True)
            self.assertFalse((self.root/"bad.cfil.7").exists())
        for data in [v7()[:-1],v7()+b"x",v7(1)[:80],b"CFIL"+bytes(24)]:
            path.write_bytes(data)
            self.cli("inspect",path,bad=True)
        for data in [b"CFIL"+bytes(24),v7(),b"CFIL"+bytes([1,0,0,0])+bytes([255])*4]:
            path = self.root / "bad.cfil.3"
            path.write_bytes(data)
            self.cli("inspect",path,bad=True)


if __name__ == "__main__":
    unittest.main()
