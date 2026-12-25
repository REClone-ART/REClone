"""Independent fixtures for legacy and RT skeletal meshes."""
import argparse
import hashlib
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


def seven_joint_mesh():
    # Keep the existing legacy triangle, with a larger skeleton and reversed palette.
    template = mesh()
    buf = 1952
    data = template[:288] + bytearray(buf - 288) + template[888:]

    def put(at, fmt, *values):
        struct.pack_into("<" + fmt, data, at, *values)

    put(8, "I", len(data))
    put(18, "H", 8)
    put(80, "Q8xQQ8xQ", buf, 1808, 1824, 1840)
    put(288, "II8x4Q7H", 7, 7, 352, 464, 912, 1360, *reversed(range(7)))
    identity = (1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1)
    put(1824, "7H", *range(1, 8))
    put(1840, "Q", 1904)
    put(1904, "5s", b"body")
    for i in range(7):
        put(352 + 16*i, "Hh", i, 0 if i else -1)
        for start in (464, 912, 1360):
            put(start + 64*i, "16f", *identity)
        put(1848 + 8*i, "Q", 1909 + 3*i)
        put(1909 + 3*i, "3s", f"j{i}".encode("ascii"))
    put(buf, "3Q", buf + 48, buf + 80, buf + 208)
    skin = buf + 152
    put(skin, "16B", 0,1,2,3,4,5,6,255, 90,60,40,30,20,10,5,0)
    return data, skin


def rt_mesh():
    # One group with two 24-byte draws. The second uses its own local indices.
    data = bytearray(1392)

    def put(at, fmt, *values):
        struct.pack_into("<" + fmt, data, at, *values)

    put(0, "4sIIIHHI13Q", b"MESH", 21041600, len(data), 0, 3, 3, 0,
        128, 0, 0, 304, 0, 0, 864, 944, 0, 784, 800, 0, 816)
    put(128, "4BHBB", 1, 1, 2, 18, 2, 0, 0)
    put(136, "4f", 0, 0, 0, 2)
    box = (0, 0, 0, 1, 1, 1, 1, 1)
    put(152, "8fQQ", *box, 192, 208)
    put(208, "B3xfQQ", 1, 0.25, 224, 240)
    put(240, "BB6xII", 7, 2, 7, 10)
    put(256, "6I", 0, 3, 0, 0, 0, 0)
    put(280, "6I", 0, 6, 4, 3, 0, 0)
    put(304, "II8x4Q2H", 2, 2, 368, 400, 528, 656, 1, 0)
    put(368, "Hh12xHh", 0, -1, 1, 0)
    for group in range(3):
        for bone in range(2):
            x = bone * (-1 if group == 2 else 1)
            put(400 + 128*group + 64*bone, "16f", 1,0,0,0, 0,1,0,0, 0,0,1,0, x,0,0,1)
    put(784, "H", 0)
    put(800, "2H", 2, 1)
    put(816, "3Q", 840, 845, 851)
    put(840, "16s", b"body\0child\0root\0")
    put(864, "2Q", 2, 880)
    put(880, "16f", *box, *box)
    put(944, "4QIIHHIIiQ", 1008, 1048, 1360, 0, 312, 20, 5, 5, 0, 0, -1048, 0)
    for i, row in enumerate([(0, 12, 0), (1, 8, 84), (2, 4, 140), (3, 4, 168), (4, 16, 196)]):
        put(1008 + 8*i, "HHI", *row)
    put(1048, "21f", 0,0,0, 1,0,0, 0,1,0, 0,0,1, 1,0,1, 0,1,1, 1,1,1)
    for i in range(7):
        put(1132 + i*8, "8b", 0,0,127,0, 127,0,0,-128)
        put(1188 + i*4, "ee", 0.25, 0.5)
        put(1216 + i*4, "ee", -1, 2)
        put(1244 + i*16, "16B", 0,1,255,0,0,0,0,0, 127,128,0,0,0,0,0,0)
    put(1360, "10H", 0,1,2,0, 0,1,2, 1,3,2)
    return data


def material_mesh():
    data = rt_mesh()
    struct.pack_into("<H", data, 18, 4)
    data[129] = 2
    data[280] = 1
    struct.pack_into("<2H", data, 784, 3, 0)
    struct.pack_into("<4Q16s", data, 816, 848, 850, 856, 861, b"a\0child\0root\0b\0")
    return data


def rt_materials(names=("a", "b"), mask="Test/Mask.rtex"):
    # Two 80-byte rows, two texture slots in the first, no textures in the second.
    data = bytearray(288)
    struct.pack_into("<4sHHQ", data, 0, b"MDF\0", 1, 2, 0)

    def label(value):
        at = len(data)
        data.extend((value + "\0").encode("utf-16le"))
        return at

    labels = [label(name) for name in names]
    master = label("Library/Model.mmtr")
    key = label("Tint")
    for i, (slot, path) in enumerate((("Color", "Test/Color.tex"), ("Mask", mask))):
        struct.pack_into("<Q8xQQ", data, 176+32*i, label(slot), label(path), 0)
    for i in range(2):
        struct.pack_into("<Q8I5Q", data, 16+80*i, labels[i], 100+i, 16, 1, 2-2*i,
                         0, 0, 9, 0x80000000, 240+24*i, 176+64*i, 288, len(data), master)
        struct.pack_into("<Q8xIHH", data, 240+24*i, key, 4, 3, 0)
        data.extend(struct.pack("<4f", 0, 0.125, 0.5, i))
    return data


class Skeleton(unittest.TestCase):
    def run_mesh(self, data, profile="re2-legacy", vertex="1", fail=False):
        with tempfile.TemporaryDirectory() as work:
            suffix = {"re2-legacy": 1808312334, "re3-legacy": 1902042334, "re3-rt": 2109108288}[profile]
            path = Path(work) / f"sample.mesh.{suffix}"
            path.write_bytes(data)
            run = subprocess.run([cli, "asset", "skeleton", path, "--profile", profile, "--vertex", vertex],
                                 capture_output=True, timeout=15)
            self.assertEqual(path.read_bytes(), data)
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

    def test_legacy_seven_active_influences(self):
        data, skin = seven_joint_mesh()
        result = self.run_mesh(data, "re3-legacy", "0")
        vertex = result["vertex"]
        self.assertEqual(vertex["palette_indices"], [0,1,2,3,4,5,6,255])
        self.assertEqual(vertex["weights"], [90,60,40,30,20,10,5,0])
        self.assertEqual([x["bone"] for x in vertex["influences"]], list(reversed(range(7))))
        for item, weight in zip(vertex["influences"], vertex["weights"]):
            self.assertAlmostEqual(item["weight"], weight / 255)
        self.assertLess(result["max_bind_error"], 1e-6)
        # The seventh active index must resolve. An inactive sentinel may be ignored.
        bad = data.copy()
        bad[skin + 6] = 7
        self.run_mesh(bad, "re3-legacy", fail=True)
        bad = data.copy()
        bad[skin + 14] -= 1
        self.run_mesh(bad, "re3-legacy", fail=True)

    def test_rt_model(self):
        result = self.run_mesh(rt_mesh(), "re3-rt", "6")
        self.assertEqual(result["profile"], "re3-rt")
        self.assertEqual(result["vertices"], 7)
        self.assertEqual(result["material_names"], ["body"])
        self.assertEqual(result["bones"], [{"name": "root", "parent": -1}, {"name": "child", "parent": 0}])
        self.assertEqual(result["palette"], [1, 0])
        self.assertEqual(result["max_bind_error"], 0)
        self.assertEqual(result["lods"], [{"first_draw": 0, "draw_count": 2, "distance": 0.25, "triangles": 3}])
        self.assertEqual(result["draw_ranges"][1], {"group": 7, "material_slot": 0, "first_index": 3,
                                                   "index_count": 6, "base_vertex": 3, "vertex_count": 4})
        self.assertEqual(result["bounds"]["maximum"], [1, 1, 1])
        self.assertEqual(result["bounds"]["radius"], 2)
        self.assertEqual(result["bounds"]["palette_boxes"], 2)
        vertex = result["vertex"]
        self.assertEqual(vertex["position"], [1, 1, 1])
        self.assertEqual(vertex["uv0"], [0.25, 0.5])
        self.assertEqual(vertex["uv1"], [-1, 2])
        self.assertEqual(vertex["handedness"], -1)
        self.assertEqual([x["bone"] for x in vertex["influences"]], [1, 0])

    def test_rt_implicit_weight(self):
        data = rt_mesh()
        data[1251] = 1
        data[1252:1260] = bytes([100, 60, 40, 30, 12, 8, 3, 0])
        data[1246] = 0
        result = self.run_mesh(data, "re3-rt", "0")
        self.assertTrue(result["implicit_last_weight"])
        self.assertEqual(result["nonzero_eighth_weights"], 1)
        self.assertEqual(result["vertex"]["weights"], [100, 60, 40, 30, 12, 8, 3, 2])
        last = struct.unpack("<f", struct.pack("<f", 2/255))[0]
        self.assertEqual(result["vertex"]["influences"][-1], {"bone": 0, "weight": last})
        data[1251] = 2  # Invalid index in the now active final lane.
        self.run_mesh(data, "re3-rt", fail=True)
        old = mesh()
        old[1048] = 126
        self.run_mesh(old, "re3-legacy", fail=True)
        old[1055] = 1  # Legacy stores all eight weights explicitly.
        self.assertEqual(self.run_mesh(old, "re3-legacy", "0")["vertex"]["weights"][-1], 1)

    def test_bad_rt_mesh(self):
        self.run_mesh(mesh(), "re3-rt", fail=True)
        self.run_mesh(rt_mesh(), "re3-legacy", fail=True)
        self.run_mesh(rt_mesh(), "re3-rt", "7", True)
        for offset, fmt, value in (
                (4, "I", 386270720), (16, "H", 5), (24, "Q", 136), (32, "Q", 208), (56, "Q", 192),
                (64, "Q", 304), (72, "Q", 0), (80, "Q", 928), (128, "B", 2), (130, "B", 1),
                (131, "B", 1), (132, "H", 3), (134, "B", 1), (135, "B", 1),
                (148, "f", 0.1), (152, "f", float("nan")), (168, "f", 0.5), (184, "Q", 200),
                (192, "Q", 2**64-1), (216, "Q", 208), (224, "Q", 244), (240+8, "I", 8),
                (256, "H", 1), (272, "I", 16), (292, "I", 2), (300, "I", 1),
                (308, "I", 3), (352, "H", 2), (386, "h", 1), (400, "f", float("nan")),
                (800, "H", 3), (832, "Q", 880), (864, "Q", 3), (872, "Q", 888), (880, "f", 2),
                (944, "Q", 992), (952, "Q", 1056), (960, "Q", 1364), (968, "Q", 1),
                (976, "I", 308), (980, "I", 24), (984, "H", 4), (986, "H", 4), (988, "I", 4),
                (996, "i", -1), (1000, "Q", 8), (1040, "H", 5), (1044, "I", 198),
                (1244, "B", 2), (1252, "B", 128), (1259, "B", 1), (1359, "B", 1), (1366, "H", 2),
                (1376, "H", 4), (1391, "B", 1)):
            with self.subTest(offset=offset):
                data = rt_mesh()
                struct.pack_into("<" + fmt, data, offset, value)
                self.run_mesh(data, "re3-rt", fail=True)
        for size in (127, 192, 303, 879, 1000, 1379, 1380, 1391, 1408):
            data = (rt_mesh() + bytes(16))[:size]
            struct.pack_into("<I", data, 8, size)
            self.run_mesh(data, "re3-rt", fail=True)

    def test_rt_material_binding(self):
        with tempfile.TemporaryDirectory() as work:
            model = Path(work) / "model.mesh.2109108288"
            material = Path(work) / "model.mdf2.21"
            model.write_bytes(material_mesh())
            material.write_bytes(rt_materials())
            options = ["--profile", "re3-rt"]
            args = [cli, "asset", "skeleton", model, *options, "--material", material, "--vertex", "6"]
            bound = json.loads(subprocess.check_output(args))
            direct = json.loads(subprocess.check_output([cli, "asset", "materials", material, *options]))
            self.assertEqual(bound["materials"], list(reversed(direct["materials"])))
            self.assertEqual(bound["material_names"], ["b", "a"])
            self.assertEqual([m["mdf_index"] for m in bound["materials"]], [1, 0])
            self.assertEqual(bound["draw_ranges"][1]["material_slot"], 1)
            self.assertEqual(bound["materials"][0]["textures"], {})
            row = bound["materials"][1]
            self.assertEqual(row["master"], "natives/stm/library/model.mmtr.2109101635")
            self.assertEqual(row["textures"], {"Color": "natives/stm/test/color.tex.34",
                                                "Mask": "natives/stm/test/mask.rtex.5"})
            self.assertEqual(row["properties"]["Tint"], [0.125, 0.5, 0])
            self.assertEqual((row["name_hash"], row["shader_type"], row["flags"]), (100, 9, 0x80000000))
            self.assertEqual(material.read_bytes(), rt_materials())
            self.assertEqual(model.read_bytes(), material_mesh())

            def reject(data):
                material.write_bytes(data)
                run = subprocess.run(args, capture_output=True, timeout=15)
                self.assertEqual(run.returncode, 1, run.stderr)
                self.assertFalse(run.stdout)
                self.assertEqual(material.read_bytes(), data)

            reject(rt_materials(("a", "A")))
            reject(rt_materials(("a", "a")))
            reject(rt_materials()[:-1])
            reject(rt_materials()+b"\0")
            for offset, fmt, value in ((6, "H", 1), (40, "I", 1), (44, "I", 1), (56, "Q", 176),
                                       (64, "Q", 175), (72, "Q", 289), (80, "Q", 2**64-1),
                                       (144, "Q", 176), (200, "Q", 9), (256, "I", 8), (260, "I", 5)):
                with self.subTest(offset=offset):
                    bad = rt_materials()
                    struct.pack_into("<"+fmt, bad, offset, value)
                    reject(bad)

    def test_rt_texture_mount(self):
        with tempfile.TemporaryDirectory() as work:
            root = Path(work)
            stm = root / "natives/stm"
            tex = stm / "Test/Color.tex.34"
            high = stm / "streaming/test/color.tex.34"
            target = tex.with_name("Mask.rtex.5")
            model = root / "model.mesh.2109108288"
            material = root / "model.mdf2.21"
            model.write_bytes(material_mesh())
            material.write_bytes(rt_materials())
            tex.parent.mkdir(parents=True)
            high.parent.mkdir(parents=True)
            block = bytes.fromhex("00f8000000000000")

            def header(w, n, flags):
                return struct.pack("<4sI3HBBIiII8x", b"TEX\0", 34, w, w, 1, 1, 16*n, 71, -1, 0, flags)

            low = header(4, 1, 0x481) + struct.pack("<QII", 56, 8, 8) + block
            stream = header(8, 2, 0x480) + struct.pack("<QIIQII", 72, 16, 32, 104, 8, 8) + block*5
            desc = struct.pack("<4s12I2f4x", b"RTEX", 5, 4, 61, 512, 512, 1, 0, 0, 1, 1, 0, 0, 1., 1.)
            direct = [cli, "asset", "materials", material, "--profile", "re3-rt"]
            bound = [cli, "asset", "skeleton", model, "--profile", "re3-rt"]
            args = [*direct, "--stm", stm]

            def read(command):
                return json.loads(subprocess.check_output(command, timeout=15))

            def reject(command, code=1):
                result = subprocess.run(command, capture_output=True, timeout=15)
                self.assertEqual(result.returncode, code, result.stderr)
                self.assertFalse(result.stdout)
                if code == 1:
                    self.assertIn(b"natives/stm/", result.stderr)

            # No implicit filesystem search, even if a basename or older suffix matches.
            self.assertNotIn("texture_resources", read(direct))
            (stm / tex.name).write_bytes(low)
            tex.with_suffix(".10").write_bytes(low)
            report = read(args)
            self.assertEqual(report["missing_textures"], ["natives/stm/test/color.tex.34",
                                                         "natives/stm/test/mask.rtex.5"])
            self.assertEqual([r["status"] for r in report["texture_resources"]], ["missing"]*2)
            tex.write_bytes(low)
            target.write_bytes(desc)
            report = read(args)
            self.assertEqual(report["missing_textures"], [])
            first, second = report["texture_resources"]
            self.assertEqual((first["status"], first["width"]), ("resident", 4))
            self.assertEqual((second["kind"], second["status"]), ("rtex", "descriptor"))
            self.assertEqual((second["fields"]["Width"], second["fields"]["Format"]), (512, 61))
            self.assertNotIn("rgba8_sha256", second)
            high.write_bytes(stream)
            report = read([*bound, "--stm", stm, "--vertex", "0", "--material", material])
            self.assertEqual(report["texture_resources"], read(args)["texture_resources"])
            self.assertEqual([r["texture_bindings"] for r in report["materials"]],
                             [{}, {"Color": 0, "Mask": 1}])
            high_row = report["texture_resources"][0]
            self.assertEqual((high_row["status"], high_row["width"], high_row["shared_levels"]),
                             ("streaming", 8, 1))
            self.assertEqual(high_row["streaming_key"], "natives/stm/streaming/test/color.tex.34")
            self.assertEqual(high_row["rgba8_sha256"], hashlib.sha256(b"\xff\0\0\xff"*64).hexdigest())
            self.assertEqual((tex.read_bytes(), high.read_bytes(), target.read_bytes()), (low, stream, desc))
            high.write_bytes(header(16, 3, 0x480) + struct.pack(
                "<QIIQIIQII", 88, 32, 128, 216, 16, 32, 248, 8, 8) + block*21)
            row = read(args)["texture_resources"][0]
            self.assertEqual((row["width"], row["shared_levels"]), (16, 1))
            high.write_bytes(stream)
            material.write_bytes(rt_materials(mask="test/color.tex"))
            report = read(args)
            self.assertEqual(len(report["texture_resources"]), 1)
            self.assertEqual(report["materials"][0]["texture_bindings"], {"Color": 0, "Mask": 0})
            material.write_bytes(rt_materials(mask="Streaming/Test/Color.tex"))
            reject(args)
            material.write_bytes(rt_materials())
            tex.unlink()
            reject(args)  # A companion alone cannot establish the pair.
            tex.write_bytes(low)
            for bad in (stream[:-1], stream[:-1]+b"\x01", stream[:16]+b"H"+stream[17:]):
                high.write_bytes(bad)
                reject(args)
            high.write_bytes(stream)
            for bad in (desc[:-1], desc+b"\0", b"XXXX"+desc[4:], desc[:4]+b"\4"+desc[5:],
                        desc[:16]+bytes(4)+desc[20:], desc[:28]+b"\2"+desc[29:],
                        desc[:52]+struct.pack("<f", float("nan"))+desc[56:]):
                target.write_bytes(bad)
                reject(args)
            target.write_bytes(desc)
            tex.write_bytes(low[:-1])
            reject(args)
            for command in ([*bound, "--stm", stm], [*direct, "--x64", stm], [*direct, "--stm", ""],
                            [*bound, "--material", material, "--stm", stm, "--stm", stm],
                            [*direct[:-1], "re3-legacy", "--stm", stm]):
                reject(command, 2)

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
