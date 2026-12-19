"""Exercise installed format profiles and optional external RE3 references."""

import argparse
import json
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest


MANIFEST = Path(__file__).resolve().parents[2] / "resources/format_profiles/manifest.json"
PROFILE = ["--profile", "re3-legacy"]


class References(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.directory = Path(temp.name)

    def cli(self, *args, code=0):
        result = subprocess.run([options.cli, *args], text=True, capture_output=True, timeout=30)
        self.assertEqual(result.returncode, code, result.stderr)
        if code in (1, 2):
            self.assertTrue(result.stderr)
            self.assertFalse(result.stdout)
            return
        return json.loads(result.stdout)

    def test_physical_suffixes(self):
        pins = json.loads(MANIFEST.read_bytes())
        suffixes = {f"{ext}.{version}" for ext, version in pins["versions"].items()}
        suffixes.update(pins["qualified_suffixes"])
        for suffix in suffixes:
            (self.directory / ("asset." + suffix)).touch()
        result = self.cli("resource", "list", *PROFILE, "--stm", self.directory)
        self.assertEqual(result["entry_count"], 103)
        self.assertEqual({row["profile_suffix"] for row in result["entries"]}, suffixes)

    def test_bad_arguments(self):
        self.cli("reference", "inspect", self.directory, "--profile", "re3-rt", code=2)
        self.cli("reference", "inspect", self.directory, *PROFILE, "--lookup", code=2)

    def test_missing_and_untrusted_files(self):
        self.cli("reference", "inspect", self.directory, *PROFILE, code=1)
        folder = self.directory / "re3"
        folder.mkdir()
        (self.directory / "manifest.json").write_text("{}")
        (folder / "efx_structs.json").write_bytes(b" " * 257123)
        self.cli("reference", "inspect", self.directory, *PROFILE, code=1)

    def test_packaged_profiles(self):
        pins = json.loads((MANIFEST.parent / "catalog.json").read_bytes())
        self.assertEqual(self.cli("reference", "verify", "--bundled")["verified_files"], 75)
        games = self.cli("resource", "formats")["games"]
        for game in games:
            with self.subTest(game=game):
                data = self.cli("reference", "inspect", "--bundled", "--game", game,
                                "--lookup", "mesh")
                names = ["global/file_extensions.json"] + [
                    name for name in pins["files"] if name.startswith(game + "/")]
                self.assertEqual(data["game"], game)
                self.assertCountEqual(data["verified_files"], names)
                self.assertEqual(data["patches_applied"], 0)
                self.assertIn("global_extensions", data["matches"])
                self.assertEqual("extensions" in data["matches"], game + "/file_extensions.json" in names)
                if game in ("dd2", "sf6"):
                    self.assertEqual(data["counts"]["schema_ids"], 175562 if game == "dd2" else 214902)
                if game in ("mhsto3", "oni2"):
                    self.assertEqual(len(names), 1)
        for game in ("re2-legacy", "../re2", "RE3", "missing"):
            self.cli("reference", "inspect", "--bundled", "--game", game, code=2)
        self.cli("reference", "verify", self.directory, code=1)

    def test_effect_tables_remain_separate(self):
        data = self.cli("reference", "inspect", "--bundled", "--game", "mhrise",
                        "--lookup", "FixRandomGenerator")
        self.assertEqual(data["counts"]["effect_attributes"], 161)
        self.assertEqual(data["counts"]["base_effect_attributes"], 182)
        for label in ("effect_attributes", "base_effect_attributes"):
            self.assertEqual(data["matches"][label]["TypeID"], 1)

    def test_reject_modified_global_table(self):
        folder = self.directory / "global"
        folder.mkdir()
        data = (MANIFEST.parent / "global/file_extensions.json").read_bytes()
        (folder / "file_extensions.json").write_bytes(data[:-1] + b"!")
        (self.directory / "catalog.json").write_bytes(b"{}")
        self.cli("reference", "inspect", self.directory, "--game", "oni2", code=1)

    def test_reference_lookup(self):
        args = ["reference", "inspect", options.root or "--bundled", *PROFILE]
        doc = self.cli(*args)
        self.assertEqual(doc["counts"], dict(
            auto_detected_properties=4, effect_attributes=146, effect_enums=12,
            effect_structs=33, enums=3069, extensions=81, field_patches=1124,
            patch_classes=222, prefab_classes=5, prefab_properties=6, subclass_lists=1577))
        self.assertEqual(doc["patches_applied"], 0)
        self.assertEqual(doc["revision"], json.loads(MANIFEST.read_bytes())["revision"])

        def lookup(name):
            return self.cli(*args, "--lookup", name)["matches"]

        self.assertEqual(lookup("mot")["extensions"]["Version"], 78)
        self.assertEqual(lookup("JsonParser.Phase")["enums"]["BackingType"], "System.Int32")
        self.assertIn("JsonParser.Array", lookup("JsonParser.Value")["subclass_lists"])
        self.assertEqual(lookup("FixRandomGenerator")["effect_attributes"]["TypeID"], 1)
        self.assertEqual(lookup("via.Transform")["patch_classes"]["FieldPatches"][0],
                         {"Name": "v0", "ReplaceName": "LocalPosition"})
        self.assertEqual(lookup("offline.FlashLight")["prefab_classes"]["IESLightRef"],
                         {"PropertyId": 458760})
        self.assertTrue(lookup("offline.gimmick.option.MovieSettings.Param")
                        ["prefab_classes"]["MovieObject"]["AutoDetected"])
        self.assertEqual(self.cli(*args, "--lookup", "via.transform", code=3)["matches"], {})

    def test_verify_every_file_before_returning_a_match(self):
        folder = self.directory / "re3"
        folder.mkdir()
        for name in json.loads(MANIFEST.read_bytes())["files"]:
            root = options.root or options.cli.resolve().parent / "resources/format_profiles"
            shutil.copyfile(root / "re3" / name, folder / name)
        path = folder / "rsz_patch.json"
        path.write_bytes(b"!" + path.read_bytes()[1:])
        self.cli("reference", "inspect", self.directory, *PROFILE, "--lookup", "mot", code=1)


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--cli", required=True, type=Path)
    parser.add_argument("--root", type=Path)
    options = parser.parse_args()
    unittest.main(argv=[__file__])
