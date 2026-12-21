"""Small generated records for the RT research probe. No retail data."""
from pathlib import Path
import struct
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "tools"))
import check_rt_layouts as probe


def shader():
    # Four aliases of one DXBC header. The last target has a signature
    # and one wrapped module with an OpEntryPoint, without executable code.
    name = 16 + 5 * 264
    start = name + 4
    data = bytearray(name) + b"row\0"
    struct.pack_into("<4sHHQ", data, 0, b"SDF\0", 5, 1, start)
    data.extend(struct.pack("<4s20xI4x", b"DXBC", 32))
    data.extend(b"sign")
    module = struct.pack("<9I8s", 40, 0x07230203, 0x10000, 0, 2, 0, (5 << 16) | 15, 0, 1, b"main")
    wrapped = module + b"main\0"
    data.extend(wrapped)
    for i in range(4):
        struct.pack_into("<QQ168xI", data, 16 + i * 264, name, start, 32)
    struct.pack_into("<QQQ160xII", data, 16 + 4 * 264, name, start + 32, start + 36, 4, len(wrapped))
    return data


class RtLayouts(unittest.TestCase):
    def test_shader(self):
        data = shader()
        self.assertEqual(probe.mmtr(data), {"targets": 5, "rows_per_target": 1,
                                             "ranges": {"dxbc": 1, "signature": 1, "spirv": 1}})
        module = len(data) - 49
        for offset in (4, 16 + 264, 16 + 184, module - 12, module, module + 4,
                       module + 26, module + 28, len(data) - 4):
            with self.subTest(offset=offset), self.assertRaises(ValueError):
                bad = data.copy()
                bad[offset] ^= 1
                probe.mmtr(bad)
        with self.assertRaises(ValueError):
            probe.mmtr(data[:-1])

    def test_chain(self):
        data = bytearray(424)
        struct.pack_into("<I4s32xQ24xB", data, 0, 46, b"chan", 80, 2)
        for i in range(2):
            name = 256 + i * 84
            struct.pack_into("<QQ4xB", data, 80 + 88 * i, name, name + 4, 1)
            data[name] = 65 + i
        self.assertEqual(probe.chain(data), {"groups": 2, "nodes": 2})
        with self.assertRaises(ValueError):
            probe.chain(data[:-1])
        data[100] = 2
        with self.assertRaises(ValueError):
            probe.chain(data)

    def test_constraints(self):
        data = bytearray(304) + b"A\0\0\0"
        struct.pack_into("<I4s8xQ8x3Q8xQ", data, 0, 19, b"jcns", 48, 64, 1, 15, 80)
        struct.pack_into("<Q50xH", data, 88, 160, 2)
        struct.pack_into("<Q64xQ", data, 176, 304, 304)
        self.assertEqual(probe.jcns(data), {"outputs": 2, "distinct_joints": 1})
        for offset in (0, 48, 146, 248):
            bad = data.copy()
            bad[offset] += 1
            with self.assertRaises(ValueError):
                probe.jcns(bad)
