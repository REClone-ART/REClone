"""Generated samples for the legacy directory readers."""
import argparse
import json
from pathlib import Path
import struct
import subprocess
import tempfile
import unittest

from skeleton_tests import mesh


def chain():
    # Two groups share a terminal string. Only the second group has two nodes.
    b = bytearray(608)
    struct.pack_into("<I4s", b, 0, 21, b"chan")
    struct.pack_into("<7Q5B", b, 16, 0, 240, 0, 304, 0, 112, len(b), 2, 1, 1, 0, 0)
    b[94:104] = bytes(range(1, 11))
    struct.pack_into("<Q16xI", b, 112, 0, 17)
    struct.pack_into("<Q6fIIffBBHI", b, 240, 0, 1, 2, 3, 4, 5, 6, 0xffaa0123,
                     0x7, 0.125, 0.25, 2, 0, 0, 0x80000001)
    for i, (start, count) in enumerate([(416, 1), (480, 2)]):
        struct.pack_into("<QQIB3xI", b, 304 + i * 48, 400, start, 17, count, 0x80000042)
    b[400:410] = "root\0".encode("utf-16le")
    struct.pack_into("<f16xI4xBB", b, 544 + 32, 0.5, 0x98765432, 1, 3)
    return b


def motion():
    b = bytearray(256)
    struct.pack_into("<I4sIIQQ", b, 0, 78, b"mot ", 0, 164, 164, 124)
    struct.pack_into("<Q4fHHBBH", b, 80, 116, 10, -1, 0, 10, 1, 1, 0, 0, 60)
    b[116:124] = "run\0".encode("utf-16le")
    struct.pack_into("<HBBII5I", b, 124, 0, 1, 255, 123, 136, 2 << 20, 1, 0, 156, 0)
    struct.pack_into("<QQQ", b, 164, 180, 1, 260)
    b.extend(bytes(4))
    struct.pack_into("<I", b, 248, 123)
    return b + "root\0".encode("utf-16le")


class Directories(unittest.TestCase):
    def run_file(self, suffix, data, game="re3", bad=False, match=False, mesh_data=None):
        with tempfile.TemporaryDirectory() as work:
            folder = Path(work)
            p = folder / ("test." + suffix)
            p.write_bytes(data)
            args = [cli, "asset", "directory", p, "--profile", game + "-legacy"]
            if match:
                target = folder / ("a.mesh." + ("1808312334" if game == "re2" else "1902042334"))
                target.write_bytes(mesh() if mesh_data is None else mesh_data)
                args += ["--mesh", target]
            run = subprocess.run(args, capture_output=True, timeout=10)
            self.assertEqual(run.returncode, int(bad), run.stderr)
            if bad:
                self.assertFalse(run.stdout)
            else:
                return json.loads(run.stdout)

    def test_chain_directory(self):
        doc = self.run_file("chain.21", chain(), "re2", match=True)
        self.assertEqual(doc["header_bytes_94_103"], list(range(1, 11)))
        self.assertEqual(doc["matched_names"], 2)
        self.assertEqual(doc["settings"], [{"id": 17, "filter_path": None}])
        self.assertEqual(doc["collisions"], [{
            "position": [1, 2, 3], "pair_position": [4, 5, 6],
            "joint_hash": "0xffaa0123", "pair_joint_hash": "0x00000007",
            "radius": 0.125, "lerp": 0.25, "shape": 2, "filter_flags": 0x80000001}])
        self.assertEqual([len(g["nodes"]) for g in doc["groups"]], [1, 2])
        group = doc["groups"][1]
        self.assertEqual(group["terminal_name"], "root")
        self.assertEqual(group["terminal_hash"], "0x80000042")
        self.assertEqual(group["setting_id"], 17)
        self.assertEqual(group["nodes"][1], {"angle_mode": 1, "collision_shape": 3,
                         "collision_radius": 0.5, "constraint_joint_hash": "0x98765432"})

    def test_chain_hash_candidates(self):
        b = chain()
        # Case-sensitive MurmurHash3 over UTF-16LE names. Zero means no request.
        struct.pack_into("<II", b, 272, 0xaba7de3c, 0)  # root
        struct.pack_into("<I", b, 328, 0xaba7de3c)
        struct.pack_into("<I", b, 376, 0xf8dfd3bb)  # Root
        struct.pack_into("<I", b, 596, 0xa3913c81)  # child
        self.assertNotIn("joint_hashes", self.run_file("chain.21", b, "re2"))
        doc = self.run_file("chain.21", b, "re2", match=True)
        self.assertEqual(doc["joint_hashes"], [
            {"hash": "0xa3913c81", "candidates": 1, "bone_index": 1},
            {"hash": "0xaba7de3c", "candidates": 1, "bone_index": 0},
            {"hash": "0xf8dfd3bb", "candidates": 0, "bone_index": None}])
        duplicate = mesh()
        duplicate[845:851] = b"root\0\0"
        doc = self.run_file("chain.21", b, "re2", match=True, mesh_data=duplicate)
        self.assertEqual(doc["joint_hashes"][1],
                         {"hash": "0xaba7de3c", "candidates": 2, "bone_index": None})

    def test_chain_optional_tables(self):
        b = chain() + bytes(248)
        struct.pack_into("<Q", b, 48, 792)
        b[75:77] = bytes([1, 1])
        struct.pack_into("<Q20xB", b, 792, 824, 2)
        struct.pack_into("<Q", b, 112, 840)
        b[840:] = "α.cfil\0".encode("utf-16le")
        b[400:410] = "test\0".encode("utf-16le")
        doc = self.run_file("chain.21", b, "re2", match=True)
        self.assertEqual(doc["link_node_counts"], [2])
        self.assertEqual(doc["wind_count"], 1)
        self.assertEqual(doc["settings"][0]["filter_path"], "α.cfil")
        self.assertEqual(doc["unmatched_names"], ["test", "test"])
        for at, val in [(48, 784), (64, 0), (64, 800), (792, 0), (792, 832), (112, 838)]:
            broken = b.copy()
            struct.pack_into("<Q", broken, at, val)
            self.run_file("chain.21", broken, "re2", bad=True)

    def test_chain_invalid_regions(self):
        b = chain()
        self.run_file("chain.21", b, "re3", bad=True)
        self.run_file("chain.24", b, "re2", bad=True)
        for size in (0, 103, 239, 295, 399, 607):
            self.run_file("chain.21", b[:size], "re2", bad=True)
        for offset in (24, 40, 56, 304, 312):
            for value in (0, 96, len(b), 2**64 - 1):
                broken = b.copy()
                struct.pack_into("<Q", broken, offset, value)
                self.run_file("chain.21", broken, "re2", bad=True)
        for at, fmt, val in [(0, "I", 24), (4, "I", 0), (16, "Q", 112), (32, "Q", 240),
                             (40, "Q", 232), (56, "Q", 120), (112, "Q", 402),
                             (240, "Q", 416), (290, "H", 1), (290, "H", 256),
                             (280, "f", float("nan")), (304, "Q", 401), (304, "Q", 606),
                             (312, "Q", 320), (312, "Q", 408), (324, "B", 2),
                             (400, "H", 0xd800), (576, "f", float("inf"))]:
            with self.subTest(offset=at, value=val):
                broken = b.copy()
                struct.pack_into("<" + fmt, broken, at, val)
                self.run_file("chain.21", broken, "re2", bad=True)

    def test_motion_and_remap(self):
        data = motion()
        doc = self.run_file("mot.78", data, match=True)
        self.assertEqual(doc["matched_names"], 1)
        self.assertEqual(doc["motions"][0]["tracks"], 1)
        for offset, value in [(128, 45), (132, 5000), (136, 0), (140, 0), (148, 900), (180, 700)]:
            bad = bytearray(data)
            struct.pack_into("<I", bad, offset, value)
            self.run_file("mot.78", bad, bad=True)
        self.run_file("motbank.3", data, bad=True)

    def test_bank_and_list(self):
        bank = bytearray(72)
        struct.pack_into("<I4s8xQ16xIQ", bank, 0, 3, b"mbnk", 44, 1, 72)
        bank.extend("dir/run.motlist\0".encode("utf-16le"))
        self.assertEqual(self.run_file("motbank.3", bank)["list_paths"], ["dir/run.motlist"])
        self.run_file("motbank.3", bank[:-2], bad=True)
        clip = motion()
        data = bytearray(88)
        struct.pack_into("<I4s8xQQ16xI3QI4s", data, 0, 99, b"mlst", 52, 88 + len(clip),
                         3, 0, 76, 88, 5, b"mtre")
        data.extend(clip + bytes(72))
        doc = self.run_file("motlist.99", data)
        self.assertEqual((len(doc["motions"]), doc["tree_slots"], doc["empty_slots"]), (1, 1, 1))
        self.run_file("motlist.99", data[:-1], bad=True)

    def test_motion_bank_dependencies_and_exact_masks(self):
        bank = bytearray(144)
        struct.pack_into("<I4s8xQQQI", bank, 0, 3, b"mbnk", 96, 44, 68, 2)
        bank[44:62] = "変数A.uvar\0".encode("utf-16le")
        bank[68:86] = "骨😀.jmap\0".encode("utf-16le")
        path = "歩行/run.motlist"
        struct.pack_into("<QiIQ", bank, 96, 144, -2147483648, 0xffffffff, 0xfedcba9876543210)
        struct.pack_into("<QiIQ", bank, 120, 144, 2147483647, 0, 1)
        bank.extend((path + "\0").encode("utf-16le"))
        doc = self.run_file("motbank.3", bank)
        self.assertEqual((doc["uvar_path"], doc["jmap_path"]), ("変数A.uvar", "骨😀.jmap"))
        self.assertEqual(doc["list_paths"], [path, path])
        self.assertEqual(doc["bank_entries"], [
            {"path": path, "bank_id": -2147483648, "bank_type": 4294967295,
             "bank_type_mask_bits": "0xfedcba9876543210"},
            {"path": path, "bank_id": 2147483647, "bank_type": 0,
             "bank_type_mask_bits": "0x0000000000000001"},
        ])
        self.run_file("motbank.3", bank, game="re2", bad=True)

    def test_bank_table_limits(self):
        def pack(count, start=44):
            header = struct.pack("<I4s8xQ16xI", 3, b"mbnk", start, count)
            row = struct.pack("<QiIQ", 44 + 24 * count, -1, 0, 0)
            return header + row * count + b"x\0\0\0"

        self.assertEqual(len(self.run_file("motbank.3", pack(4096))["bank_entries"]), 4096)
        for data in (pack(0), pack(4097), pack(1, 43), pack(1, 2**64 - 1),
                     pack(1)[:67], pack(1)[:43], pack(1)[:4] + b"mlst" + pack(1)[8:]):
            self.run_file("motbank.3", data, bad=True)

    def test_bank_path_boundaries(self):
        bank = bytearray(88)
        struct.pack_into("<I4s8xQQQI", bank, 0, 3, b"mbnk", 64, 0, 0, 1)
        struct.pack_into("<Q", bank, 64, 88)
        bank.extend("ok\0".encode("utf-16le"))
        doc = self.run_file("motbank.3", bank)
        self.assertIsNone(doc["uvar_path"])
        self.assertIsNone(doc["jmap_path"])
        for at, ptr in ((24, 42), (24, 65), (24, 64), (32, 86), (32, 89), (32, len(bank)),
                        (32, 2**64 - 1), (64, 0), (64, 4), (64, 72), (64, 92)):
            with self.subTest(at=at, ptr=ptr):
                bad = bank.copy()
                struct.pack_into("<Q", bad, at, ptr)
                self.run_file("motbank.3", bad, bad=True)
        for text in (b"\x00\xd8", b"\x00\xdc", b"\x1f\x00", b"\x7f\x00", b"A\x00" * 1024):
            self.run_file("motbank.3", bank[:88] + text + bytes(2), bad=True)
        self.run_file("motbank.3", bank[:88] + b"A\x00" * 1023 + bytes(2))
        # Bytes in a row must never terminate a path starting before it.
        struct.pack_into("<Q", bank, 24, 60)
        bank[60:64] = "xy".encode("utf-16le")
        self.run_file("motbank.3", bank, bad=True)
        bank[62:64] = bytes(2)
        self.assertEqual(self.run_file("motbank.3", bank)["uvar_path"], "x")

    def test_effects(self):
        for suffix, game, extra in [("efx.1769669", "re2", b""),
                                    ("efx.2228526", "re3", bytes(12))]:
            header = struct.pack("<4s8I", b"efxr", 1, 1, 5, 0, 0, 0, 0, 0) + extra
            data = header + b"test\0" + bytes(16)
            self.assertEqual(self.run_file(suffix, data, game)["entries"], ["test"])
            self.run_file(suffix, data[:-1], game, bad=True)
            self.run_file(suffix, header + b"testX" + bytes(16), game, bad=True)
            self.run_file(suffix, data, "re3" if game == "re2" else "re2", bad=True)

    def test_re2_effect_texture_field(self):
        names = "map\0光\0".encode("utf-8")
        header = struct.pack("<4s8I", b"efxr", 1, 1, len(names), 0, 1, 0, 0, 0)
        path = "test.tex\0".encode("utf-16le")
        prefix = header + names
        data = prefix + struct.pack("<12xI28xI", 110, len(path)//2) + path + bytes(16)
        doc = self.run_file("efx.1769669", data, "re2")
        self.assertEqual(doc["entries"], ["光"])
        self.assertEqual(doc["field_names"], ["map"])
        self.assertEqual(doc["field_textures"], ["test.tex"])
        for offset, value in [(12, 196), (44, 1), (44, 0xffffffff), (48, 0), (48 + len(path) - 2, 1)]:
            bad = bytearray(data)
            struct.pack_into("<I", bad, len(prefix) + offset, value)
            self.run_file("efx.1769669", bad, "re2", bad=True)
        self.run_file("efx.1769669", data[:-1], "re2", bad=True)

    def test_material(self):
        end = 16 + 4*264
        header = struct.pack("<4sHHQ", b"SDF\0", 4, 1, end + 3)
        data = bytearray(header + struct.pack("<Q256x", end)*4 + b"p0\0" + bytes(4))
        doc = self.run_file("mmtr.1808160001", data, "re2")
        self.assertEqual(doc["programs"], ["p0"])
        struct.pack_into("<Q", data, 280, end + 1)
        self.run_file("mmtr.1905100741", data, bad=True)

    def test_remap_values(self):
        import math
        b = bytearray(364)
        struct.pack_into("<I4s9Q", b, 0, 11, b"jcns", 0, 48, 0, 64, 1, 15, 0, 80, 0)
        struct.pack_into("<QQ32xHH", b, 80, 144, 232, 1, 1)
        struct.pack_into("<QQ4f12xfBxB", b, 152, 208, 220, 0, 0, 0, 1, math.pi/2, 0, 1)
        b[208:220] = "child\0".encode("utf-16le")
        b[220:230] = "root\0".encode("utf-16le")
        struct.pack_into("<QQQ8x8B4f", b, 232, 288, 300, 208, 1, 1, 1, 0, 0, 2, 0, 0, 0, 0, 0, 1)
        struct.pack_into("<ffBB", b, 288, 0, 100, 3, 0)
        struct.pack_into("<Q4x6f5B3x4f", b, 300, 208, 0, 0, -90, 0, 0, 100,
                         1, 1, 2, 0, 0, 0, 0, 0, 1)
        with tempfile.TemporaryDirectory() as folder:
            model = Path(folder) / "body.mesh.1808312334"
            model.write_bytes(mesh())
            path = Path(folder) / "test.jcns.11"
            path.write_bytes(b)
            args = [cli, "asset", "constraints", path, "--mesh", model, "--profile", "re2-legacy"]
            rest = json.loads(subprocess.check_output(args))
            self.assertFalse(rest["applied"])
            self.assertEqual(rest["outputs"][0]["value"], 1)
            angle = -math.pi / 16
            delta = ["--delta", "child", "0", "0", str(math.sin(angle)), str(math.cos(angle))]
            moved = json.loads(subprocess.check_output(args + delta))
            self.assertAlmostEqual(moved["cones"][0], 0.75, places=5)
            self.assertAlmostEqual(moved["outputs"][0]["value"], 0.84375 + 0.25, places=5)
            for offset, fmt, value in [(160, "Q", 208), (196, "f", 0), (266, "B", 2),
                                       (296, "B", 9), (300, "Q", 290), (320, "f", float("nan")),
                                       (337, "B", 2)]:
                bad = bytearray(b)
                struct.pack_into("<" + fmt, bad, offset, value)
                path.write_bytes(bad)
                result = subprocess.run(args, capture_output=True)
                self.assertEqual((result.returncode, result.stdout), (1, b""), offset)

    def test_constraints(self):
        b = bytearray(276)
        struct.pack_into("<I4s9Q", b, 0, 11, b"jcns", 0, 48, 0, 64, 1, 15, 0, 80, 0)
        struct.pack_into("<QQ32xHH", b, 80, 144, 208, 1, 1)
        struct.pack_into("<Q", b, 152, 276)
        struct.pack_into("<QQQ8xBB", b, 208, 264, 0, 276, 1, 0)
        b.extend("root\0".encode("utf-16le"))
        doc = self.run_file("jcns.11", b, "re2", match=True)
        self.assertEqual((doc["matched_names"], doc["cone_drivers"]), (1, 1))
        b[273] = 1
        self.run_file("jcns.11", b, "re2", bad=True)


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--cli", type=Path, required=True)
    cli = parser.parse_args().cli.resolve()
    unittest.main(argv=[__file__])
