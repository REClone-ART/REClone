"""Synthetic MOT.492 and MOTLIST.524 directories, independent of retail files."""
import json
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import unittest

from skeleton_tests import rt_mesh

cli = sys.argv.pop(1)


def motion(local=True, standalone=False):
    data = bytearray(464 if local else 256)
    struct.pack_into("<I4sIIQQ", data, 0, 492, b"mot ", 0, 250 if standalone or not local else 0, 256, 128)
    struct.pack_into("<Qf", data, 88, 232, 15.5)
    struct.pack_into("<HH4xH", data, 112, 2, 1, 60)
    struct.pack_into("<HBBII", data, 128, 1, 3, 255, 222, 144)
    struct.pack_into("<5I", data, 144, 2 << 20, 1, 0, 192, 0)
    struct.pack_into("<5I", data, 164, 4 << 20, 2, 188, 208, 0)
    struct.pack_into("<2H", data, 188, 0, 12)
    data[232:240] = "walk".encode("utf-16le")
    if local:
        struct.pack_into("<QQ", data, 256, 272, 2)
        struct.pack_into("<QQ52xI", data, 272, 432, 0, 111)
        struct.pack_into("<QQ52xI", data, 352, 444, 272, 222)
        data[432:440] = "root".encode("utf-16le")
        data[444:454] = "child".encode("utf-16le")
    return data


def listing():
    # Physical order differs from slot order. Slot 0 and slot 4 share one clip.
    data = bytearray(128)
    data += motion(False) + motion() + struct.pack("<I4s72x", 13, b"mtre")
    indices = len(data)
    struct.pack_into("<I4s8x4QI", data, 0, 524, b"mlst", 80, indices, 52, 64, 5)
    data[52:60] = "test".encode("utf-16le")
    data[64:72] = "base".encode("utf-16le")
    struct.pack_into("<5Q", data, 80, 384, 0, 848, 128, 384)
    for i, kind in enumerate([1, 1, 2, 1, 1]):
        data += struct.pack("<8xH10xB51x", 10+i, kind)
    return data


class RtMotionTests(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name)

    def inspect(self, data, suffix="mot.492", mesh=False, bad=False, profile="re3-rt"):
        path = self.root / ("input." + suffix)
        path.write_bytes(data)
        args = [cli, "asset", "directory", path, "--profile", profile]
        if mesh:
            model = self.root / "a.mesh.2109108288"
            model.write_bytes(rt_mesh())
            args += ["--mesh", model]
        proc = subprocess.run(args, capture_output=True, timeout=10)
        self.assertEqual(proc.returncode, 1 if bad else 0, proc.stderr)
        self.assertEqual(path.read_bytes(), data)
        if bad:
            self.assertEqual(proc.stdout, b"")
            return
        return json.loads(proc.stdout)

    def test_standalone(self):
        data = motion(standalone=True)
        result = self.inspect(data, mesh=True)
        row, = result["motions"]
        self.assertEqual((row["name"], row["frames"], row["fps"], row["tracks"]), ("walk", 15.5, 60, 2))
        self.assertEqual(row["bone_names"], ["root", "child"])
        self.assertEqual(row["bone_parents"], [-1, 0])
        self.assertEqual(row["animated_joints"], [1])
        self.assertEqual((result["matched_names"], result["matched_animated_names"]), (2, 1))
        self.assertEqual(result["parent_mismatches"], [])
        struct.pack_into("<Q", data, 360, 0)
        self.assertEqual(self.inspect(data, mesh=True)["parent_mismatches"], ["child"])
        data[444:454] = "other".encode("utf-16le")
        self.assertEqual(self.inspect(data, mesh=True)["unmatched_animated_names"], ["other"])

    def test_slots(self):
        doc = self.inspect(listing(), "motlist.524")
        self.assertEqual((doc["list_name"], doc["base_list_path"]), ("test", "base"))
        self.assertEqual((doc["empty_slots"], doc["tree_slots"]), (1, 1))
        self.assertEqual([s["kind"] for s in doc["slots"]], ["motion", "empty", "tree", "motion", "motion"])
        self.assertEqual([s["number"] for s in doc["slots"]], list(range(10, 15)))
        self.assertEqual([s.get("motion_index") for s in doc["slots"]], [1, None, None, 0, 1])
        self.assertEqual([m["skeleton"] for m in doc["motions"]], ["unresolved", "local"])
        data = listing()[:80]
        struct.pack_into("<Q", data, 24, 80)
        struct.pack_into("<I", data, 48, 0)
        self.assertEqual(self.inspect(data, "motlist.524")["slots"], [])

    def test_corrupt_inputs(self):
        for suffix, data, cases in (
            ("mot.492", motion(standalone=True), [
                (0, "I", 78), (12, "I", 300), (16, "Q", 2**64-1), (24, "Q", 120),
                (88, "Q", 250), (96, "f", float("nan")), (120, "H", 0), (128, "H", 2),
                (130, "B", 8), (132, "I", 111), (136, "I", 130), (144, "I", 0),
                (152, "I", 250), (156, "I", 250), (160, "I", 219), (168, "I", 2**32-1),
                (264, "Q", 1), (352, "Q", 432), (360, "Q", 352), (360, "Q", 273)]),
            ("motlist.524", listing(), [
                (0, "I", 99), (16, "Q", 40), (24, "Q", 2**64-1), (32, "Q", 80),
                (40, "Q", 1), (48, "I", 2**32-1), (80, "Q", 96), (104, "Q", 928),
                (128+16, "Q", 384), (128+136, "I", 300), (848, "I", 5),
                (928, "Q", 80), (948, "B", 2), (948+72, "B", 2), (951, "B", 1)])):
            for offset, fmt, value in cases:
                with self.subTest(suffix=suffix, offset=offset, value=value):
                    mutated = data.copy()
                    struct.pack_into("<"+fmt, mutated, offset, value)
                    self.inspect(mutated, suffix, bad=True)
            self.inspect(data[:-16], suffix, bad=True)
            self.inspect(data, suffix, bad=True, profile="re3-legacy")
        self.inspect(listing(), "motlist.524", mesh=True, bad=True)
        self.inspect(listing(), "mot.492", bad=True)
        self.inspect(motion(False), "mot.492", bad=True)


if __name__ == "__main__":
    unittest.main()
