"""Independent standalone MOT.492 channels, mesh binding and range failures."""
import json
import math
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import unittest

from skeleton_tests import rt_mesh


def floats(*values):
    return struct.pack(f"<{len(values)}f", *values)


def motion(clips, end=156, wide=False):
    """Clips are (joint, [(channel bit, encoding, times, data, coefficients), ...])."""
    rows = 128 + 12 * len(clips)
    data = bytearray(rows + 20 * sum(len(channels) for _, channels in clips))
    for index, (joint, channels) in enumerate(clips):
        mask = sum(c[0] for c in channels)
        struct.pack_into("<HBBII", data, 128 + 12 * index, joint, mask, 255, 111 * (joint + 1), rows)
        for channel, codec, times, raw, params in channels:
            tag = (4 if wide else 2) << 20 | codec << 12 | (0x112 if channel == 2 else 0xf2)
            frames = len(data) if times else 0
            if times:
                data += struct.pack("<" + ("H" if wide else "B") * len(times), *times)
            values = len(data)
            data += raw
            unpack = len(data) if params else 0
            data += floats(*params)
            struct.pack_into("<5I", data, rows, tag, len(times) or 1, frames, values, unpack)
            rows += 20
    data += bytes(len(data) % 2)  # UTF-16LE name alignment
    struct.pack_into("<Qf", data, 88, len(data), end)
    data += "sample\0".encode("utf-16le")
    size = len(data)
    data += bytes(-size % 16)
    bones = len(data) + 16
    struct.pack_into("<I4sIIQQ", data, 0, 492, b"mot ", 0, size, len(data), 128)
    struct.pack_into("<HH4xH", data, 112, 2, len(clips), 60)
    data += struct.pack("<QQ", bones, 2)
    data += struct.pack("<QQ52xI8x", bones + 160, 0, 111)
    data += struct.pack("<QQ52xI8x", bones + 170, bones, 222)
    data += "root\0child\0".encode("utf-16le")
    return data


def axis(code=0x43):
    return motion([(1, [(1, code, [0, 35, 156], floats(1, 8, 2), [4, 5, 6])])])


class Sampling(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name)

    def invoke(self, data, frame=0, *, pose=False, bad=False, profile="re3-rt",
               suffix="mot.492", mesh_suffix="mesh.2109108288"):
        path = self.root / ("input." + suffix)
        path.write_bytes(data)
        args = [cli, "asset", "pose" if pose else "sample", path]
        if pose:
            mesh = self.root / ("model." + mesh_suffix)
            mesh.write_bytes(rt_mesh())
            args += ["--mesh", mesh]
        args += ["--profile", profile, "--frame", str(frame)]
        if pose:
            args += ["--vertex", "1"]
        proc = subprocess.run(args, capture_output=True, timeout=10)
        self.assertEqual(proc.returncode, 1 if bad else 0, proc.stderr)
        self.assertEqual(path.read_bytes(), data)
        if bad:
            self.assertEqual(proc.stdout, b"")
            return
        result = json.loads(proc.stdout)
        return result if pose else result[0]

    def test_axis_endpoints_and_fractional_frames(self):
        for i in range(3):
            data = axis(0x41 + i)
            for frame, scalar in [(0, 1), (12.5, 3.5), (35, 8), (95.5, 5), (156, 2), (200, 2)]:
                result = self.invoke(data, frame)
                expected = [4, 5, 6]
                expected[i] = scalar
                self.assertEqual(result["tracks"][0]["value"], expected)
                self.assertEqual(result["frame"], min(frame, 156))

    def test_rotation_sign_and_scale(self):
        data = motion([(1, [
            (2, 0, [0, 256, 512], floats(0,0,0,1, 0,0,0,-1, 0,0,-1,0), []),
            (4, 0, [0, 512], floats(1,1,1, 3,5,7), []),
        ])], end=512, wide=True)
        for frame in (0, 128, 256):
            self.assertEqual(self.invoke(data, frame)["tracks"][0]["value"], [0,0,0,1])
        q, s = self.invoke(data, 384)["tracks"]
        self.assertAlmostEqual(abs(q["value"][2]), math.sqrt(0.5), places=6)
        self.assertAlmostEqual(q["value"][3], math.sqrt(0.5), places=6)
        self.assertEqual(s["value"], [2.5,4,5.5])

    def test_packed_keys(self):
        for bits, width in [(5,2), (8,3), (10,4), (13,5), (16,6), (18,7), (21,8)]:
            mask = (1 << bits) - 1
            word = mask | (mask // 2 << bits) | (mask // 3 << (2 * bits))
            raw = word.to_bytes(width, "big" if width in (5,7) else "little")
            with self.subTest(bits=bits):
                data = motion([(0, [(2, width << 4, [], raw, [.1,.2,.3,0, .1,.1,.1,0])])])
                q = self.invoke(data)["tracks"][0]["value"]
                xyz = [.2, .1 + .2*(mask//2)/mask, .1 + .3*(mask//3)/mask]
                for a, b in zip(q, xyz + [math.sqrt(1 - sum(x*x for x in xyz))]):
                    self.assertAlmostEqual(a, b, places=6)
                if width in (2,4,8):
                    data = motion([(1, [(1, width << 4, [], raw, [1,2,3, 5,6,7])])])
                    value = self.invoke(data)["tracks"][0]["value"]
                    for a, b in zip(value, [6, 6+2*(mask//2)/mask, 7+3*(mask//3)/mask]):
                        self.assertAlmostEqual(a, b, places=5)

    def test_axis_quantization_and_quaternion(self):
        data = motion([(0, [
            (1, 0x22, [], b"\xff\xff", [5,1,2,3]),
            (2, 0x43, [], floats(0.6), []),
        ])])
        translation, rotation = self.invoke(data)["tracks"]
        self.assertEqual(translation["value"], [1,7,3])
        self.assertAlmostEqual(rotation["value"][2], 0.6, places=6)
        self.assertAlmostEqual(rotation["value"][3], 0.8, places=6)

    def test_uniform_translation_and_quantized_rotation(self):
        for codec, raw, parameters in [(0x24, b"\0\0\xff\xff", [4,2]),
                                       (0x44, floats(2,6), [])]:
            data = motion([(0, [
                (1, codec, [0, 10], raw, parameters),
                (2, 0x21, [], b"\xff\xff", [0.25, 0.25]),
                (4, 0, [], floats(1,1,1), []),
            ])])
            t, r, _ = self.invoke(data, 5)["tracks"]
            self.assertEqual(t["value"], [4,4,4])
            self.assertEqual(r["value"][:3], [0.5,0,0])
            self.assertAlmostEqual(r["value"][3], math.sqrt(0.75), places=6)

    def test_unmatched_and_unresolved_are_separate(self):
        data = motion([(0, [(4, 0x44, [], floats(2), [])]),
                       (1, [(1, 0, [], floats(1,2,3), [])])])
        data[-12:] = "other\0".encode("utf-16le")
        pose = self.invoke(data, pose=True)
        self.assertTrue(pose["partial"])
        self.assertEqual(pose["unmatched_bones"], ["other"])
        self.assertEqual(pose["unmatched_channels"], 1)
        self.assertEqual(pose["unresolved"][0]["bone"], "root")
        self.assertEqual(pose["applied_channels"], 0)
        self.assertEqual(pose["vertex"]["bind"], pose["vertex"]["posed"])

    def test_bind_pose_and_hierarchy(self):
        # The child has bind translation X=1. Vertex 1 sits on its pivot.
        child = (1, [(1, 0, [], floats(1,0,0), [])])
        bind = self.invoke(motion([child]), pose=True)
        self.assertFalse(bind["partial"])
        self.assertEqual(bind["vertex"]["bind"], bind["vertex"]["posed"])
        root = (0, [(1, 0, [], floats(2,3,0), []), (2, 0xc0, [], floats(0,0,1), [])])
        result = self.invoke(motion([root, child]), pose=True)
        self.assertEqual(result["applied_channels"], 3)
        self.assertEqual(result["vertex"]["posed"], [1,3,0])
        self.assertEqual(result["root_global"][12:15], [2,3,0])
        # An unknown encoding leaves the matching bind channel alone.
        data = motion([(1, [(1, 0xee, [], bytes(4), [])])])
        self.assertIn("unsupported", self.invoke(data)["tracks"][0])
        unresolved = self.invoke(data, pose=True)
        self.assertTrue(unresolved["partial"])
        self.assertEqual(unresolved["unresolved"][0]["encoding"], 0xee)
        self.assertEqual(unresolved["vertex"]["posed"], [1,0,0])

    def test_exact_constant_alias_only(self):
        c = [(1, 0, [], floats(1,0,0), [])]
        data = motion([(0,c), (1,c)])
        struct.pack_into("<I", data, 152+20+12, 192)
        self.assertEqual(len(self.invoke(data)["tracks"]), 2)
        struct.pack_into("<I", data, 152+20+12, 193)
        self.invoke(data, bad=True)

    def test_known_track_cannot_consume_next_section(self):
        data = motion([(0, [(2, 0x60, [], bytes(6), [0]*8)])])
        self.assertEqual(self.invoke(data)["tracks"][0]["value"], [0,0,0,1])
        for pos, value in [(156, 0), (156, 167), (152, 165), (32, 197)]:
            # Payload [160,166), coefficients [166,198), then the motion name.
            changed = data.copy()
            struct.pack_into("<I", changed, pos, value)
            self.invoke(changed, bad=True)
        # Exact aliasing is limited to constants, even when the tracks agree.
        c = [(1, 0, [0, 10], floats(1,0,0, 2,0,0), [])]
        data = motion([(0,c), (1,c)])
        struct.pack_into("<I", data, 152+20+12, 194)
        self.invoke(data, bad=True)

    def test_corruption_and_wrong_profiles(self):
        good = axis()
        for pos, fmt, value in [(0,"I",524), (131,"B",127), (132,"I",111),
                                (140,"I",0x243112), (144,"I",0xffffffff),
                                (148,"I",140), (148,"I",163), (152,"I",159),
                                (156,"I",174), (160,"B",1), (161,"B",0),
                                (162,"B",157), (171,"f",math.nan), (179,"f",math.inf)]:
            with self.subTest(pos=pos):
                data = good.copy()
                struct.pack_into("<"+fmt, data, pos, value)
                self.invoke(data, bad=True)
        self.invoke(good[:-2], bad=True)
        self.invoke(good, -1, bad=True)
        self.invoke(good, "nan", bad=True)
        self.invoke(good, profile="re3-legacy", bad=True)
        self.invoke(good, suffix="motlist.524", bad=True)
        self.invoke(good, pose=True, mesh_suffix="mesh.1902042334", bad=True)
        bad = motion([(0, [(2, 0, [], floats(0,0,0,0), [])])])
        self.invoke(bad, bad=True)
        bones = struct.unpack_from("<Q", good, 16)[0] + 16
        struct.pack_into("<Q", good, bones + 80 + 8, 0)
        self.invoke(good, pose=True, bad=True)


if __name__ == "__main__":
    cli = sys.argv.pop(1)
    unittest.main()
