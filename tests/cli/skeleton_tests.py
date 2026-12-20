"""Small two-joint legacy mesh with a shared LOD and one triangle."""
import argparse
import json
from pathlib import Path
import struct
import subprocess
import tempfile
import unittest


def mesh():
    data = bytearray(1104)
    def put(at, fmt, *values):
        struct.pack_into("<" + fmt, data, at, *values)

    put(0, "4sIIIHHI13Q", b"MESH", 386270720, len(data), 0, 3, 3, 0,
        136, 0, 0, 288, 0, 0, 0, 888, 0, 784, 800, 0, 816)
    put(136, "4BH", 2, 1, 1, 1, 1)
    put(200, "3Q", 208, 224, 224)
    put(224, "B3xfQQ", 1, 0.5, 240, 256)
    put(256, "BB6xIIHHIII", 0, 1, 3, 4, 0, 0, 3, 0, 0)
    put(288, "II8x4Q2H", 2, 2, 352, 384, 512, 640, 1, 0)
    put(352, "Hh12xHh", 0, -1, 1, 0)
    for group in range(3):
        for bone in range(2):
            x = bone * (-1 if group == 2 else 1)
            put(384 + 128*group + 64*bone, "16f", 1,0,0,0, 0,1,0,0, 0,0,1,0, x,0,0,1)
    put(784, "H", 0)
    put(800, "2H", 2, 1)
    put(816, "3Q", 840, 845, 851)
    put(840, "16s", b"body\0child\0root\0")
    put(888, "3QIIHH", 936, 968, 1096, 128, 8, 4, 4)
    for i, row in enumerate([(0, 12, 0), (1, 8, 36), (2, 4, 60), (4, 16, 72)]):
        put(936 + 8*i, "HHI", *row)
    put(968, "9f", 0,0,0, 1,0,0, 0,1,0)
    for i in range(3):
        put(1040 + i*16, "16B", 0,1,255,0,0,0,0,0, 127,128,0,0,0,0,0,0)
    put(1096, "4H", 0, 1, 2, 0)
    return data


class Skeleton(unittest.TestCase):
    def run_mesh(self, data, profile="re2-legacy", vertex="1", fail=False):
        with tempfile.TemporaryDirectory() as work:
            path = Path(work) / ("sample.mesh.1808312334" if profile == "re2-legacy" else "sample.mesh.1902042334")
            path.write_bytes(data)
            run = subprocess.run([cli, "asset", "skeleton", path, "--profile", profile, "--vertex", vertex],
                                 capture_output=True, timeout=15)
            self.assertEqual(run.returncode, int(fail), run.stderr)
            if fail:
                self.assertFalse(run.stdout)
            else:
                return json.loads(run.stdout)

    def test_remaps_and_lod_alias(self):
        for game in ["re2-legacy", "re3-legacy"]:
            result = self.run_mesh(mesh(), game)
            self.assertEqual(result["bones"], [{"name": "root", "parent": -1}, {"name": "child", "parent": 0}])
            self.assertEqual(result["max_bind_error"], 0)
            self.assertEqual(result["draws"], 1)
            self.assertEqual(result["lods"][0], result["lods"][1])
            self.assertEqual(result["vertex"]["position"], [1, 0, 0])
            self.assertEqual([x["bone"] for x in result["vertex"]["influences"]], [1, 0])
            self.assertNotIn("uv1", result["vertex"])

    def test_bad_mesh(self):
        for at, fmt, value in [(48, "Q", 0), (208, "Q", 2**64-1), (292, "I", 257),
                               (336, "H", 2), (338, "H", 1), (370, "h", 1), (384, "f", float("nan")),
                               (752, "f", 0), (800, "H", 3), (964, "I", 71),
                               (1040, "B", 2), (1048, "B", 0), (1096, "H", 3)]:
            with self.subTest(offset=at):
                data = mesh()
                struct.pack_into("<" + fmt, data, at, value)
                self.run_mesh(data, fail=True)
        self.run_mesh(mesh()[:-1], fail=True)
        self.run_mesh(mesh(), vertex="3", fail=True)


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--cli", type=Path, required=True)
    cli = parser.parse_args().cli.resolve()
    unittest.main(argv=[__file__])
