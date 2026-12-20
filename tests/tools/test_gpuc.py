"""Exercise the isolated GPUC probe on generated data only."""
from pathlib import Path
import struct
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "tools"))
from check_gpuc import probe


def sample():
    data = bytearray(1532)
    struct.pack_into("<4s11I", data, 0, b"GCLO", 3, 1, 3, 0, 0, 0, 0, 1, 3, 1, 0)
    struct.pack_into("<10Q", data, 80, 160, 448, 1508, 1512, 1516, 1528, 484, 1532, 0, 0)
    for i in range(3):
        struct.pack_into("<HHff", data, 448 + 12*i, i, (i+1) % 3, 0.5, 1.0)
    data[484:1508] = struct.pack("<HH", 0, 1) + bytes([255])*1020
    struct.pack_into("<6I", data, 1508, (1 << 10) | (2 << 20), 1, 1, 1, 1, 1)
    return data


class GpucProbe(unittest.TestCase):
    def test_graph(self):
        self.assertEqual(probe(sample())["unique_edges"], 3)

    def test_reject_inconsistent_data(self):
        for offset in (0, 88, 448, 488, 1508, 1516, 1528):
            with self.subTest(offset=offset), self.assertRaises(ValueError):
                data = sample()
                data[offset] ^= 128
                probe(data)
        with self.assertRaises(ValueError):
            probe(sample()[:-1])
