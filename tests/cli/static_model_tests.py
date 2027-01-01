"""Generate two independent legacy asset tables. No game files needed."""

import argparse
import hashlib
import json
import math
from pathlib import Path
import struct
import subprocess
import tempfile
import unittest
import zlib

from texture_tests import BLUE, RED, prepend_mip, texture


def mesh_fixture():
    data = bytearray(656)
    struct.pack_into("<4sIIIHHI13Q", data, 0, b"MESH", 386270720, len(data), 0, 0, 2, 0,
                     136, 0, 0, 0, 0, 0, 0, 384, 0, 320, 0, 0, 336)
    struct.pack_into("<4BH", data, 136, 1, 2, 2, 1, 2)
    struct.pack_into("<4f4fQ", data, 168, 0, 0, 0, 1, 1, 1, 1, 1, 208)
    struct.pack_into("<Q", data, 208, 224)
    struct.pack_into("<B7x3Q", data, 224, 2, 240, 256, 288)
    for i in range(2):
        struct.pack_into("<BB6xIIHHIII", data, 256 + i * 32, 8 + i, 1, 3, 4, i, 0, 3, 4 * i, 3 * i)
    struct.pack_into("<HH", data, 320, 1, 0)
    struct.pack_into("<2Q", data, 336, 352, 360)
    struct.pack_into("<8s8s", data, 352, b"Stone", b"Steel")
    struct.pack_into("<3QIIHH", data, 384, 432, 464, 640, 176, 16, 4, 4)
    for i, (stride, start) in enumerate(((12, 0), (8, 72), (4, 120), (4, 144))):
        struct.pack_into("<HHI", data, 432 + 8 * i, i, stride, start)
    for i in range(2):
        struct.pack_into("<9f", data, 464 + i * 36, 0, 0, i, 1, 0, i, 0, 1, i)
    for i in range(6):
        struct.pack_into("<8b", data, 536 + 8*i, 0, 0, 127, 0, 127, 0, 0, 127 if i < 3 else -128)
        struct.pack_into("<ee", data, 584 + 4*i, i / 4, 1 - i / 4)
        struct.pack_into("<ee", data, 608 + 4*i, -i, i + 0.5)
    struct.pack_into("<8H", data, 640, 0, 1, 2, 0, 0, 2, 1, 0)
    return data


def single_uv_fixture():
    data = mesh_fixture()
    del data[608:640]
    struct.pack_into("<I", data, 8, len(data))
    data[138] = 1
    struct.pack_into("<3QIIHH", data, 384, 432, 464, 608, 144, 16, 3, 3)
    data[456:464] = bytes(8)
    return data


def material_fixture(names=("Stone", "Steel"), path="Paint/Color.tex", maps=None, version=10):
    stride = 32 if version == 13 else 24
    properties = 144 + 2 * stride
    data = bytearray(properties + 48)
    struct.pack_into("<4shhQ", data, 0, b"MDF\0", 1, 2, 0)

    def label(value):
        start = len(data)
        data.extend((value + "\0").encode("utf-16le"))
        return start

    labels = [label(s) for s in names]
    master = label("Library/Surface.mmtr")
    if maps is None:
        maps = [("ColorMap", path)] * 2
    descriptors = [(label(slot), label(tex)) for slot, tex in maps]
    key = label("Tint")
    values = len(data)
    for i, name in enumerate(labels):
        struct.pack_into("<Q6I4Q", data, 16 + 64 * i, name, 0, 16, 1, 1, 0, 0,
                         properties + i * 24, 144 + i * stride, values + i * 16, master)
        slot, tex = descriptors[i]
        struct.pack_into("<QIIQ", data, 144 + i * stride, slot, 0, 0, tex)
        if version == 13:
            struct.pack_into("<QIIIHH", data, properties + i * 24, key, 0, 0, 4, 3, 0)
        else:
            struct.pack_into("<QIIII", data, properties + i * 24, key, 0, 0, 3, 4)
        data.extend(struct.pack("<4f", 0, 0.125, 0.25, i))
    return data


class StaticModelTests(unittest.TestCase):
    def setUp(self):
        work = tempfile.TemporaryDirectory()
        self.addCleanup(work.cleanup)
        self.root = Path(work.name)

    def inspect(self, mesh, mdf, code=0, suffix=".mdf2.10", profile="re2-legacy", extra=(),
                mesh_suffix=".mesh.1808312334"):
        left = self.root / ("sample" + mesh_suffix)
        right = self.root / ("surface" + suffix)
        left.write_bytes(mesh)
        right.write_bytes(mdf)
        run = subprocess.run([cli, "asset", "inspect", left, "--material", right, "--profile", profile, *extra],
                             cwd=self.root, capture_output=True, timeout=30)
        self.assertEqual(run.returncode, code, run.stderr[:300])
        self.assertEqual((left.read_bytes(), right.read_bytes()), (mesh, mdf))
        if code:
            self.assertEqual(run.stdout, b"")
            self.assertTrue(run.stderr)
            return
        self.assertEqual(run.stderr, b"")
        return json.loads(run.stdout)

    def test_single_uv_and_re3_material_bindings(self):
        for re3 in (False, True):
            with self.subTest(re3=re3):
                options = dict(profile="re3-legacy", suffix=".mdf2.13", mesh_suffix=".mesh.1902042334") if re3 else {}
                mdf = material_fixture(version=13 if re3 else 10)
                result = self.inspect(single_uv_fixture(), mdf, extra=("--vertex", "5"), **options)
                self.assertEqual((result["vertices"], result["triangles"], result["uv_sets"]), (6, 2, 1))
                self.assertEqual(result["vertex"]["uv0"], [1.25, -0.25])
                for row in (result["attributes"], result["vertex"]):
                    self.assertNotIn("uv1", row)
                self.assertEqual(result["materials"][0]["properties"]["Tint"], [0.125, 0.25, 1.0])
                self.assertEqual(result["draws"][1]["base_vertex"], 3)
                for offset, value in ((138, 0), (138, 2), (416, 4), (418, 4), (450, 8), (452, 124)):
                    mesh = single_uv_fixture()
                    mesh[offset] = value
                    self.inspect(mesh, mdf, 1, **options)
                if re3:
                    self.assertIn("natives/stm/paint/color.tex.190820018", result["listed"])
                    self.assertIn("natives/stm/library/surface.mmtr.1905100741", result["listed"])
                    self.assertEqual(self.inspect(mesh_fixture(), mdf, **options)["uv_sets"], 2)
                    args = [cli, "asset", "materials", self.root / "surface.mdf2.13", "--profile", "re3-legacy"]
                    rows = json.loads(subprocess.check_output(args))
                    self.assertEqual(rows["materials"][1], result["materials"][0])
                    self.assertEqual(rows["listed"], result["listed"])
                    self.inspect(single_uv_fixture(), mdf, 2, extra=("--x64", str(self.root)), **options)
                    self.inspect(single_uv_fixture(), material_fixture(), 1, **options)
                    for offset, value in ((168, 1), (224, 2), (228, 5), (230, 1)):
                        bad = bytearray(mdf)
                        bad[offset] = value
                        self.inspect(single_uv_fixture(), bad, 1, **options)

    def test_remap_padding_and_dependencies(self):
        result = self.inspect(mesh_fixture(), material_fixture())
        self.assertEqual((result["vertices"], result["triangles"]), (6, 2))
        self.assertEqual((result["minimum"], result["maximum"]), ([0, 0, 0], [1, 1, 1]))
        self.assertEqual([d["first_index"] for d in result["draws"]], [0, 3])
        self.assertEqual([d["base_vertex"] for d in result["draws"]], [0, 3])
        self.assertEqual([d["material_slot"] for d in result["draws"]], [0, 1])
        self.assertEqual([m["mdf_index"] for m in result["materials"]], [1, 0])
        self.assertEqual([m["name"] for m in result["materials"]], ["Steel", "Stone"])
        self.assertEqual(result["materials"][0]["properties"]["Tint"], [0.125, 0.25, 1.0])
        self.assertEqual(result["listed"], {"natives/x64/library/surface.mmtr.1808160001": False,
                                           "natives/x64/paint/color.tex.10": False})
        # A reordered MDF must bind by name, independently of mesh slot and string table order.
        result = self.inspect(mesh_fixture(), material_fixture(("Steel", "Stone")))
        self.assertEqual([m["mdf_index"] for m in result["materials"]], [0, 1])

    def test_bind_textures_in_mesh_order(self):
        x64 = self.root / "x64"
        for folder in (x64 / "Paint", x64 / "streaming/Paint"):
            folder.mkdir(parents=True)
        (x64 / "Paint/Color.tex.10").write_bytes(texture())
        (x64 / "streaming/Paint/Color.tex.10").write_bytes(texture(high=True))
        (x64 / "Paint/Bump.tex.10").write_bytes(texture(fmt=98))
        maps = [("BaseMetalMap", "Paint/Color.tex"), ("NormalRoughnessMap", "Paint/Bump.tex")]
        mdf = material_fixture(maps=maps)
        plain = self.inspect(mesh_fixture(), mdf, extra=("--vertex", "0"))
        result = self.inspect(mesh_fixture(), mdf, extra=("--x64", x64, "--vertex", "0"))
        bump, color = result.pop("decoded_textures")
        self.assertEqual([m.pop("texture_bindings") for m in result["materials"]],
                         [{"NormalRoughnessMap": 0}, {"BaseMetalMap": 1}])
        self.assertEqual(result, plain)
        self.assertEqual((bump["key"], bump["dxgi_format"]), ("natives/x64/paint/bump.tex.10", 98))
        self.assertFalse(bump["paired"])
        self.assertNotIn("streaming_key", bump)
        self.assertEqual(bump["mips"][0]["rgba_sha256"], hashlib.sha256(RED * 6).hexdigest())
        self.assertEqual(color["streaming_key"], "natives/x64/streaming/paint/color.tex.10")
        self.assertTrue(color["srgb"] and color["paired"])
        self.assertEqual(color["mips"][1:], bump["mips"])
        self.assertEqual(color["mips"][0]["rgba_sha256"],
                         hashlib.sha256((RED * 4 + BLUE * 2) * 4).hexdigest())

    def test_two_extra_mips_through_x64_mount(self):
        root = self.root / "x64"
        (root / "streaming/Paint").mkdir(parents=True)
        (root / "Paint").mkdir()
        (root / "Paint/Color.tex.10").write_bytes(texture())
        high = root / "streaming/Paint/Color.tex.10"
        high.write_bytes(prepend_mip(texture(True)))
        mdf = material_fixture(maps=[("BaseMetalMap", "Paint/Color.tex")] * 2)
        result = self.inspect(mesh_fixture(), mdf, extra=("--x64", root))
        color, = result["decoded_textures"]
        self.assertTrue(color["paired"])
        self.assertEqual([m["width"] for m in color["mips"]], [12, 6, 3, 1])
        self.assertEqual(color["mips"][0]["rgba_sha256"], hashlib.sha256(RED * 96).hexdigest())

    def test_static_render(self):
        x64 = self.root / "x64"
        (x64 / "Paint").mkdir(parents=True)
        (x64 / "Paint/Color.tex.10").write_bytes(texture())
        (x64 / "Paint/Bump.tex.10").write_bytes(texture(fmt=98))
        mesh = self.root / "sample.mesh.1808312334"
        mdf = self.root / "sample.mdf2.10"
        mesh.write_bytes(mesh_fixture())
        mdf.write_bytes(material_fixture(maps=[
            ("BaseMetalMap", "Paint/Color.tex"), ("NormalRoughnessMap", "Paint/Bump.tex")]))
        out = self.root / "preview.png"
        args = [cli, "asset", "render", mesh, "--material", mdf, "--profile", "re2-legacy",
                "--x64", x64, "--output", out]
        report = json.loads(subprocess.check_output(args, timeout=30))
        self.assertEqual((report["vertices"], report["triangles"], report["textures"]), (6, 2, 2))
        self.assertTrue(all(report["samples_by_material"]))
        self.assertEqual(sum(report["samples_by_material"]), report["visible_samples"])
        png = out.read_bytes()
        self.assertEqual(png[:8], b"\x89PNG\r\n\x1a\n")
        pos, chunks = 8, {}
        while pos < len(png):
            length, tag = struct.unpack_from(">I4s", png, pos)
            end = pos + 8 + length
            self.assertEqual(struct.unpack_from(">I", png, end)[0], zlib.crc32(png[pos+4:end]))
            chunks[tag] = png[pos+8:end]
            pos = end + 4
        self.assertEqual(list(chunks), [b"IHDR", b"sRGB", b"IDAT", b"IEND"])
        self.assertEqual(struct.unpack(">IIBBBBB", chunks[b"IHDR"]), (960, 720, 8, 2, 0, 0, 0))
        pixels = zlib.decompress(chunks[b"IDAT"])
        stride = 960 * 3 + 1
        self.assertEqual(len(pixels), 720 * stride)
        self.assertEqual(pixels[::stride], bytes(720))
        # The red triangle must be visible against the neutral background.
        self.assertTrue(any(pixels[i] > pixels[i+1] + 30 for y in range(720)
                            for i in range(y*stride+1, (y+1)*stride, 3)))
        self.assertNotEqual(subprocess.run(args, capture_output=True, timeout=30).returncode, 0)
        self.assertEqual(out.read_bytes(), png)

    def test_color_and_mask_bindings(self):
        x64 = self.root / "x64"
        x64.mkdir()
        (x64 / "color.tex.10").write_bytes(texture(fmt=72))
        args = ("--x64", x64)
        maps = [("BaseMetalMap", "Color.tex"), ("Rec_Rain_WetMask", "mask.tex")]
        mdf = material_fixture(maps=maps)
        self.assertEqual(len(self.inspect(mesh_fixture(), mdf, extra=args)["decoded_textures"]), 1)
        (x64 / "mask.tex.10").write_bytes(texture(fmt=80))
        result = self.inspect(mesh_fixture(), mdf, extra=args)
        self.assertEqual([x["dxgi_format"] for x in result["decoded_textures"]], [80, 72])
        (x64 / "color.tex.10").write_bytes(texture(fmt=80))
        self.inspect(mesh_fixture(), mdf, 1, extra=args)

    def test_shared_texture_and_slot_color_space(self):
        x64 = self.root / "x64"
        x64.mkdir()
        (x64 / "color.tex.10").write_bytes(texture())
        args = ("--vertex", "1", "--x64", x64)
        maps = [("BaseMetalMap", "Color.tex"), ("BaseMetalMap", "color.tex")]
        result = self.inspect(mesh_fixture(), material_fixture(maps=maps), extra=args)
        self.assertEqual(len(result["decoded_textures"]), 1)
        self.assertEqual([m["texture_bindings"] for m in result["materials"]], [{"BaseMetalMap": 0}] * 2)
        maps[0] = ("NormalRoughnessMap", "color.tex")
        self.inspect(mesh_fixture(), material_fixture(maps=maps), 1, extra=args)

    def test_materials_without_geometry(self):
        x64 = self.root / "x64"
        x64.mkdir()
        (x64 / "color.tex.10").write_bytes(texture())
        path = self.root / "surface.mdf2.10"
        args = [cli, "asset", "materials", path, "--profile", "re2-legacy"]
        maps = [("BaseMetalMap", "Color.tex"), ("Rec_RTT", "Target.rtex")]
        path.write_bytes(material_fixture(maps=maps))
        plain = json.loads(subprocess.check_output(args))
        self.assertNotIn("decoded_textures", plain)
        self.assertNotIn("draws", plain)
        self.assertEqual([m["name"] for m in plain["materials"]], ["Stone", "Steel"])
        self.assertEqual(plain["materials"][1]["textures"]["Rec_RTT"], "natives/x64/target.rtex.4")
        bound = json.loads(subprocess.check_output([*args, "--x64", x64]))
        self.assertEqual([m["texture_bindings"] for m in bound["materials"]], [{"BaseMetalMap": 0}, {}])
        self.assertEqual(len(bound["decoded_textures"]), 1)
        for bad in (material_fixture(("Stone", "Stone")), material_fixture(path="../Target.rtex"),
                    material_fixture(path="Target.rtex.4"), material_fixture()[:32]):
            path.write_bytes(bad)
            run = subprocess.run(args, capture_output=True)
            self.assertEqual((run.returncode, run.stdout), (1, b""))

    def test_textureless_material_shares_next_cursor(self):
        data = material_fixture()
        struct.pack_into("<I", data, 36, 0)
        # Move the remaining descriptor into the first position and point both
        # rows at it. The original property and string offsets stay valid.
        data[144:168] = data[168:192]
        for offset in (56, 120):
            struct.pack_into("<Q", data, offset, 144)
        result = self.inspect(mesh_fixture(), data)
        self.assertEqual(result["materials"][1]["textures"], {})
        self.assertEqual(result["materials"][0]["textures"]["ColorMap"], "natives/x64/paint/color.tex.10")

    def test_texture_binding_errors(self):
        x64 = self.root / "x64"
        (x64 / "streaming").mkdir(parents=True)
        mesh = mesh_fixture()
        mdf = material_fixture(maps=[("BaseMetalMap", "color.tex"), ("Other", "unused.tex")])
        args = ("--x64", x64)
        self.inspect(mesh, mdf, 1, extra=args)
        base = x64 / "color.tex.10"
        base.write_bytes(texture(fmt=98))
        self.inspect(mesh, mdf, 1, extra=args)
        base.write_bytes(texture())
        self.assertEqual(self.inspect(mesh, mdf, extra=args)["materials"][0]["texture_bindings"], {})
        high = x64 / "streaming/color.tex.10"
        for bad in (b"", texture(high=True)[:-1], texture(high=True, fmt=98)):
            high.write_bytes(bad)
            self.inspect(mesh, mdf, 1, extra=args)
        for bad in (args + args, ("--x64",), ("--x64", ""), ("--vertex", "0", "--vertex", "0")):
            self.inspect(mesh, mdf, 2, extra=bad)

    def test_vertex_planes_across_draws(self):
        mesh, mdf = mesh_fixture(), material_fixture()
        report = self.inspect(mesh, mdf)
        self.assertNotIn("vertex", report)
        self.assertEqual(report["attributes"], {
            "count": 6, "direction_encoding": "snorm8",
            "handedness": {"positive": 3, "negative": 3, "zero": 0},
            "uv0": {"minimum": [0, -0.25], "maximum": [1.25, 1]},
            "uv1": {"minimum": [-5, 0.5], "maximum": [0, 5.5]},
        })
        for i in range(6):
            row = self.inspect(mesh, mdf, extra=("--vertex", str(i)))["vertex"]
            self.assertEqual(row["index"], i)
            self.assertEqual(row["position"][2], i // 3)
            self.assertEqual(row["normal"], [0, 0, 1])
            self.assertEqual(row["tangent"], [1, 0, 0])
            self.assertEqual(row["handedness"], 1 if i < 3 else -1)
            self.assertEqual(row["uv0"], [i / 4, 1 - i / 4])
            self.assertEqual(row["uv1"], [-i, i + 0.5])

    def test_signed_lanes_and_half_boundaries(self):
        mesh = mesh_fixture()
        lanes = (-128, -127, 127, -3, 64, -1, 0, 0)
        struct.pack_into("<8b", mesh, 536, *lanes)
        struct.pack_into("<4H", mesh, 584, 0x8000, 1, 0x03ff, 0x0400)
        struct.pack_into("<2H", mesh, 608, 0xfbff, 0x7bff)
        report = self.inspect(mesh, material_fixture(), extra=("--vertex", "0"))
        row = report["vertex"]
        self.assertEqual(row["packed_normal"], list(lanes[:4]))
        self.assertEqual(row["packed_tangent"], list(lanes[4:]))
        self.assertEqual(row["normal"], [-1, -1, 1])
        for value, expected in zip(row["tangent"], [64/127, -1/127, 0]):
            self.assertAlmostEqual(value, expected)
        self.assertEqual(row["handedness"], 0)
        self.assertEqual(report["attributes"]["handedness"]["zero"], 1)
        self.assertEqual(row["uv0"], [0, 2**-24])
        self.assertEqual(math.copysign(1, row["uv0"][0]), -1)
        self.assertEqual(row["uv1"], [-65504, 65504])
        row = self.inspect(mesh, material_fixture(), extra=("--vertex", "1"))["vertex"]
        self.assertEqual(row["uv0"], [1023 * 2**-24, 2**-14])

    def test_reject_invalid_attributes(self):
        for offset, bits in ((584, 0x7c00), (606, 0xfc00), (608, 0x7e00), (630, 0x7c01)):
            mesh = mesh_fixture()
            struct.pack_into("<H", mesh, offset, bits)
            self.inspect(mesh, material_fixture(), 1, extra=("--vertex", "2"))
        for offset in (442, 450, 458, 460):
            mesh = mesh_fixture()
            struct.pack_into("<H", mesh, offset, 7)
            self.inspect(mesh, material_fixture(), 1)
        self.inspect(mesh_fixture(), material_fixture(), 1, extra=("--vertex", "6"))
        for args in (("--vertex",), ("--vertex", "-1"), ("--vertex", "0z"),
                     ("--vertex", "9" * 24), ("--unknown", "0")):
            self.inspect(mesh_fixture(), material_fixture(), 2, extra=args)

    def test_reject_incompatible_inputs(self):
        mesh = mesh_fixture()
        self.inspect(mesh, material_fixture(), 1, ".mdf2.13")
        self.inspect(mesh, material_fixture(), 1, profile="re3-legacy")
        for names in (("Steel", "Steel"), ("Steel", "Wrong"), ("steel", "Stone")):
            self.inspect(mesh, material_fixture(names), 1)
        for path in ("../escape.tex", "natives/stm/file.tex", "x.tex.10", "x.mmtr"):
            self.inspect(mesh, material_fixture(path=path), 1)

    def test_reject_invalid_geometry(self):
        for offset, fmt, value in ((4, "I", 0), (48, "Q", 256), (136, "B", 2), (142, "B", 1),
                                   (200, "Q", 2**64 - 1), (240, "Q", 0), (264, "I", 2**32 - 1),
                                   (268, "I", 3), (272, "H", 2), (276, "I", 2), (280, "I", 1),
                                   (316, "I", 2), (320, "H", 0), (322, "H", 8), (336, "Q", 385),
                                   (384, "Q", 2**64 - 1), (400, "Q", 520), (408, "I", 130),
                                   (412, "I", 15), (432, "H", 1), (434, "H", 0), (444, "I", 0),
                                   (464, "f", float("nan")), (468, "f", 2), (640, "H", 3),
                                   (646, "H", 1), (650, "H", 6)):
            with self.subTest(offset=offset):
                data = mesh_fixture()
                struct.pack_into("<" + fmt, data, offset, value)
                self.inspect(data, material_fixture(), 1)
        for end in (7, 136, 432, 639, 655):
            data = mesh_fixture()[:end]
            if end >= 12:
                struct.pack_into("<I", data, 8, end)
            self.inspect(data, material_fixture(), 1)

    def test_reject_invalid_materials(self):
        for offset, fmt, value in ((4, "H", 2), (6, "H", 1), (16, "Q", 0), (28, "I", 15),
                                   (32, "I", 0xffffffff), (36, "I", 0), (48, "Q", 144),
                                   (56, "Q", 0), (64, "Q", 2**64 - 1), (72, "Q", 0),
                                   (160, "Q", 241), (208, "I", 5), (212, "I", 8), (-4, "f", float("inf"))):
            with self.subTest(offset=offset):
                data = material_fixture()
                struct.pack_into("<" + fmt, data, offset, value)
                self.inspect(mesh_fixture(), data, 1)
        for end in (15, 143, 240, -1):
            self.inspect(mesh_fixture(), material_fixture()[:end], 1)


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--cli", type=Path, required=True)
    cli = parser.parse_args().cli.resolve()
    unittest.main(argv=[__file__], verbosity=2)
