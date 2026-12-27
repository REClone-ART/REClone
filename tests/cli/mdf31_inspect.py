"""Generated SF6 Viewer MDF2.31 layout. No original files are needed."""
from pathlib import Path
import shutil
import struct
import sys
import tempfile
import unittest

from mdf21_read import Mdf21Case, fixture as fixture21, longest_path


PROFILE = "sf6-viewer"


def fixture(counts=(0, 2), *, align_rows=True, align_properties=True,
            master=r"Library\Base.mmtr", texture=r"Paint\Coat.tex"):
    # Two packed 100-byte rows, three textures and three properties.
    # The complete material and property tables each need eight pad bytes.
    tex = 224 if align_rows else 216
    fields = tex + 96
    gpbf = fields + 72
    if align_properties:
        gpbf += -gpbf % 16
    data = bytearray(gpbf + 32 * sum(counts))
    struct.pack_into("<4sHHQ", data, 0, b"MDF\0", 1, 2, 0)
    offsets = {}

    def label(s):
        if s not in offsets:
            offsets[s] = len(data)
            data.extend((s + "\0").encode("utf-16le"))
        return offsets[s]

    # A name only the GPBF table uses can precede every other label.
    for i in range(sum(counts)):
        struct.pack_into("<QIIQII", data, gpbf + 32 * i, label(f"V{2*i}"), 0xabcdef01,
                         i, label(f"V{2*i+1}"), 0xffffffff - i, 0x80000000 + i)
    a, b, mmtr = label("First"), label("Second"), label(master)
    for i, (name, path) in enumerate((("Tint", texture), ("Mask", "Paint/M.rtex"), ("Tint", texture))):
        struct.pack_into("<QIIQQ", data, tex + 32 * i, label(name), 11 + i, 12, label(path), 0)
    for i, (name, offset, n) in enumerate((("Gain", 8, 1), ("Mix", 0, 2), ("Mix", 4, 4))):
        struct.pack_into("<QIIIHH", data, fields + 24 * i, label(name), 21, 22 + i, offset, n, 0)
    data.extend(bytes(-len(data) % 16))
    base = len(data)
    struct.pack_into("<Q11I6Q", data, 16, a, 17, 12, 2, 2, counts[0], counts[0],
                     0, 5, 0x80000001, 0x12345678, 0, fields, tex, gpbf, base, mmtr, 0)
    struct.pack_into("<Q11I6Q", data, 116, b, 18, 20, 1, 1, counts[1], counts[1],
                     0, 0x8000001e, 3, 0xfedcba98, 0, fields + 48, tex + 64,
                     gpbf + 32 * counts[0], base + 16, mmtr, 0)
    data.extend(struct.pack("<3f4xI4f12x", -0.0, 0.125, -2, 0xffffffff, 1, 2, 3, 4))
    return data


class Sf6Layout(Mdf21Case):
    def setUp(self):
        super().setUp()
        self.path = self.src.with_suffix(".31")

    def inspect(self, data, status=0):
        self.path.write_bytes(data)
        return self.invoke("materials", self.path, "--profile", PROFILE, "--layout", status=status)

    def test_shader_order_layout_and_candidate_keys(self):
        data = fixture()
        report = self.inspect(data)
        self.assertEqual(report["profile"], PROFILE)
        master = "natives/stm/library/base.mmtr"
        color = "natives/stm/paint/coat.tex"
        mask = "natives/stm/paint/m.rtex"
        candidates = {master: [master + ".221102761", master + ".250109895"],
                      color: [color + ".143230113", color + ".241101895"], mask: [mask + ".5"]}
        self.assertEqual(report["key_candidates"], candidates)
        if report["listed"] is not None:
            self.assertEqual(set(report["listed"]), {key for keys in candidates.values() for key in keys})
        self.assertEqual(report["materials"], [
            {"mdf_index": 0, "name": "First", "name_hash": 17, "shader_type": 5, "flags": 0x80000001,
             "master": master, "textures": {"Tint": color, "Mask": mask},
             "properties": {"Gain": [-2], "Mix": [-0.0, 0.125]}},
            {"mdf_index": 1, "name": "Second", "name_hash": 18, "shader_type": 0x8000001e, "flags": 3,
             "master": master, "textures": {"Tint": color}, "properties": {"Mix": [1, 2, 3, 4]}}])
        layout = report["layout"]
        rows = layout.pop("rows")
        self.assertEqual(layout, {"suffix": 31, "revision": 1, "size": len(data)})
        self.assertEqual([r["flags_b"] for r in rows], [0x12345678, 0xfedcba98])
        for i, row in enumerate(rows):
            self.assertEqual((row["bake_count"], row["shader_lods"], row["lod_redirect"]), (0, 0, 0))
            self.assertEqual((row["offset"], row["texture_table"], row["property_table"]),
                             (16 + 100*i, 224 + 64*i, 320 + 48*i))
            self.assertEqual(row["master_path"], r"Library\Base.mmtr")
            self.assertEqual(row["value_offset"], len(data) - 48 + 16*i)
            self.assertEqual(row["textures"][0]["path"], r"Paint\Coat.tex")
            self.assertEqual(row["textures"][0]["key"], color)
        self.assertEqual([p["name"] for p in rows[0]["properties"]], ["Gain", "Mix"])
        self.assertEqual(rows[0]["properties"][1]["component_bits"], [0x80000000, 0x3e000000])
        self.assertEqual(rows[1]["properties"][0]["value_offset"], len(data) - 28)

    def test_alternating_pairs_and_empty_rows(self):
        for counts in ((0, 0), (0, 2), (3, 0), (2, 3)):
            with self.subTest(counts=counts):
                rows = self.inspect(fixture(counts))["layout"]["rows"]
                index = 0
                self.assertEqual(len(rows), len(counts))
                for row, count in zip(rows, counts):
                    self.assertEqual(row["gpbf_counts"], [count, count])
                    self.assertEqual(row["gpbf_offset"], 400 + 32 * index)
                    self.assertEqual(len(row["gpbf"]), count)
                    for pair in row["gpbf"]:
                        self.assertEqual(pair, {"offset": 400 + 32 * index, "name": f"V{2*index}",
                            "path": f"V{2*index+1}", "hashes": [0xabcdef01, index],
                            "words": [0xffffffff - index, 0x80000000 + index],
                            "name_offset": 400 + 32 * sum(counts) + 12 * index,
                            "path_offset": 406 + 32 * sum(counts) + 12 * index})
                        index += 1

    def test_reject_other_conventions_and_malformed_data(self):
        self.inspect(fixture(align_rows=False), status=1)
        self.inspect(fixture(align_properties=False), status=1)
        self.inspect(fixture21(), status=1)
        data = fixture()
        for offset in (216, 223, 392, 399, len(data) - 36, len(data) - 1):
            bad = data.copy()
            bad[offset] = 1
            self.inspect(bad, status=1)
        swapped = data.copy()
        struct.pack_into("<II", swapped, 48, 5, 0)
        self.inspect(swapped, status=1)
        for offset, fmt, value in ((4, "H", 31), (8, "Q", 1), (116 + 28, "I", 1),
                (116 + 32, "I", 1), (116 + 48, "I", 1), (116 + 92, "Q", 1 << 40),
                (116 + 68, "Q", 432), (116 + 76, "Q", len(data) - 48),
                (224 + 24, "Q", 1), (320 + 16, "I", 4), (344 + 22, "H", 1),
                (400, "Q", 466), (448, "Q", len(data) - 48), (len(data) - 28, "I", 0x7f800000)):
            with self.subTest(offset=offset):
                bad = data.copy()
                struct.pack_into("<" + fmt, bad, offset, value)
                self.inspect(bad, status=1)
        self.inspect(data + bytes(16), status=1)
        self.inspect(data[:-1], status=1)

    def test_profile_is_inspection_only(self):
        self.path.write_bytes(fixture())
        args = ("materials", self.path, "--profile", PROFILE)
        self.invoke(*args, status=2)
        self.invoke(*args, "--stm", self.root, status=2)
        self.invoke("materials", self.path, "--profile", "sf6", "--layout", status=2)
        self.invoke("materials", self.path, "--profile", "re8", "--layout", status=1)
        self.invoke("materials", self.src, "--profile", PROFILE, "--layout", status=1)
        self.invoke("set-parameter", self.path, "--profile", PROFILE, "--material", "First",
                    "--property", "Gain", "--component", 0, "--value", "2",
                    "--output", self.root / "new.mdf2.31", status=2)

    def test_keys_and_optional_dictionary(self):
        for key in ("../a.tex", "natives/ps4/a.tex", "a.tex.241101895", "a.mesh"):
            self.inspect(fixture(texture=key), status=1)
        for field, suffix, version in (("master", ".mmtr", 221102761), ("texture", ".tex", 241101895)):
            key = longest_path(suffix, version)
            self.inspect(fixture(**{field: key}))
            self.inspect(fixture(**{field: "a" + key}), status=1)
        with tempfile.TemporaryDirectory() as folder:
            self.cli = Path(shutil.copy2(self.cli, folder))
            lists = Path(folder) / "resources/metadata/path_lists"
            lists.mkdir(parents=True)
            self.assertIsNone(self.inspect(fixture())["listed"])
            (lists / "SF6_STM_Release.list").write_bytes(b"invalid")
            self.inspect(fixture(), status=1)


if __name__ == "__main__":
    Sf6Layout.cli = Path(sys.argv.pop(1)).resolve()
    unittest.main()
