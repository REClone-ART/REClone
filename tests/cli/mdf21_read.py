"""Compare RE2, RE3 and RE7 RT MDF2.21 reports with generated little-endian records."""
import json
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import unittest

from skeleton_tests import rt_mesh


# TEX and MMTR suffixes. All three profiles resolve RTEX.5.
PROFILES = {"re2-rt": (34, 2109101635), "re3-rt": (34, 2109101635), "re7-rt": (35, 220128762)}


def fixture(key="Mix", color_path="Paint/Detail.tex", target_path="Paint/Mask.rtex",
            master_path="Library/Layer.mmtr"):
    # Header + two 80-byte rows + three 32-byte textures + four 24-byte
    # properties. Both empty GPBF directories point at the first string.
    data = bytearray(368)
    struct.pack_into("<4sHHQ", data, 0, b"MDF\0", 1, 2, 0)

    def label(text):
        offset = len(data)
        data.extend((text + "\0").encode("utf-16le"))
        return offset

    master = label(master_path)
    glaze, clay = label("Glaze"), label("Clay")
    detail, mask = label("Detail"), label("Mask")
    color, target = label(color_path), label(target_path)
    tint, mix = label("Tint"), label(key)
    base = len(data)
    struct.pack_into("<Q8I5Q", data, 16, glaze, 0x81234567, 32, 2, 2, 0, 0, 7, 0x80000001,
                     272, 176, 368, base, master)
    struct.pack_into("<Q8I5Q", data, 96, clay, 0x89abcdef, 32, 2, 1, 0, 0, 0x80000005, 0x1234,
                     320, 240, 368, base + 32, master)
    struct.pack_into("<QIIQQ", data, 176, detail, 11, 12, color, 0)
    struct.pack_into("<QIIQQ", data, 208, mask, 13, 14, target, 0)
    struct.pack_into("<QIIQQ", data, 240, detail, 11, 12, color, 0)
    # The descriptor order changes between rows. The offsets are relative
    # to each row's own value block, and padding is deliberately nonfinite.
    struct.pack_into("<QIIIHH", data, 272, tint, 21, 22, 16, 4, 0)
    struct.pack_into("<QIIIHH", data, 296, mix, 23, 24, 8, 2, 0)
    struct.pack_into("<QIIIHH", data, 320, mix, 23, 24, 4, 1, 0)
    struct.pack_into("<QIIIHH", data, 344, tint, 21, 22, 20, 3, 0)
    data.extend(b"\xff" * 64)
    struct.pack_into("<6f", data, base + 8, 2, 3, -0.0, 0.125, -0.5, 1)
    struct.pack_into("<f", data, base + 36, 7)
    struct.pack_into("<3f", data, base + 52, 4, 5, 6)
    return data


def empty_fixture():
    # A single propertyless row has two adjacent strings after byte 96.
    name = "Vacant\0".encode("utf-16le")
    master = "Library/Layer.mmtr\0".encode("utf-16le")
    data = bytearray(96) + name + master
    struct.pack_into("<4sHHQ", data, 0, b"MDF\0", 1, 1, 0)
    struct.pack_into("<Q8I5Q", data, 16, 96, 7, 0, 0, 0, 0, 0, 2, 3,
                     96, 96, 96, len(data), 96 + len(name))
    return data


def longest_path(suffix, version):
    length = 1024 - len(f"natives/stm/{suffix}.{version}")
    return ("folder/" * 140).ljust(length, "a") + suffix


class Mdf21Case(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name)
        self.src = self.root / "source material.mdf2.21"
        self.src.write_bytes(fixture())

    def invoke(self, *args, status=0):
        def contents():
            return {p.name: p.read_bytes() for p in self.root.iterdir()}

        before = contents()
        proc = subprocess.run([self.cli, "asset", *map(str, args)], cwd=self.root, timeout=15,
                              capture_output=True)
        self.assertEqual(proc.returncode, status, (args, proc.stderr[:400]))
        self.assertEqual(contents(), before)
        if status:
            self.assertTrue(proc.stderr)
            self.assertFalse(proc.stdout)
            return
        self.assertFalse(proc.stderr)
        return json.loads(proc.stdout)


class Mdf21Read(Mdf21Case):
    def reject(self, data):
        self.src.write_bytes(data)
        for profile in PROFILES:
            with self.subTest(profile=profile):
                self.invoke("materials", self.src, "--profile", profile, status=1)

    def test_components_and_references(self):
        mask = "natives/stm/paint/mask.rtex.5"
        # A one-code-unit change moves both blocks off a four-byte boundary.
        for key, base in (("Mix", 536), ("Gain", 538)):
            data = fixture(key)
            self.assertEqual(len(data), base + 64)
            self.src.write_bytes(data)
            for profile, (tex, mmtr) in PROFILES.items():
                with self.subTest(base=base, profile=profile):
                    master = f"natives/stm/library/layer.mmtr.{mmtr}"
                    detail = f"natives/stm/paint/detail.tex.{tex}"
                    report = self.invoke("materials", self.src, "--profile", profile)
                    self.assertEqual(report["profile"], profile)
                    self.assertEqual(set(report["listed"]), {master, detail, mask})
                    self.assertEqual(report["materials"], [
                        {"mdf_index": 0, "name": "Glaze", "name_hash": 0x81234567,
                         "shader_type": 7, "flags": 0x80000001, "master": master,
                         "textures": {"Detail": detail, "Mask": mask},
                         "properties": {"Tint": [-0.0, 0.125, -0.5, 1], key: [2, 3]}},
                        {"mdf_index": 1, "name": "Clay", "name_hash": 0x89abcdef,
                         "shader_type": 0x80000005, "flags": 0x1234, "master": master,
                         "textures": {"Detail": detail}, "properties": {key: [7], "Tint": [4, 5, 6]}}
                    ])
                    negative_zero = report["materials"][0]["properties"]["Tint"][0]
                    self.assertEqual(struct.pack("<f", negative_zero), struct.pack("<I", 0x80000000))

    def test_profile_specific_dictionary(self):
        # Each synthetic reference is present in just one bundled list.
        color = "sectionroot/ui/bg/tonemap01.tex"
        target = "escape/ui/ui3400/tex/game_render_tex.rtex"
        master = "ui/ui_shader/ui_blur.mmtr"
        self.src.write_bytes(fixture(color_path=color, target_path=target, master_path=master))
        for profile, (tex, mmtr) in PROFILES.items():
            with self.subTest(profile=profile):
                report = self.invoke("materials", self.src, "--profile", profile)
                self.assertEqual(report["listed"], {
                    f"natives/stm/{master}.{mmtr}": profile == "re7-rt",
                    f"natives/stm/{color}.{tex}": profile == "re2-rt",
                    f"natives/stm/{target}.5": profile == "re3-rt"
                })

    def test_versioned_resource_key_limit(self):
        # A valid label can still exceed the key budget once the root and version are added.
        for profile, (tex, mmtr) in PROFILES.items():
            for field, suffix, version in (("color_path", ".tex", tex), ("target_path", ".rtex", 5),
                                           ("master_path", ".mmtr", mmtr)):
                with self.subTest(profile=profile, field=field):
                    path = longest_path(suffix, version)
                    self.src.write_bytes(fixture(**{field: path}))
                    report = self.invoke("materials", self.src, "--profile", profile)
                    expected = f"natives/stm/{path}.{version}"
                    self.assertEqual(len(expected), 1024)
                    self.assertIn(expected, report["listed"])
                    if field == "master_path":
                        self.assertEqual(report["materials"][0]["master"], expected)
                    self.src.write_bytes(fixture(**{field: "a" + path}))
                    self.invoke("materials", self.src, "--profile", profile, status=1)

    def test_long_resident_key_with_empty_mount(self):
        # A streaming companion would exceed the key budget. The resident key still fits.
        path = longest_path(".tex", 34)
        self.src.write_bytes(fixture(color_path=path))
        with tempfile.TemporaryDirectory() as stm:
            report = self.invoke("materials", self.src, "--profile", "re3-rt", "--stm", stm)
            self.assertEqual(list(Path(stm).iterdir()), [])
        self.assertEqual(report["missing_textures"], [f"natives/stm/{path}.34", "natives/stm/paint/mask.rtex.5"])

    def test_empty_material(self):
        data = empty_fixture()
        self.src.write_bytes(data)
        for profile, (_, mmtr) in PROFILES.items():
            report = self.invoke("materials", self.src, "--profile", profile)
            self.assertEqual(report["materials"], [
                {"mdf_index": 0, "name": "Vacant", "name_hash": 7, "shader_type": 2, "flags": 3,
                 "master": f"natives/stm/library/layer.mmtr.{mmtr}", "properties": {}, "textures": {}}])
        self.invoke("set-parameter", self.src, "--profile", "re3-rt", "--material", "Vacant",
                    "--property", "Tint", "--component", 0, "--value", "1",
                    "--output", self.root / "vacant.mdf2.21", status=1)
        for at, val in ((16, 98), (56, 98), (64, 98), (72, 98), (80, len(data)-2), (88, 112)):
            with self.subTest(at=at):
                bad = data.copy()
                struct.pack_into("<Q", bad, at, val)
                self.reject(bad)
        bad = data + bytes(2)
        struct.pack_into("<Q", bad, 80, len(bad))
        self.reject(bad)

    def test_empty_gpbf_boundary(self):
        for row in (16, 96):
            for counts in ((1, 0), (0, 1), (1, 1)):
                with self.subTest(row=row, counts=counts):
                    data = fixture()
                    struct.pack_into("<II", data, row + 24, *counts)
                    self.reject(data)
            data = fixture()
            struct.pack_into("<Q", data, row + 56, 370)
            self.reject(data)
        # Matching cursors must still equal the end of properties and the
        # minimum string offset. Moving both master paths keeps valid strings.
        for field, offset in ((56, 366), (56, 370), (56, 2**64 - 1), (72, 370)):
            with self.subTest(field=field, offset=offset):
                data = fixture()
                for row in (16, 96):
                    struct.pack_into("<Q", data, row + field, offset)
                self.reject(data)

    def test_reject_aliased_values_and_odd_base(self):
        # Shared name pointers are valid. Exact and partial value aliases
        # have finite components and otherwise satisfy the block bounds.
        for relative, count in ((16, 4), (12, 2)):
            with self.subTest(relative=relative):
                data = fixture()
                struct.pack_into("<II", data, 312, relative, count)
                self.reject(data)
        data = fixture()
        data[536:536] = b"x"
        struct.pack_into("<Q", data, 80, 537)
        struct.pack_into("<Q", data, 160, 569)
        self.reject(data)

    def test_reject_bad_tables_and_values(self):
        for at, fmt, value in (
                (4, "H", 2), (8, "Q", 1), (16, "Q", 369), (64, "Q", 175),
                (136, "Q", 296), (144, "Q", 208), (160, "Q", 564),  # overlap between rows
                (200, "Q", 1 << 32), (224, "Q", 2**64 - 1), (240, "Q", 536),
                (288, "I", 2), (288, "I", 20), (288, "I", 0xfffffffc),
                (292, "H", 0), (292, "H", 5), (294, "H", 1), (596, "I", 0x7fc00000)):
            with self.subTest(at=at, value=value):
                data = fixture()
                struct.pack_into("<" + fmt, data, at, value)
                self.reject(data)
        for dest, source in ((96, 16), (208, 176), (344, 320)):  # duplicate names
            with self.subTest(dest=dest):
                data = fixture()
                data[dest:dest + 8] = data[source:source + 8]
                self.reject(data)
        data = fixture()
        for length in (175, 271, 367, 535, 599):
            self.reject(data[:length])
        self.reject(data + b"\0")
        gap = data[:568] + b"gap!" + data[568:]
        struct.pack_into("<Q", gap, 160, 572)
        self.reject(gap)

    def test_profile_suffix_and_write_rejection(self):
        self.invoke("materials", self.src, status=2)
        self.invoke("materials", self.src, "--profile", "unknown-rt", status=2)
        mesh = self.root / "sample.mesh.2109108288"
        mesh.write_bytes(rt_mesh())
        for profile in ("re2-rt", "re7-rt"):
            self.invoke("materials", self.src, "--profile", profile, "--stm", self.root, status=2)
            self.invoke("skeleton", mesh, "--profile", profile, status=1)
            self.invoke("skeleton", mesh, "--profile", profile, "--material", self.src, status=2)
        for profile in ("re3-legacy", "re2-legacy", "dmc5"):
            self.invoke("materials", self.src, "--profile", profile, status=1)
        for suffix in ("10", "13", "021", "21.bak"):
            wrong = self.root / ("wrong.mdf2." + suffix)
            wrong.write_bytes(fixture())
            for profile in PROFILES:
                self.invoke("materials", wrong, "--profile", profile, status=1)
        for profile, suffix, status in (("re2-rt", 21, 2), ("re7-rt", 21, 2), ("re3-rt", 13, 1),
                                        ("re3-legacy", 13, 1), ("re2-legacy", 10, 1), ("dmc5", 10, 1)):
            self.invoke("set-parameter", self.src, "--profile", profile, "--material", "Glaze",
                        "--property", "Tint", "--component", 1, "--value", "1",
                        "--output", self.root / f"changed.mdf2.{suffix}", status=status)


if __name__ == "__main__":
    Mdf21Read.cli = Path(sys.argv.pop(1)).resolve()
    unittest.main()
