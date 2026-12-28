"""Generated, packed MDF2.31 documents in the explicit REasy convention."""
from pathlib import Path
import struct
import sys
import unittest

from mdf21_read import Mdf21Case
from mdf31_inspect import fixture as viewer_fixture


PROFILE = "sf6-reasy"


def fixture(master=r"Library\Main.mmtrs", levels=(((1, 0), (0, 1)), ((), (1,)), ((0,), ())),
            *, last_levels=(((0,), (0,)),), last_buffer="V"):
    # Three rows end at 316. Follow with three textures, five properties,
    # three GPBF pairs and the pool, without aligning any table.
    data = bytearray(628)
    struct.pack_into("<4sHHQ", data, 0, b"MDF\0", 1, 3, 0)
    first = {}

    def label(text):
        # The writer emits a copy per site but points at the first one.
        pointer = first.setdefault(text, len(data))
        data.extend((text + "\0").encode("utf-16le"))
        return pointer

    names = [(label(n), label(m)) for n, m in
             (("A", master), ("B", "B.mmtr"), ("C", master))]
    for i, (name, path) in enumerate((("Albedo", "Map.tex"), ("Mask", "M.rtex"), ("Mask", "M.rtex"))):
        struct.pack_into("<QIIQiI", data, 316 + 32*i, label(name), i, 77, label(path), -1, 0)
    for i, (name, offset, n) in enumerate((("X", 0, 1), ("Y", 8, 1), ("X", 0, 1),
                                            ("X", 0, 1), ("Y", 4, 4))):
        struct.pack_into("<QIIIHH", data, 412 + 24*i, label(name), i, 88, offset, n, 0x8001)
    for i, name in enumerate(("V", "W", last_buffer)):
        struct.pack_into("<QIIQII", data, 532 + 32*i, label(name), i, 99, label("Buffer"), 0, 1)
    base = len(data)
    data.extend(struct.pack("<f4xf4x6f", -0.0, 2, 3, 4, 5, 6, 7, 8))

    # Each nonempty directory immediately precedes its own arrays.
    def redirects(pairs):
        if not pairs:
            return 0
        start = len(data)
        data.extend(bytes(16 * len(pairs)))
        for i, pair in enumerate(pairs):
            for j, indices in enumerate(pair):
                struct.pack_into("<Q", data, start + 16*i + 8*j, len(data))
                data.extend(struct.pack("<i" + "i"*len(indices), len(indices), *indices))
        return start

    tables = ((16, 2, 2, 2, 412, 316, 532, base),
              (4, 1, 0, 0, 460, 380, 596, base + 16),
              (20, 2, 1, 1, 484, 380, 596, base + 20))
    for i, (size, props, tex, gpbf, p, t, g, values) in enumerate(tables):
        lods = (levels, (), last_levels)[i]
        struct.pack_into("<Q11I6Q", data, 16 + 100*i, names[i][0], 91, size, props, tex, gpbf, gpbf,
                         2, 5, 0x80000000, 0xfedcba98, len(lods), p, t, g, values, names[i][1],
                         redirects(lods))
    return data


class ReasyLayout(Mdf21Case):
    def setUp(self):
        super().setUp()
        self.path = self.src.with_suffix(".31")

    def inspect(self, data, status=0):
        self.path.write_bytes(data)
        return self.invoke("materials", self.path, "--profile", PROFILE, "--layout", status=status)

    def test_packed_rows_and_redirects(self):
        data = fixture()
        doc = self.inspect(data)
        self.assertEqual(doc["profile"], PROFILE)
        a, b, c = doc["layout"]["rows"]
        self.assertEqual([r["texture_table"] for r in (a, b, c)], [316, 380, 380])
        self.assertEqual([r["property_table"] for r in (a, b, c)], [412, 460, 484])
        self.assertEqual([r["gpbf_offset"] for r in (a, b, c)], [532, 596, 596])
        self.assertEqual(a["master_offset"], c["master_offset"])
        self.assertEqual([x["name"] for x in a["gpbf"]], ["V", "W"])
        self.assertEqual(a["textures"][0]["locked"], -1)
        self.assertEqual(a["properties"][0]["component_locked"], 0x8001)
        self.assertEqual(a["properties"][0]["component_bits"], [0x80000000])
        self.assertEqual((a["bake_count"], doc["materials"][0]["shader_type"], a["flags_b"]),
                         (2, 5, 0xfedcba98))
        start = a["value_offset"] + 40
        self.assertEqual((a["shader_lods"], a["lod_redirect"]), (3, start))
        self.assertEqual(a["lod_redirects"], [
            {"offset": start, "texture_indices_offset": start+48, "gpbf_indices_offset": start+60,
             "texture_indices": [1, 0], "gpbf_indices": [0, 1]},
            {"offset": start+16, "texture_indices_offset": start+72, "gpbf_indices_offset": start+76,
             "texture_indices": [], "gpbf_indices": [1]},
            {"offset": start+32, "texture_indices_offset": start+84, "gpbf_indices_offset": start+92,
             "texture_indices": [0], "gpbf_indices": []}])
        self.assertEqual((b["shader_lods"], b["lod_redirect"], b["lod_redirects"]), (0, 0, []))
        self.assertEqual(c["lod_redirect"], start + 96)
        self.assertEqual(c["lod_redirects"][0]["gpbf_indices"], [0])
        self.assertEqual(len(data), start + 128)
        master = "natives/stm/library/main.mmtrs"
        self.assertEqual(doc["materials"][0]["master"], master)
        self.assertEqual(doc["key_candidates"][master],
                         [master + ".221102761", master + ".250109895"])
        self.assertEqual(doc["key_candidates"]["natives/stm/m.rtex"], ["natives/stm/m.rtex.5"])
        if doc["listed"] is not None:
            self.assertEqual(set(doc["listed"]), {k for v in doc["key_candidates"].values() for k in v})

    def test_level_counts_and_master_paths(self):
        for n in (0, 1, 2, 4, 5):
            data = fixture("Lib/Base.mmtr", (((), ()),)*n)
            row = self.inspect(data)["layout"]["rows"][0]
            self.assertEqual(len(row["lod_redirects"]), n)
            self.assertEqual(row["lod_redirect"], row["value_offset"] + 40 if n else 0)
        for key in ("../a.mmtrs", "a.mmtrs.221102761", "a.mdf2", "natives/ps4/a.mmtrs"):
            self.inspect(fixture(key), status=1)

    def test_invalid_lists(self):
        for pair in (((-1,), ()), ((2,), ()), ((1, 1), ()), ((), (-1,)), ((), (2,)), ((), (1, 1))):
            self.inspect(fixture(levels=(pair,)), status=1)
        data = fixture()
        start = struct.unpack_from("<Q", data, 16 + 92)[0]
        for offset, fmt, value in ((64, "I", 0), (64, "I", 0xffffffff), (108, "Q", start - 4),
                (116 + 92, "Q", start), (216 + 92, "Q", start), (start, "Q", 0),
                (start + 8, "Q", start + 48), (start + 16, "Q", 2**64 - 1),
                (start + 48, "i", -1), (start + 72, "i", 1), (start + 76, "i", 0x7fffffff)):
            with self.subTest(offset=offset, value=value):
                bad = data.copy()
                struct.pack_into("<" + fmt, bad, offset, value)
                self.inspect(bad, status=1)
        self.inspect(data[:-1], status=1)
        self.inspect(data + b"\0", status=1)

    def test_index_budget_across_materials(self):
        # Two rows of 256 levels each reference all 128 slots. A final
        # valid, local index in an extra level crosses the document cap.
        data = bytearray(264 + 256*32)
        struct.pack_into("<4sHHQ", data, 0, b"MDF\0", 1, 2, 0)
        offsets = {}

        def label(text):
            pointer = offsets.setdefault(text, len(data))
            data.extend((text + "\0").encode("utf-16le"))
            return pointer

        masters = [(label(n), label("A.mmtrs")) for n in ("A", "B")]
        for i in range(2):
            struct.pack_into("<QIIIHH", data, 216 + 24*i, label("X"), 0, 0, 0, 1, 0)
        for i in range(256):
            struct.pack_into("<QIIQII", data, 264 + 32*i, label(f"Slot{i%128}"), 0, 0, label("P"), 0, 1)
        base = len(data)
        data.extend(bytes(8))
        for i, (name, master) in enumerate(masters):
            directory = len(data)
            struct.pack_into("<Q11I6Q", data, 16 + 100*i, name, 0, 4, 1, 0, 128, 128, 0, 1, 0, 0,
                             257, 216 + 24*i, 216, 264 + 4096*i, base + 4*i, master, directory)
            data.extend(bytes(257*16))
            for level in range(257):
                struct.pack_into("<QQ", data, directory + 16*level, len(data), len(data)+4)
                data.extend(struct.pack("<ii", 0, 128 if level < 256 else 0))
                if level < 256:
                    data.extend(struct.pack("<128i", *range(128)))
        rows = self.inspect(data)["layout"]["rows"]
        self.assertEqual(sum(len(d["gpbf_indices"]) for r in rows for d in r["lod_redirects"]), 65536)
        struct.pack_into("<i", data, len(data)-4, 1)
        data.extend(struct.pack("<i", 0))
        self.inspect(data, status=1)

    def test_duplicate_copies_gaps_and_contract(self):
        data = fixture()
        base = struct.unpack_from("<Q", data, 16 + 76)[0]
        for offset in (316 + 28, base - 4, base + 4, base + 12):
            bad = data.copy()
            bad[offset] ^= 1
            self.inspect(bad, status=1)
        bad = data.copy()
        # Correct text, but a pointer to a later copy of the same label.
        struct.pack_into("<Q", bad, 596 + 16, base - 14)
        self.inspect(bad, status=1)
        self.inspect(viewer_fixture(), status=1)
        self.path.write_bytes(data)
        self.invoke("materials", self.path, "--profile", "sf6-viewer", "--layout", status=1)
        self.invoke("materials", self.path, "--profile", PROFILE, status=2)
        self.invoke("materials", self.path, "--profile", PROFILE, "--stm", self.root, status=2)
        self.invoke("materials", self.src, "--profile", PROFILE, "--layout", status=1)
        self.invoke("set-parameter", self.path, "--profile", PROFILE, "--material", "A",
                    "--property", "X", "--component", 0, "--value", "3",
                    "--output", self.root / "edited.mdf2.31", status=2)


if __name__ == "__main__":
    ReasyLayout.cli = Path(sys.argv.pop(1)).resolve()
    unittest.main()
