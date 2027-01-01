"""Verify physical RE3 legacy MDF2.13 reports against generated little-endian records."""
from pathlib import Path
import struct
import sys
import unittest

from mdf21_read import Mdf21Case


def fixture(key="ZTint"):
    # Two 64-byte rows, two 32-byte textures, three 24-byte properties.
    # Only the last string changes length. Both rows use the shared master
    # and Alpha is a texture slot as well as a property in each row.
    data = bytearray(280)
    data.extend(("Steel\0Clay\0Library\\Surface.mmtr\0ZMask\0Alpha\0Paint\\Mask.tex\0"
                 + key + "\0").encode("utf-16le"))
    base = len(data)
    struct.pack_into("<4sHHQ", data, 0, b"MDF\0", 1, 2, 0)
    struct.pack_into("<Q6I4Q", data, 16, 280, 0xfedcba98, 24, 2, 2, 7, 0x80000001,
                     208, 144, base, 302)
    struct.pack_into("<Q6I4Q", data, 80, 292, 19, 12, 1, 0, 0x80000005, 0xffffffff,
                     256, 208, base + 24, 302)
    struct.pack_into("<QIIQQ", data, 144, 344, 0xffffffff, 2, 368, 0)
    struct.pack_into("<QIIQQ", data, 176, 356, 3, 0x80000004, 368, 0)
    struct.pack_into("<QIIII", data, 208, 398, 0x81234567, 6, 8, 4)
    struct.pack_into("<QIIII", data, 232, 356, 7, 0xabcdef98, 0, 1)
    struct.pack_into("<QIIII", data, 256, 356, 9, 10, 4, 2)
    # Two padding words look like NaNs. Neither belongs to a property.
    data.extend(struct.pack("<9I", 0x3f800000, 0xffffffff, 0x80000000, 1, 0x7f7fffff,
                            0x80000001, 0xffffffff, 0xbf000000, 0x3f000000))
    return data


class LegacyLayout(Mdf21Case):
    def setUp(self):
        super().setUp()
        self.src = self.src.with_suffix(".13")
        self.args = ("materials", self.src, "--profile", "re3-legacy")

    def inspect(self, data):
        self.src.write_bytes(data)
        report = self.invoke(*self.args, "--layout")
        layout = report.pop("layout")
        for index, material in enumerate(report["materials"]):
            self.assertEqual(material["mdf_index"], index)
            offset = 16 + 64 * index
            self.assertEqual(material.pop("name_hash"), struct.unpack_from("<I", data, offset + 8)[0])
            self.assertEqual((material.pop("shader_type"), material.pop("flags")),
                             struct.unpack_from("<II", data, offset + 24))
        self.assertEqual(report, self.invoke(*self.args))
        return layout, report

    def test_file_order_shared_strings_and_bits(self):
        path = "natives/stm/paint/mask.tex.190820018"
        master = "natives/stm/library/surface.mmtr.1905100741"

        def texture(offset, name_at, name, hashes):
            return dict(offset=offset, name_offset=name_at, name=name, hashes=hashes,
                        path_offset=368, path=r"Paint\Mask.tex", key=path)

        def prop(offset, name_at, name, hashes, start, relative, bits):
            return dict(offset=offset, name_offset=name_at, name=name, hashes=hashes,
                        relative_offset=relative, value_offset=start + relative, component_bits=bits)

        for key, base in (("ZTint", 410), ("ZColor", 412)):
            with self.subTest(key=key):
                data = fixture(key)
                layout, report = self.inspect(data)
                first, second = report["materials"]
                self.assertEqual((first["name"], second["name"]), ("Steel", "Clay"))
                self.assertEqual((first["master"], second["master"]), (master, master))
                self.assertEqual(first["textures"], {"Alpha": path, "ZMask": path})
                self.assertEqual(first["properties"]["Alpha"], [1.0])
                self.assertEqual(second["textures"], {})
                self.assertEqual(second["properties"], {"Alpha": [-0.5, 0.5]})
                bits = [0x80000000, 1, 0x7f7fffff, 0x80000001]
                words = struct.pack("<4f", *first["properties"][key])
                self.assertEqual(words, struct.pack("<4I", *bits))
                shared = dict(master_offset=302, master_path=r"Library\Surface.mmtr")
                self.assertEqual(layout, dict(suffix=13, revision=1, size=base + 36, rows=[
                    dict(**shared, mdf_index=0, offset=16, name_offset=280, texture_table=144,
                         property_table=208, value_offset=base, value_size=24,
                         textures=[texture(144, 344, "ZMask", [0xffffffff, 2]),
                                   texture(176, 356, "Alpha", [3, 0x80000004])],
                         properties=[prop(208, 398, key, [0x81234567, 6], base, 8, bits),
                                     prop(232, 356, "Alpha", [7, 0xabcdef98], base, 0, [0x3f800000])]),
                    dict(**shared, mdf_index=1, offset=80, name_offset=292, texture_table=208,
                         property_table=256, value_offset=base + 24, value_size=12, textures=[],
                         properties=[prop(256, 356, "Alpha", [9, 10], base + 24, 4,
                                          [0xbf000000, 0x3f000000])])]))

    def test_rtex_and_unused_string_copy(self):
        data = fixture()
        data[368:398] = "Paint\\Sky.rtex\0".encode("utf-16le")
        # A second physical copy of Alpha shifts the values, but every
        # descriptor still points at the first one.
        data[410:410] = data[356:368]
        struct.pack_into("<Q", data, 64, 422)
        struct.pack_into("<Q", data, 128, 446)
        layout, _ = self.inspect(data)
        row, other = layout["rows"]
        slot = row["textures"][1]
        self.assertEqual((slot["path"], slot["key"]), (r"Paint\Sky.rtex", "natives/stm/paint/sky.rtex.4"))
        self.assertEqual((slot["name_offset"], other["properties"][0]["name_offset"]), (356, 356))
        self.assertEqual((row["value_offset"], other["value_offset"]), (422, 446))

    def test_propertyless_eof(self):
        for name, end in (("Rock", 132), ("Stone", 134)):
            with self.subTest(name=name):
                data = bytearray(80) + (name + "\0Library/Surface.mmtr\0").encode("utf-16le")
                master = 80 + 2 * (len(name) + 1)
                struct.pack_into("<4sHHQQ6I4Q", data, 0, b"MDF\0", 1, 1, 0, 80, 5, 0, 0, 0,
                                 7, 9, 80, 80, end, master)
                layout, report = self.inspect(data)
                self.assertEqual(report["materials"][0]["name"], name)
                self.assertEqual(layout, dict(suffix=13, revision=1, size=end, rows=[
                    dict(mdf_index=0, offset=16, name_offset=80, master_offset=master,
                         master_path="Library/Surface.mmtr", texture_table=80, property_table=80,
                         value_offset=end, value_size=0, textures=[], properties=[])]))
                self.src.write_bytes(data + b"\0\0")
                self.invoke(*self.args, "--layout", status=1)

    def test_aliases_are_readable_but_prevent_edits(self):
        for relative, count in ((8, 4), (12, 1)):
            with self.subTest(relative=relative):
                data = fixture()
                struct.pack_into("<II", data, 248, relative, count)
                layout, _ = self.inspect(data)
                tint, alpha = layout["rows"][0]["properties"]
                start = (relative - 8) // 4
                self.assertEqual(alpha["component_bits"], tint["component_bits"][start:start + count])
                self.assertEqual(alpha["value_offset"], 410 + relative)
                # Even an edit in the other row must leave no output.
                self.invoke("set-parameter", self.src, "--profile", "re3-legacy", "--material", "Clay",
                            "--property", "Alpha", "--component", 1, "--value", "1",
                            "--output", self.root / "out.mdf2.13", status=1)

    def test_invalid_layout(self):
        def reject(data):
            self.src.write_bytes(data)
            self.invoke(*self.args, "--layout", status=1)

        for at, fmt, value in ((4, "H", 2), (6, "H", 1), (16, "Q", 281), (16, "Q", 282), (32, "I", 1),
                               (36, "I", 1), (56, "Q", 160), (80, "Q", 280), (96, "I", 1025),
                               (112, "Q", 232), (128, "Q", 430), (168, "I", 1), (172, "I", 1),
                               (176, "Q", 344), (192, "Q", 370), (192, "Q", 2**64 - 1), (224, "I", 2),
                               (228, "I", 0x10004), (232, "Q", 398), (248, "I", 24),
                               (252, "I", 0), (276, "I", 5), (-4, "I", 0x7f800000)):
            with self.subTest(at=at, value=value):
                data = fixture()
                struct.pack_into("<" + fmt, data, at, value)
                reject(data)
        for end in (143, 207, 279, 409, -1):
            reject(fixture()[:end])
        reject(fixture() + bytes(4))
        # An odd start and gaps between rows fail even if the second ends at EOF.
        for at, gap, base in ((410, 1, 411), (434, 2, 410), (434, 4, 410)):
            data = fixture()
            data[at:at] = bytes(gap)
            struct.pack_into("<Q", data, 64, base)
            struct.pack_into("<Q", data, 128, 434 + gap)
            reject(data)

    def test_explicit_profile(self):
        profiles = self.invoke("materials", "--profiles")["layout_profiles"]
        self.assertEqual([p for p in profiles if p["profile"] == "re3-legacy"], [
            dict(profile="re3-legacy", game="re3", suffix=13, row_size=64,
                 dictionary="re3-legacy", inspection_only=False)])
        self.src.write_bytes(fixture())
        self.invoke("materials", self.src, "--layout", status=2)
        for extra in (("--layout",), ("--stm", self.root), ("--x64", self.root)):
            self.invoke(*self.args, "--layout", *extra, status=2)
        for suffix in (".10", ".013", ".21"):
            wrong = self.src.with_suffix(suffix)
            wrong.write_bytes(fixture())
            self.invoke("materials", wrong, "--profile", "re3-legacy", "--layout", status=1)


if __name__ == "__main__":
    LegacyLayout.cli = Path(sys.argv.pop(1)).resolve()
    unittest.main()
