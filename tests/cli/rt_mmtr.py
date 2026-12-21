"""Generated five-target MMTR directory with shared resources and payloads."""
import json
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import unittest


def row(target, program=0):
    return 16 + (target * 2 + program) * 264


NAMES = row(5)
TABLE = NAMES + 16
DXBC = TABLE + 48
SIGNATURE = DXBC + 48
WRAPPER = SIGNATURE + 8


def fixture():
    data = bytearray(NAMES) + b"foo\0bar\0map\0buf\0"
    struct.pack_into("<4sHHQ", data, 0, b"SDF\0", 5, 2, DXBC)
    data += struct.pack("<QII", NAMES + 8, 123, 0)
    data += struct.pack("<QII16x", NAMES + 12, 456, 0)
    # A bounded container with one non-executable chunk.
    data += struct.pack("<4s16x4I4sI4x", b"DXBC", 1, 48, 1, 36, b"TEST", 4)
    data += b"opaque!!"
    # SPIR-V header, a fragment entry point, one zero-operand instruction and suffix.
    data += struct.pack("<9I8sI", 44, 0x07230203, 0x10000, 0, 3, 0,
                        (5 << 16) | 15, 4, 2, b"main", 1 << 16) + b"main\0"
    for target in range(5):
        for program in range(2):
            at = row(target, program)
            struct.pack_into("<Q", data, at, NAMES + program * 4)
            if target < 4:
                struct.pack_into("<Q", data, at + 16, DXBC)
                struct.pack_into("<I", data, at + 188, 48)
            else:
                struct.pack_into("<Q", data, at + 8, SIGNATURE)
                struct.pack_into("<I", data, at + 184, 8)
                struct.pack_into("<Q", data, at + 48, WRAPPER)
                struct.pack_into("<I", data, at + 204, len(data) - WRAPPER)
            for ptr, count, table in [(112, 246, TABLE + 16), (144, 252, TABLE), (176, 254, TABLE)]:
                struct.pack_into("<Q", data, at + ptr, table)
                data[at + count] = 1
    return data


class RtMasterMaterial(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name)

    def invoke(self, data, bad=False, profile="re3-rt", suffix="2109101635", mesh=False):
        path = self.root / ("test.mmtr." + suffix)
        path.write_bytes(data)
        args = [cli, "asset", "directory", path, "--profile", profile]
        if mesh:
            args += ["--mesh", "invalid"]
        result = subprocess.run(args, capture_output=True, timeout=10)
        self.assertEqual(path.read_bytes(), data)
        self.assertEqual(result.returncode, 1 if bad else 0, result.stderr)
        if bad:
            self.assertFalse(result.stdout)
        else:
            return json.loads(result.stdout)

    def reject(self, changes):
        for pos, fmt, value in changes:
            with self.subTest(pos=pos, value=value):
                data = fixture()
                struct.pack_into("<" + fmt, data, pos, value)
                self.invoke(data, bad=True)

    def test_program_rows_and_aliases(self):
        result = self.invoke(fixture())
        self.assertEqual(result["programs"], ["foo", "bar"])
        self.assertEqual(result["targets"], 5)
        self.assertEqual(result["data_offset"], DXBC)
        self.assertEqual(result["ranges"], {"dxbc": 1, "spirv": 1, "signature": 1})
        self.assertEqual(result["references"], 12)
        self.assertEqual(len(result["tables"]), 2)
        self.assertEqual(len(result["payloads"]), 3)
        for t, target in enumerate(result["rows"]):
            self.assertEqual(len(target), 2)
            for program in target:
                self.assertEqual(program["tables"], [0, None, 1, None, 1])
                expected = ([None, 0, None, None, None, None, None] if t < 4 else
                            [1, None, None, None, None, 2, None])
                self.assertEqual(program["payloads"], expected)
        cb, texture = result["tables"]
        self.assertEqual((cb["stride"], texture["stride"]), (32, 16))
        self.assertEqual(cb["entries"][0]["name"], "buf")
        self.assertEqual(texture["entries"][0]["name"], "map")
        self.assertEqual(int(texture["entries"][0]["name_hash"], 16), 123)
        dx, sig, mod = result["payloads"]
        self.assertEqual((dx["chunks"], sig["kind"]), (1, "signature"))
        self.assertEqual((mod["execution_model"], mod["entry_point"], mod["instructions"]), (4, "main", 2))

    def test_metadata_bounds_and_cross_target_order(self):
        self.reject([(0,"I",0), (4,"H",4), (6,"H",0), (6,"H",65535),
                     (8,"Q",NAMES), (8,"Q",2**64 - 1), (row(0),"Q",16),
                     (row(4,1),"Q",NAMES), (NAMES,"B",0), (TABLE,"Q",DXBC),
                     (TABLE+12,"I",1), (row(0)+112,"Q",TABLE),
                     (row(0)+144,"Q",0), (row(0)+144,"Q",DXBC-15),
                     (row(0)+252,"B",0), (row(1)+252,"B",2)])

    def test_payload_ranges_and_chunk_bounds(self):
        self.reject([(row(1)+16,"Q",0), (row(0)+188,"I",0),
                     (row(2)+16,"Q",2**64 - 1), (row(3)+188,"I",44),
                     (row(4)+8,"Q",DXBC), (row(4)+204,"I",2**32-1),
                     (DXBC,"I",0), (DXBC+24,"I",47), (DXBC+28,"I",2**32-1),
                     (DXBC+32,"I",32), (DXBC+32,"I",41), (DXBC+40,"I",5)])
        for offset in (SIGNATURE-1, SIGNATURE+1):
            data = fixture()
            for program in range(2):
                struct.pack_into("<Q", data, row(4,program)+8, offset)
            self.invoke(data, bad=True)
        for data in (fixture()[:15], fixture()[:-1], fixture()+b"\0"):
            self.invoke(data, bad=True)

    def test_spirv_bounds_entry_and_alias_model(self):
        self.reject([(WRAPPER,"I",43), (WRAPPER+4,"I",0), (WRAPPER+8,"I",0x10600),
                     (WRAPPER+16,"I",0), (WRAPPER+20,"I",1), (WRAPPER+24,"H",0),
                     (WRAPPER+26,"H",0), (WRAPPER+28,"I",3), (WRAPPER+32,"I",0),
                     (WRAPPER+32,"I",3), (WRAPPER+36,"B",0), (WRAPPER+46,"H",2),
                     (WRAPPER+48,"B",65), (WRAPPER+52,"B",65)])
        data = fixture()
        struct.pack_into("<Q", data, row(4)+56, WRAPPER)
        struct.pack_into("<I", data, row(4)+208, len(data)-WRAPPER)
        self.invoke(data, bad=True)

    def test_profile_and_command_boundaries(self):
        self.invoke(fixture(), bad=True, profile="re3-legacy")
        self.invoke(fixture(), bad=True, suffix="1905100741")
        self.invoke(fixture(), bad=True, suffix="1905100741", profile="re3-legacy")
        self.invoke(fixture(), bad=True, mesh=True)


if __name__ == "__main__":
    cli = sys.argv.pop(1)
    unittest.main()
