"""Generated 80-byte material rows for RE8 and the Sunbreak-era MH Rise profile."""
from pathlib import Path
import shutil
import struct
import sys
import tempfile
import unittest

from mdf21_layout import expected_layout
from mdf21_read import Mdf21Case, fixture


# Physical MDF2 suffix, TEX suffix, MMTR suffix, optional dictionary name.
PROFILES = {"re8": (19, 30, 2102188797, "RE8_STM_Release.list"),
            "mhrise": (23, 28, 220427553, "MHR_STM_Release.list")}


class ModernMaterials(Mdf21Case):
    def source(self, suffix, data):
        path = self.src.with_suffix(f".{suffix}")
        path.write_bytes(data)
        return path

    def test_profile_keys_and_file_order(self):
        # Identical fixture bytes acquire different physical keys under each profile.
        data = fixture("Gain", color_path=r"Paint\Detail.tex")
        data[176:240] = data[208:240] + data[176:208]
        struct.pack_into("<II", data, 184, 0xFFFFFFFF, 0x87654321)
        struct.pack_into("<II", data, 280, 0x89ABCDEF, 0x80000000)
        for profile, (suffix, tex, mmtr, _) in PROFILES.items():
            with self.subTest(profile=profile):
                args = ("materials", self.source(suffix, data), "--profile", profile)
                report = self.invoke(*args, "--layout")
                expected = expected_layout(data, tex)
                expected["suffix"] = suffix
                self.assertEqual(report.pop("layout"), expected)
                self.assertEqual(report, self.invoke(*args))
                self.assertEqual(report["profile"], profile)
                master = f"natives/stm/library/layer.mmtr.{mmtr}"
                detail = f"natives/stm/paint/detail.tex.{tex}"
                target = "natives/stm/paint/mask.rtex.5"
                self.assertEqual(report["materials"], [
                    {"mdf_index": 0, "name": "Glaze", "name_hash": 0x81234567,
                     "shader_type": 7, "flags": 0x80000001, "master": master,
                     "textures": {"Detail": detail, "Mask": target},
                     "properties": {"Tint": [-0.0, 0.125, -0.5, 1], "Gain": [2, 3]}},
                    {"mdf_index": 1, "name": "Clay", "name_hash": 0x89ABCDEF,
                     "shader_type": 0x80000005, "flags": 0x1234, "master": master,
                     "textures": {"Detail": detail}, "properties": {"Gain": [7], "Tint": [4, 5, 6]}}
                ])
                if report["listed"] is not None:
                    self.assertEqual(set(report["listed"]), {master, detail, target})
                    self.assertTrue(all(isinstance(value, bool) for value in report["listed"].values()))

    def test_absent_and_corrupt_dictionaries(self):
        # Isolate the executable and its optional metadata from the installed copy.
        with tempfile.TemporaryDirectory() as folder:
            self.cli = Path(shutil.copy2(self.cli, folder))
            lists = Path(folder) / "resources/metadata/path_lists"
            lists.mkdir(parents=True)
            for profile, (suffix, _, _, name) in PROFILES.items():
                with self.subTest(profile=profile):
                    args = ("materials", self.source(suffix, fixture()), "--profile", profile)
                    self.assertIsNone(self.invoke(*args)["listed"])
                    (lists / name).write_bytes(b"invalid")
                    self.invoke(*args, "--layout", status=1)

    def test_explicit_read_only_profiles(self):
        for profile, (suffix, *_) in PROFILES.items():
            with self.subTest(profile=profile):
                path = self.source(suffix, fixture())
                self.invoke("materials", path, status=2)
                self.invoke("materials", path, "--profile", "unknown", status=2)
                self.invoke("materials", path, "--profile", "re3-rt", status=1)
                for mount in ("--stm", "--x64"):
                    self.invoke("materials", path, "--profile", profile, mount, self.root, status=2)
                self.invoke("set-parameter", path, "--profile", profile, "--material", "Glaze",
                            "--property", "Tint", "--component", 1, "--value", "1",
                            "--output", self.root / f"new.mdf2.{suffix}", status=2)
                # The .19 MH Rise and .31 RE8 variants are outside the selected profiles.
                for wrong in (19, 21, 23, 31, f"0{suffix}", f"{suffix}.bak", f"{suffix}.stm"):
                    if wrong != suffix:
                        self.invoke("materials", self.source(wrong, fixture()), "--profile", profile,
                                    "--layout", status=1)

    def test_reject_unsupported_records(self):
        def reject(data):
            for profile, (suffix, *_) in PROFILES.items():
                with self.subTest(profile=profile):
                    path = self.source(suffix, data)
                    self.invoke("materials", path, "--profile", profile, "--layout", status=1)

        # Header, both GPBF counts, directory cursors, extensions, overlapping
        # value blocks, aliased components and a nonfinite last component.
        for at, value in ((4, 0x20002), (8, 1), (40, 1), (124, 1), (72, 370), (136, 296),
                          (200, 1), (364, 0x10003), (160, 564), (312, 16), (596, 0xFF800000)):
            with self.subTest(offset=at):
                data = fixture()
                struct.pack_into("<I", data, at, value)
                reject(data)
        data = fixture()
        reject(data[:-1])
        reject(data + bytes(4))
        gap = data[:568] + bytes(4) + data[568:]
        struct.pack_into("<Q", gap, 160, 572)
        reject(gap)


if __name__ == "__main__":
    ModernMaterials.cli = Path(sys.argv.pop(1)).resolve()
    unittest.main()
