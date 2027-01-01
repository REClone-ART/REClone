"""Verify the opt-in MDF2.21 layout using offsets in generated source bytes."""
from pathlib import Path
import struct
import sys
import unittest

from mdf21_read import Mdf21Case, PROFILES, empty_fixture, fixture


def expected_layout(data, tex):
    # The fixture has descriptor offsets independent of the string and value pool sizes.
    def label(offset):
        return data[offset:-64].decode("utf-16le").split("\0", 1)[0]

    def texture(offset):
        name, first, second, path = struct.unpack_from("<QIIQ", data, offset)
        raw = label(path)
        key = raw.replace("\\", "/").lower()
        version = 5 if key.endswith(".rtex") else tex
        return {"offset": offset, "name_offset": name, "name": label(name), "hashes": [first, second],
                "path_offset": path, "path": raw, "key": f"natives/stm/{key}.{version}"}

    def prop(offset, base):
        name, first, second, relative, count = struct.unpack_from("<QIIIH", data, offset)
        words = struct.unpack_from(f"<{count}I", data, base + relative)
        return {"offset": offset, "name_offset": name, "name": label(name), "hashes": [first, second],
                "relative_offset": relative, "value_offset": base + relative, "component_bits": list(words)}

    rows = []
    descriptors = [((176, 208), (272, 296)), ((240,), (320, 344))]
    for index, (textures, properties) in enumerate(descriptors):
        offset = 16 + 80 * index
        name, = struct.unpack_from("<Q", data, offset)
        base = len(data) - 64 + 32 * index
        rows.append({"mdf_index": index, "offset": offset, "name_offset": name,
                     "master_offset": 368, "master_path": "Library/Layer.mmtr",
                     "texture_table": textures[0], "property_table": properties[0], "gpbf_offset": 368,
                     "value_offset": base, "value_size": 32, "textures": [texture(t) for t in textures],
                     "properties": [prop(p, base) for p in properties]})
    return {"suffix": 21, "revision": 1, "size": len(data), "rows": rows}


class Mdf21Layout(Mdf21Case):
    def inspect(self, data, profile):
        self.src.write_bytes(data)
        args = ("materials", self.src, "--profile", profile)
        report = self.invoke(*args, "--layout")
        layout = report.pop("layout")
        self.assertEqual(self.invoke(*args), report)
        return layout, report

    def test_record_order_offsets_and_bits(self):
        for key in ("Mix", "Gain"):
            data = fixture(key, color_path=r"Paint\Detail.tex")
            # Exercise sign bits in each recorded hash and both shared label references.
            struct.pack_into("<II", data, 184, 0x80000000, 0xFFFFFFFF)
            struct.pack_into("<II", data, 280, 0xFEDCBA98, 0x87654321)
            base = len(data) - 64
            self.assertEqual(base % 4, 0 if key == "Mix" else 2)
            struct.pack_into("<III", data, base + 20, 1, 0x7F7FFFFF, 0x80000001)
            for profile, (tex, _) in PROFILES.items():
                with self.subTest(profile=profile, key=key):
                    layout, report = self.inspect(data, profile)
                    self.assertEqual(layout, expected_layout(data, tex))
                    bits = layout["rows"][0]["properties"][0]["component_bits"]
                    self.assertEqual(bits, [0x80000000, 1, 0x7F7FFFFF, 0x80000001])
                    for row, material in zip(layout["rows"], report["materials"]):
                        for prop in row["properties"]:
                            values = material["properties"][prop["name"]]
                            actual = [struct.unpack("<I", struct.pack("<f", v))[0] for v in values]
                            self.assertEqual(actual, prop["component_bits"])

    def test_distinct_storage_preserves_summary(self):
        source = fixture()
        changed = source.copy()
        # Exchange the texture records, relocate Mix and keep both components intact.
        changed[176:240] = source[208:240] + source[176:208]
        struct.pack_into("<I", changed, 312, 0)
        changed[536:552] = source[544:552] + b"\xff" * 8
        before, summary = self.inspect(source, "re2-rt")
        after, other = self.inspect(changed, "re2-rt")
        self.assertEqual(summary, other)
        self.assertEqual(before, expected_layout(source, 34))
        self.assertEqual(after, expected_layout(changed, 34))
        self.assertNotEqual(before, after)

    def test_empty_row(self):
        data = empty_fixture()
        for profile in PROFILES:
            with self.subTest(profile=profile):
                layout, _ = self.inspect(data, profile)
                self.assertEqual(layout, {"suffix": 21, "revision": 1, "size": len(data), "rows": [{
                    "mdf_index": 0, "offset": 16, "name_offset": 96, "master_offset": 110,
                    "master_path": "Library/Layer.mmtr", "texture_table": 96, "property_table": 96,
                    "gpbf_offset": 96, "value_offset": len(data), "value_size": 0,
                    "textures": [], "properties": []}]})

    def test_reject_invalid_layout_before_reporting(self):
        for at, value in ((312, 16), (120, 1), (152, 370), (364, 0x10003), (596, 0x7F800000)):
            data = fixture()
            struct.pack_into("<I", data, at, value)
            self.src.write_bytes(data)
            for profile in PROFILES:
                with self.subTest(profile=profile, at=at):
                    self.invoke("materials", self.src, "--profile", profile, "--layout", status=1)

    def test_layout_option_contract(self):
        for profile in ("re2-legacy", "dmc5", "unknown-rt"):
            self.invoke("materials", self.src, "--profile", profile, "--layout", status=2)
        self.src.write_bytes(fixture())
        self.invoke("materials", self.src, "--profile", "re3-legacy", "--layout", status=1)
        for profile in PROFILES:
            for options in (("--other",), ("--layout", "--layout"), ("--stm", "--layout"),
                            ("--layout", "--stm", self.root),
                            ("--stm", self.root, "--layout")):
                self.invoke("materials", self.src, "--profile", profile, *options, status=2)
        wrong = self.root / "wrong.mdf2.13"
        wrong.write_bytes(fixture())
        self.invoke("materials", wrong, "--profile", "re2-rt", "--layout", status=1)


if __name__ == "__main__":
    Mdf21Layout.cli = Path(sys.argv.pop(1)).resolve()
    unittest.main()
