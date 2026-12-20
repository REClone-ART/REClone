"""Generated MOT.78 curves with independent byte packing."""
import json
from pathlib import Path
import math
import struct
import subprocess
import sys
import tempfile
import unittest

from directory_tests import motion

cli = sys.argv.pop(1)
table = Path(__file__).resolve().parents[2] / "resources/metadata/motion/tracks.json"
formats = json.loads(table.read_bytes())["families"]["mot78"]["keys"]


def fixture(channel, code, params, values, width=2):
    b = motion()
    b[126] = channel
    flags = (width << 20) | (code << 12) | (274 if channel == 2 else 242)
    off = len(b)
    frames = struct.pack("<2" + {2:"B",4:"H",5:"I"}[width], 0, 10)
    b += frames
    start = len(b)
    b += values
    struct.pack_into("<5I", b, 136, flags, 2, off, start, len(b) if params else 0)
    return b + struct.pack(f"<{len(params)}f", *params)


class Sampler(unittest.TestCase):
    def sample(self, data, frame=5, bad=False):
        with tempfile.TemporaryDirectory() as work:
            path = Path(work) / "anim.mot.78"
            path.write_bytes(data)
            r = subprocess.run([cli, "asset", "sample", path, "--profile", "re3-legacy",
                                "--frame", str(frame)], capture_output=True, timeout=10)
            self.assertEqual(r.returncode, int(bad), r.stderr)
            if not bad:
                return json.loads(r.stdout)[0]["tracks"][0]

    def test_all_encodings(self):
        tested = set()
        for kind in ("vector3", "quaternion"):
            rot = kind == "quaternion"
            for number, info in formats[kind].items():
                code = int(number)
                size = info["size"]
                bits = info.get("bits", 0)
                axis = info.get("axis", 0)
                mode = info["decode"]
                if not rot and code in (65, 66, 67):
                    r = self.sample(fixture(1, code, [1,2,3], bytes(8)))
                    self.assertIn("unsupported", r)
                    self.assertNotIn("value", r)
                    continue
                params = [0] * info.get("params", 0)
                xyz = [0.125, 0.25, 0.375]
                if mode == "axis":
                    xyz = [0.25 if i == axis else 0.0 for i in range(3)]
                elif mode == "uniform":
                    xyz = [0.25]*3
                if bits:
                    mask = (1 << bits) - 1
                    quantities = [mask, mask//2, mask//3] if mode == "packed" else [mask]
                    for i, _ in enumerate(quantities):
                        params[i] = xyz[i] if mode == "packed" else 0.25
                    packed = sum(n << (i*bits) for i,n in enumerate(quantities))
                    raw = bytes(size) + packed.to_bytes(size, info.get("endian", "little"))
                    if mode == "packed":
                        xyz = [v*q/mask for v,q in zip(xyz, quantities)]
                else:
                    values = [0.25] if size == 4 else xyz
                    if size == 16:
                        values = values + [math.sqrt(1-sum(x*x for x in xyz))]
                    first = [0]*(size//4)
                    if size == 16:
                        first[3] = 1
                    raw = struct.pack(f"<{size//2}f", *first, *values)
                if rot:
                    expected = xyz + [1 + math.sqrt(1-sum(x*x for x in xyz))]
                    norm = math.sqrt(sum(x*x for x in expected))
                    expected = [x/norm for x in expected]
                else:
                    expected = [x/2 for x in xyz]
                with self.subTest(kind=kind, code=code):
                    value = self.sample(fixture(2 if rot else 1, code, params, raw))["value"]
                    self.assertEqual(len(expected), len(value))
                    for a,b in zip(value, expected):
                        self.assertAlmostEqual(a,b,places=5)
                tested.add((kind, code))
        self.assertEqual(len(tested), 24)

    def test_scale_and_shortest_arc(self):
        for width in (2,4,5):
            data = fixture(4, 0, [], struct.pack("<6f", 1,1,1, 3,5,7), width)
            self.assertEqual(self.sample(data, 2.5)["value"], [1.5,2,2.5])
            self.assertEqual(self.sample(data, 11)["value"], [3,5,7])
        q = fixture(2, 0, [], struct.pack("<8f", 0,0,0,1, 0,0,0,-1))
        self.assertEqual(self.sample(q)["value"], [0,0,0,1])

    def test_motion_to_mesh(self):
        from skeleton_tests import mesh
        with tempfile.TemporaryDirectory() as work:
            animation = Path(work) / "action.mot.78"
            model = Path(work) / "character.mesh.1902042334"
            model.write_bytes(mesh())
            data = fixture(1, 0, [], struct.pack("<6f", 0, 0, 0, 4, 2, 0))
            animation.write_bytes(data)
            args = [cli, "asset", "pose", animation, "--mesh", model, "--profile", "re3-legacy",
                    "--frame", "5", "--vertex", "1"]
            report = json.loads(subprocess.check_output(args))
            self.assertFalse(report["partial"])
            self.assertEqual(report["vertex"]["bind"], [1, 0, 0])
            self.assertEqual(report["vertex"]["posed"], [3, 1, 0])
            animation.write_bytes(fixture(1, 67, [0,0,0], bytes(8)))
            report = json.loads(subprocess.check_output(args))
            self.assertTrue(report["partial"])
            self.assertEqual(report["unresolved"][0]["encoding"], 67)
            self.assertEqual(report["vertex"]["posed"], report["vertex"]["bind"])
            struct.pack_into("<Q", data, 188, 180)  # root as its own parent
            animation.write_bytes(data)
            self.assertNotEqual(subprocess.run(args, capture_output=True).returncode, 0)

    def test_bad_tracks(self):
        good = fixture(1, 32, [1]*6, bytes(4))
        for off, value in [(136, 0x200112), (140, 0xffffffff), (144, 1), (148, 0), (152, 0)]:
            data = bytearray(good)
            struct.pack_into("<I", data, off, value)
            self.sample(data, bad=True)
        self.sample(good[:-1], bad=True)
        self.sample(good, -1, bad=True)
        self.sample(good, "nan", bad=True)
        good[len(motion())+1] = 0
        self.sample(good, bad=True)


if __name__ == "__main__":
    unittest.main()
