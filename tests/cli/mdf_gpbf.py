"""Generated GPBF layout checks for the five 80-byte MDF2 profiles."""
from pathlib import Path
import struct
import sys
import unittest

from mdf21_read import Mdf21Case


PROFILES = {"re8": 19, "re2-rt": 21, "re3-rt": 21, "re7-rt": 21, "mhrise": 23}
BUFFER_PATH = r"Buffers\Dust.gpbf"


def fixture(counts=(1,), properties=2, gap=0, grouped=False, buffer_path=BUFFER_PATH):
    """One texture per row. Put a GPBF-only name first and its shared path last."""
    rows = len(counts)
    textures = 16 + 80 * rows
    fields = textures + 32 * rows
    cursor = fields + 24 * properties * rows + gap
    data = bytearray(cursor + 32 * sum(counts))
    struct.pack_into("<4sHHQ", data, 0, b"MDF\0", 1, rows, 0)

    def label(text):
        offset = len(data)
        data.extend((text + "\0").encode("utf-16le"))
        return offset

    names = [label(s) for s in ("Wind", "Ash")[:sum(counts)]]
    materials = [label(f"Layer{i}") for i in range(rows)]
    master, slot, texture = map(label, ("Paint/Base.mmtr", "Detail", "Paint/Dust.tex"))
    keys = [label(f"Gain{p}") for p in range(properties)]
    paths = [label(s) for s in (buffer_path, "Buffers/Other.gpbf")[:max(counts)]]
    pair = 0
    for i, count in enumerate(counts):
        tex = textures + 32 * i
        props = fields + 24 * properties * i
        struct.pack_into("<Q8I5Q", data, 16 + 80 * i, materials[i], 11, 4 * properties,
                         properties, 1, count, count, 3, 5, props, tex, cursor, len(data), master)
        struct.pack_into("<QIIQQ", data, tex, slot, 13, 14, texture, 0)
        for p, key in enumerate(keys):
            struct.pack_into("<QIIIHH", data, props + 24 * p, key, 21, 22, 4 * p, 1, 0)
            data.extend(struct.pack("<f", i + p + 1))
        for j in range(count):
            words = (0, 1) if pair else (0xFFFFFFFF, 0x80000001)
            struct.pack_into("<QIIQII", data, cursor, names[pair], 0xFEDCBA98, pair, paths[j], *words)
            cursor += 32
            pair += 1
    if grouped:
        # Two complete pairs, reordered as name, name, path, path.
        data[cursor - 48:cursor - 16] = data[cursor - 32:cursor - 16] + data[cursor - 48:cursor - 32]
    return data


class GpbfLayout(Mdf21Case):
    def inspect(self, data, profile="re3-rt", status=0):
        path = self.src.with_suffix(f".{PROFILES[profile]}")
        path.write_bytes(data)
        return self.invoke("materials", path, "--profile", profile, "--layout", status=status)

    def test_packed_rows_and_shared_strings(self):
        for counts, props, offsets, pool in (((1,), 2, [176], 208),
                                             ((1,), 1, [152], 184),
                                             ((0, 1, 1), 2, [496, 496, 528], 560),
                                             ((1, 0, 1), 2, [496, 528, 528], 560)):
            data = fixture(counts, props)
            path = len(data) - 4 * props * len(counts) - 2 * (len(BUFFER_PATH) + 1)
            for profile, suffix in PROFILES.items():
                with self.subTest(profile=profile, counts=counts, properties=props):
                    report = self.inspect(data, profile)
                    layout = report["layout"]
                    self.assertEqual(layout["suffix"], suffix)
                    self.assertEqual([r["gpbf_offset"] for r in layout["rows"]], offsets)
                    pair = 0
                    for i, row in enumerate(layout["rows"]):
                        self.assertEqual(row["gpbf_counts"], [counts[i], counts[i]])
                        self.assertEqual(report["materials"][i]["properties"]["Gain0"], [i + 1])
                        if not counts[i]:
                            self.assertEqual(row["gpbf"], [])
                            continue
                        self.assertEqual(row["gpbf"], [{
                            "offset": offsets[i], "name_offset": pool + 10 * pair,
                            "name": ("Wind", "Ash")[pair], "hashes": [0xFEDCBA98, pair],
                            "path_offset": path, "path": BUFFER_PATH,
                            "words": [[0xFFFFFFFF, 0x80000001], [0, 1]][pair]
                        }])
                        pair += 1

    def test_ambiguous_orders_and_alignment(self):
        for profile in PROFILES:
            with self.subTest(profile=profile):
                self.inspect(fixture(properties=1, gap=8), profile, status=1)
                for grouped in (False, True):
                    self.inspect(fixture((2,), grouped=grouped), profile, status=1)

    def test_counts_and_cursors(self):
        for counts in ((0, 1), (1, 0), (1, 2), (0xFFFFFFFF, 0xFFFFFFFF)):
            with self.subTest(counts=counts):
                data = fixture()
                struct.pack_into("<II", data, 40, *counts)
                self.inspect(data, status=1)
        # Last row must follow its predecessor exactly, even if an earlier row was empty.
        for offset in (488, 496, 526, 530, 560, 2**64 - 1):
            with self.subTest(offset=offset):
                data = fixture((0, 1, 1))
                struct.pack_into("<Q", data, 16 + 2 * 80 + 56, offset)
                self.inspect(data, status=1)
        data = fixture()
        for length in (175, 207, len(data) - 1):
            self.inspect(data[:length], status=1)

    def test_string_boundaries(self):
        original = fixture()
        base = len(original) - 8
        # Place valid-looking UTF-16 strings in the GPBF tail and the value block.
        for field in (176, 192):
            for offset in (0, 200, 209, base, 2**64 - 1):
                with self.subTest(field=field, offset=offset):
                    data = original.copy()
                    struct.pack_into("<I", data, 200, 65)
                    struct.pack_into("<I", data, base, 66)
                    struct.pack_into("<Q", data, field, offset)
                    self.inspect(data, status=1)
        # The first value starts with two zero bytes. It cannot terminate the path.
        struct.pack_into("<H", original, base - 2, 67)
        self.inspect(original, status=1)

    def test_pool_start_and_label_limit(self):
        # A non-GPBF descriptor must not point into "Wind" either. All these
        # offsets would decode as the printable suffix "ind".
        for field in (16, 96, 128):
            data = fixture()
            struct.pack_into("<Q", data, field, 210)
            self.inspect(data, status=1)
        # Move the first reference forward to another complete label.
        # This leaves an unclaimed gap between the last pair and the pool.
        data = fixture()
        struct.pack_into("<Q", data, 176, 218)
        self.inspect(data, status=1)
        path = "X" * 1023
        layout = self.inspect(fixture(buffer_path=path))["layout"]
        self.assertEqual(layout["rows"][0]["gpbf"][0]["path"], path)
        for invalid in ("", path + "X", "Bad\nPath", "\u0100"):
            self.inspect(fixture(buffer_path=invalid), status=1)

    def test_inspection_only(self):
        data = fixture((0, 1))
        for profile, suffix in PROFILES.items():
            path = self.src.with_suffix(f".{suffix}")
            path.write_bytes(data)
            self.invoke("materials", path, "--profile", profile, status=1)
        self.invoke("materials", self.src, "--profile", "re3-rt", "--stm", self.root, status=1)
        for name in ("Layer0", "Layer1"):
            self.invoke("set-parameter", self.src, "--profile", "re3-rt", "--material", name,
                        "--property", "Gain0", "--component", 0, "--value", "3",
                        "--output", self.root / "edited.mdf2.21", status=1)


if __name__ == "__main__":
    GpbfLayout.cli = Path(sys.argv.pop(1)).resolve()
    unittest.main()
