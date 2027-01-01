"""Generated, packed MDF2.13 records for read-only Resistance inspection."""
from pathlib import Path
import struct
import sys
import unittest

from mdf21_read import Mdf21Case


EMPTY_HASH = 0x81f16f39


def fixture(names=("",), master="Library/Layer.mmtr", slot="Mask", path="Paint/Mask.tex", key="Gain"):
    # Only the first row owns descriptors. Each use occupies physical space
    # even when the pointer refers back to the first copy of that string.
    texture = 16 + 64 * len(names)
    prop = texture + 32
    data = bytearray(prop + 24)
    struct.pack_into("<4sHHQ", data, 0, b"MDF\0", 1, len(names), 0)
    first = {}

    def text(s):
        pointer = first.setdefault(s, len(data))
        data.extend((s + "\0").encode("utf-16le"))
        return pointer

    labels = [(text(name), text(master)) for name in names]
    struct.pack_into("<QIIQiI", data, texture, text(slot), 1, 2, text(path), 0, 0)
    struct.pack_into("<QIIIHH", data, prop, text(key), 3, 4, 0, 2, 0)
    values = len(data)
    data.extend(struct.pack("<ff", -0.0, -0.5))
    for i, (name, material) in enumerate(labels):
        full = int(i == 0)
        # Named rows retain the opaque hash even if it matches the empty one.
        struct.pack_into("<Q6I4Q", data, 16 + 64*i, name, EMPTY_HASH, 8*full, full, full, 7, 9,
                         prop if full else prop + 24, texture if full else prop,
                         values if full else len(data), material)
    return data


class Resistance(Mdf21Case):
    def inspect(self, data, status=0):
        src = self.src.with_suffix(".13")
        src.write_bytes(data)
        return self.invoke("materials", src, "--profile", "resistance", "--layout", status=status)

    def test_explicit_empty_name(self):
        data = fixture()
        doc = self.inspect(data)
        row, = doc["layout"]["rows"]
        self.assertEqual((row["name_offset"], row["master_offset"]), (136, 138))
        self.assertEqual(row["master_path"], "Library/Layer.mmtr")
        self.assertEqual(row["properties"][0]["component_bits"], [0x80000000, 0xbf000000])
        master, texture = "natives/stm/library/layer.mmtr", "natives/stm/paint/mask.tex"
        self.assertEqual(doc["materials"], [
            {"mdf_index": 0, "name": "", "name_hash": EMPTY_HASH, "shader_type": 7, "flags": 9,
             "master": master, "textures": {"Mask": texture}, "properties": {"Gain": [-0.0, -0.5]}}])
        self.assertEqual(doc["key_candidates"], {master: [master + ".1905100741"],
                                                 texture: [texture + ".190820018"]})

    def test_missing_or_misplaced_name(self):
        data = fixture()
        values, = struct.unpack_from("<Q", data, 64)
        for offset in (0, 8, 128, 134, 135, 137, 138, values - 2, values, len(data), 2**64 - 1):
            with self.subTest(offset=offset):
                bad = data.copy()
                struct.pack_into("<Q", bad, 16, offset)
                self.inspect(bad, status=1)
        for pos, fmt, value in ((24, "I", 0), (24, "I", EMPTY_HASH ^ 1), (72, "Q", 140),
                                (136, "H", 1), (136, "H", 0x100), (136, "H", ord("A"))):
            with self.subTest(pos=pos, value=value):
                bad = data.copy()
                struct.pack_into("<" + fmt, bad, pos, value)
                self.inspect(bad, status=1)

    def test_other_strings_and_duplicate_rows(self):
        # Both the pointer and physical copy for an empty field are consistent.
        # A cached empty name must never satisfy another label's validation.
        for field in ("master", "slot", "path", "key"):
            with self.subTest(field=field):
                self.inspect(fixture(**{field: ""}), status=1)
        self.inspect(fixture(master="../Bad.mmtr"), status=1)
        self.inspect(fixture(path="../Bad.tex"), status=1)
        names = ("First", "Second")
        self.assertEqual([m["name"] for m in self.inspect(fixture(names))["materials"]], list(names))
        for labels in (("", ""), ("", "B"), ("A", ""), ("A", "A")):
            with self.subTest(labels=labels):
                self.inspect(fixture(labels), status=1)

    def test_no_implicit_or_write_route(self):
        src = self.src.with_suffix(".13")
        src.write_bytes(fixture())
        self.invoke("materials", src, "--profile", "resistance", status=2)
        self.invoke("materials", src, "--profile", "re3-legacy", status=1)
        self.invoke("materials", src, "--profile", "re3-legacy", "--layout", status=1)
        self.invoke("set-parameter", src, "--profile", "resistance", "--material", "",
                    "--property", "Gain", "--component", 1, "--value", "3",
                    "--output", self.root / "edited.mdf2.13", status=2)


if __name__ == "__main__":
    Resistance.cli = Path(sys.argv.pop(1)).resolve()
    unittest.main()
