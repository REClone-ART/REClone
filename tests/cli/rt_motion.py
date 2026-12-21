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
        self.assertEqual([m["skeleton"] for m in doc["motions"]], ["shared", "local"])
        self.assertEqual(doc["motions"][0]["owner_slot"], 0)
        self.assertEqual(doc["motions"][0]["owner_index"], 1)
        data = listing()[:80]
        struct.pack_into("<Q", data, 24, 80)
        struct.pack_into("<I", data, 48, 0)
        self.assertEqual(self.inspect(data, "motlist.524")["slots"], [])

    def test_axis_translation_ranges(self):
        for codec in (0x41, 0x42, 0x43):
            data = motion(standalone=True)
            data[130] = 1
            struct.pack_into("<I", data, 12, 248)
            struct.pack_into("<Q", data, 88, 208)
            data[208:218] = "test".encode("utf-16le") + bytes(2)
            struct.pack_into("<5I", data, 144, 0x2000F2 | codec << 12, 3, 184, 224, 236)
            struct.pack_into("<3B", data, 184, 0, 35, 156)
            struct.pack_into("<6f", data, 224, 0, 1, 2, 3, 4, 5)
            self.assertEqual(self.inspect(data)["motions"][0]["tracks"], 1)
            for pos, value in ((156, 228), (160, 0), (160, 237), (160, 2**32-1)):
                bad = data.copy()
                struct.pack_into("<I", bad, pos, value)
                self.inspect(bad, bad=True)
            # Body has space, but another reference starts inside the parameter range.
            bad = data.copy()
            struct.pack_into("<II", bad, 156, 188, 200)
            self.inspect(bad, bad=True)
            struct.pack_into("<II", bad, 156, 200, 236)
            self.inspect(bad, bad=True)
            data[130] = 2  # A quaternion with the same tag can omit the vector parameters.
            struct.pack_into("<I", data, 160, 0)
            self.inspect(data)

    def test_shared_skeleton_requires_more_than_matching_counts(self):
        data = listing()
        struct.pack_into("<I", data, 128+132, 0x1234)
        rows = self.inspect(data, "motlist.524")["motions"]
        self.assertEqual(rows[0]["bones"], rows[1]["bones"])
        self.assertEqual([m["skeleton"] for m in rows], ["unresolved", "local"])
        self.assertEqual(rows[0]["binding"], "hash_mismatch")

    def test_sequence_ids_and_bounds(self):
        # Embed one motion. Its offsets are relative to the motion, not the list.
        item = motion(False) + bytes(256)
        struct.pack_into("<IQ", item, 12, 504, 512)
        struct.pack_into("<Q", item, 48, 256)
        item[116] = 1
        struct.pack_into("<Q", item, 256, 272)
        struct.pack_into("<QQ4xI", item, 280, 336, 448, 2)
        struct.pack_into("<4sI", item, 336, b"CLIP", 43)
        struct.pack_into("<I24xi", item, 448, 0xffffffff, 7)
        data = listing()[:96] + item + struct.pack("<20xB51x", 1)
        struct.pack_into("<Q", data, 24, 608)
        struct.pack_into("<I", data, 48, 1)
        struct.pack_into("<Q", data, 80, 96)
        result = self.inspect(data, "motlist.524")["motions"][0]
        self.assertEqual(result["sequences"], [
            {"clip_offset": 336, "clip_version": 43, "track_ids": [-1, 7]}])
        for pos, fmt, value in [(48, "Q", 2**64-1), (256, "Q", 255), (280, "Q", 400),
                                (288, "Q", 447), (288, "Q", 449), (300, "I", 2**32-1),
                                (336, "I", 0), (340, "I", 34)]:
            bad = data.copy()
            struct.pack_into("<"+fmt, bad, 96+pos, value)
            self.inspect(bad, "motlist.524", bad=True)
        struct.pack_into("<I", data, 96+300, 0)
        self.assertEqual(self.inspect(data, "motlist.524")["motions"][0]["sequences"][0]["track_ids"], [])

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
