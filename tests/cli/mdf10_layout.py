"""Exercise the same physical MDF2.10 records under both x64 game profiles."""
from pathlib import Path
import struct
import sys
import unittest

from mdf10_edit import PROFILES, model
from mdf21_read import Mdf21Case


def fixture(duplicate=False):
    data, base = model()
    # Both textures belong to Stone. Glass has no texture and points at
    # the end of the texture table. The master and property names are shared.
    struct.pack_into("<I", data, 36, 2)
    struct.pack_into("<II", data, 40, 0x80000007, 0xffffffff)
    struct.pack_into("<I", data, 88, 0x87654321)
    struct.pack_into("<I", data, 100, 0)
    struct.pack_into("<Q", data, 120, 192)
    struct.pack_into("<QIIQ", data, 168, base, 0xfedcba98, 3, base + 12)
    struct.pack_into("<II", data, 200, 0xffffffff, 0x81234567)
    extra = "Alpha\0Paint\\Sky.rtex\0" + ("Tint\0" if duplicate else "")
    data[base:base] = extra.encode("utf-16le")
    base = len(data) - 64
    struct.pack_into("<Q", data, 64, base)
    struct.pack_into("<Q", data, 128, base + 32)
    struct.pack_into("<4I", data, base + 12, 0x80000000, 1, 0x7f7fffff, 0x80000001)
    return data


class Mdf10Layout(Mdf21Case):
    def setUp(self):
        super().setUp()
        self.src = self.src.with_suffix(".10")

    def inspect(self, data, profile):
        self.src.write_bytes(data)
        args = ("materials", self.src, "--profile", profile)
        result = self.invoke(*args, "--layout")
        layout = result.pop("layout")
        for i, row in enumerate(result["materials"]):
            self.assertEqual(row["mdf_index"], i)
            self.assertEqual(row.pop("name_hash"), struct.unpack_from("<I", data, 24 + 64*i)[0])
            self.assertEqual((row.pop("shader_type"), row.pop("flags")),
                             struct.unpack_from("<II", data, 40 + 64*i))
        self.assertEqual(result, self.invoke(*args))
        return result, layout

    def test_records_and_profile_keys(self):
        bits = [0x80000000, 1, 0x7f7fffff, 0x80000001]

        def properties(at, start, hashes, words):
            return [
                dict(offset=at, name_offset=414, name="Tint", hashes=hashes, relative_offset=12,
                     value_offset=start + 12, component_bits=words),
                dict(offset=at + 24, name_offset=404, name="Gain", hashes=[333, 444], relative_offset=4,
                     value_offset=start + 4, component_bits=[0x3f800000])]

        for profile, (tex, mmtr) in PROFILES.items():
            color = f"natives/x64/paint/color.tex.{tex}"
            target = "natives/x64/paint/sky.rtex.4"
            master = f"natives/x64/library/surface.mmtr.{mmtr}"
            textures = [
                dict(offset=144, name_offset=354, name="ColorMap", hashes=[123, 456],
                     path_offset=372, path="Paint/Color.tex", key=color),
                dict(offset=168, name_offset=426, name="Alpha", hashes=[0xfedcba98, 3],
                     path_offset=438, path=r"Paint\Sky.rtex", key=target)]
            for duplicate, base in ((False, 468), (True, 478)):
                with self.subTest(profile=profile, base=base):
                    report, layout = self.inspect(fixture(duplicate), profile)
                    self.assertEqual(set(report), {"materials", "profile", "listed"})
                    self.assertEqual(report["profile"], profile)
                    if profile == "re2-legacy" or report["listed"] is not None:
                        self.assertEqual(set(report["listed"]), {master, color, target})
                    stone, glass = report["materials"]
                    self.assertEqual((stone["master"], glass["master"]), (master, master))
                    self.assertEqual(stone["textures"], {"ColorMap": color, "Alpha": target})
                    self.assertEqual(glass["textures"], {})
                    self.assertEqual(struct.pack("<4f", *stone["properties"]["Tint"]), struct.pack("<4I", *bits))
                    shared = dict(master_offset=312, master_path="Library/Surface.mmtr", value_size=32)
                    self.assertEqual(layout, dict(suffix=10, revision=1, size=base + 64, rows=[
                        dict(**shared, mdf_index=0, offset=16, name_offset=288, texture_table=144,
                             property_table=192, value_offset=base, textures=textures,
                             properties=properties(192, base, [0xffffffff, 0x81234567], bits)),
                        dict(**shared, mdf_index=1, offset=80, name_offset=300, texture_table=192,
                             property_table=240, value_offset=base + 32, textures=[],
                             properties=properties(240, base + 32, [111, 222],
                                                   [0x40600000, 0x3e000000, 0xbf800000, 0]))]))

    def test_wide_offset_and_aliases(self):
        data, base = model()
        # Insert a gap before Tint. A 16-bit offset would point at NaNs.
        data[base + 12:base + 12] = b"\xff" * 65536
        struct.pack_into("<I", data, 28, 65568)
        struct.pack_into("<I", data, 212, 65548)
        struct.pack_into("<Q", data, 128, base + 65568)
        for profile in PROFILES:
            for count, relative in ((4, 65548), (1, 65552)):
                with self.subTest(profile=profile, relative=relative):
                    struct.pack_into("<II", data, 232, count, relative)
                    _, layout = self.inspect(data, profile)
                    tint, gain = layout["rows"][0]["properties"]
                    self.assertEqual(tint["relative_offset"], 65548)
                    self.assertEqual(gain["value_offset"], base + relative)
                    start = (relative - 65548) // 4
                    self.assertEqual(gain["component_bits"], tint["component_bits"][start:start + count])
                    self.invoke("set-parameter", self.src, "--profile", profile, "--material", "Glass",
                                "--property", "Gain", "--component", 0, "--value", "2",
                                "--output", self.root / "out.mdf2.10", status=1)

    def test_reject_inconsistent_layouts(self):
        def reject(data):
            self.src.write_bytes(data)
            for profile in PROFILES:
                self.invoke("materials", self.src, "--profile", profile, "--layout", status=1)

        for at, fmt, value in ((4, "H", 2), (6, "H", 256), (8, "Q", 1), (16, "Q", 290),
                               (32, "I", 1), (36, "I", 1), (48, "Q", 200), (56, "Q", 152),
                               (80, "Q", 288), (120, "Q", 168), (128, "Q", 492), (160, "Q", 374),
                               (168, "Q", 354), (184, "Q", 2**64 - 1), (192, "Q", 468),
                               (208, "I", 0x10004), (208, "I", 0), (212, "I", 2),
                               (212, "I", 0xfffffffc), (216, "Q", 414), (280, "I", 5),
                               (480, "I", 0x7f800000)):
            with self.subTest(at=at, value=value):
                data = fixture()
                struct.pack_into("<" + fmt, data, at, value)
                reject(data)
        data = fixture()
        for cut in (15, 143, 191, 287, 467, len(data) - 1):
            reject(data[:cut])
        # Keep the last value block at EOF. Isolate an odd base and a gap
        # between two otherwise valid, non-overlapping blocks.
        for at, gap in ((468, 1), (500, 4)):
            shifted = data.copy()
            shifted[at:at] = bytes(gap)
            if at == 468:
                struct.pack_into("<Q", shifted, 64, 468 + gap)
            struct.pack_into("<Q", shifted, 128, 500 + gap)
            reject(shifted)
        # Ordinary reads can tolerate a trailer. A physical layout must account for EOF.
        self.src.write_bytes(data + bytes(4))
        for profile in PROFILES:
            self.invoke("materials", self.src, "--profile", profile)
        reject(data + bytes(4))

    def test_routes_and_options(self):
        profiles = self.invoke("materials", "--profiles")["layout_profiles"]
        self.src.write_bytes(fixture())
        for profile, game in (("re2-legacy", "re2"), ("dmc5", "dmc5")):
            self.assertEqual([p for p in profiles if p["profile"] == profile], [
                dict(profile=profile, game=game, suffix=10, row_size=64,
                     dictionary=profile, inspection_only=False)])
            args = ("materials", self.src, "--profile", profile)
            for extra in (("--layout",), ("--x64", self.root), ("--stm", self.root)):
                self.invoke(*args, "--layout", *extra, status=2)
            for suffix in (".010", ".13", ".10.bak"):
                wrong = self.src.with_suffix(suffix)
                wrong.write_bytes(fixture())
                self.invoke("materials", wrong, "--profile", profile, "--layout", status=1)
        self.invoke("materials", self.src, "--profile", "dmc5", "--x64", self.root, status=2)
        self.invoke("materials", self.src, "--layout", status=2)


if __name__ == "__main__":
    Mdf10Layout.cli = Path(sys.argv.pop(1)).resolve()
    unittest.main()
