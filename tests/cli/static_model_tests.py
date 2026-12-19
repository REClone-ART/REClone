"""Generate two independent legacy asset tables. No game files needed."""

import argparse
import json
import math
from pathlib import Path
import struct
import subprocess
import tempfile
import unittest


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


def material_fixture(names=("Stone", "Steel"), path="Paint/Color.tex"):
    data = bytearray(240)
    struct.pack_into("<4shhQ", data, 0, b"MDF\0", 1, 2, 0)

    def label(value):
        start = len(data)
        data.extend((value + "\0").encode("utf-16le"))
        return start

    labels = [label(s) for s in names]
    master = label("Library/Surface.mmtr")
    slot, tex, key = label("ColorMap"), label(path), label("Tint")
    values = len(data)
    for i, name in enumerate(labels):
        struct.pack_into("<Q6I4Q", data, 16 + 64 * i, name, 0, 16, 1, 1, 0, 0,
                         192 + i * 24, 144 + i * 24, values + i * 16, master)
        struct.pack_into("<QIIQ", data, 144 + i * 24, slot, 0, 0, tex)
        struct.pack_into("<QIIII", data, 192 + i * 24, key, 0, 0, 3, 4)
        data.extend(struct.pack("<4f", 0, 0.125, 0.25, i))
    return data


class StaticModelTests(unittest.TestCase):
    def setUp(self):
        work = tempfile.TemporaryDirectory()
        self.addCleanup(work.cleanup)
        self.root = Path(work.name)

    def inspect(self, mesh, mdf, code=0, suffix=".mdf2.10", profile="re2-legacy", extra=()):
        left = self.root / "sample.mesh.1808312334"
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
        self.inspect(mesh, material_fixture(), 2, profile="re3-legacy")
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
