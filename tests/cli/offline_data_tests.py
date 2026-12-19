"""Exercise the installed-style executable from a clean working directory."""
import argparse
import json
from pathlib import Path
import shutil
import struct
import subprocess
import tempfile
import unittest

from rank_field_tests import control
from resource_tests import pak
from scene_inspector_tests import scene


class Offline(unittest.TestCase):
    def setUp(self):
        work = tempfile.TemporaryDirectory()
        self.addCleanup(work.cleanup)
        self.root = Path(work.name)

    def invoke(self, *args, code=0):
        proc = subprocess.run([cli, *args], cwd=self.root, capture_output=True, timeout=100)
        self.assertEqual(proc.returncode, code, proc.stderr[:500])
        if code in (1, 2):
            self.assertFalse(proc.stdout)
            self.assertTrue(proc.stderr)
            return proc.stderr
        self.assertFalse(proc.stderr)
        return json.loads(proc.stdout)

    def inspect(self, game, *options, code=0):
        return self.invoke("metadata", "inspect", "--game", game, *options, code=code)

    def test_scoped_metadata(self):
        name = "offline.OptionManager.GraphicsPresetType"
        report = self.inspect("RE3", "--class", "via.render.ToneMapping", "--enum", name)
        self.assertEqual(report["schema"]["status"], "exact")
        self.assertEqual(report["schema"]["class_count"], 81952)
        self.assertEqual(report["name_count"], 40405)
        self.assertEqual(report["enum_count"], 3350)
        self.assertEqual(report["enum"]["values"][0], {"name": "Default", "value": 0})
        self.assertEqual([f["ordinal"] for f in report["class"]["fields"]
                          if f["name"] == "EchoPrevRate"], [20, 24])
        hints = report["scene"]
        self.assertEqual(hints["spawner_count"], 13)
        self.assertEqual(sum(v is not None for v in hints["labels"].values()), 29)
        self.assertEqual(hints["labels"]["folder startup"], "Standby")
        self.assertEqual(hints["roles"]["folder startup"], {"owner": "via.Folder", "ordinal": 4})
        self.assertEqual(len(hints["defaults"]), 8)
        self.assertEqual([h["value"] for h in hints["defaults"] if h["owner"] == "via.Transform"],
                         [[0, 0, 0, 1], [1, 1, 1]])
        self.assertEqual(report["wrinkle"]["resource_version"], 1905100741)

    def test_shallow_spawner_inheritance(self):
        record = self.inspect("RE3", "--class", "offline.enemy.em0100.Em0100Param")
        rule = record["scene"]["spawner"]
        self.assertEqual(rule["like"], "offline.enemy.em0000.Em0000Param")
        self.assertIn("montages", rule)

    def test_game_isolation(self):
        for game, count in (("RE2", 56763), ("RE2RT", 80239), ("RE3RT", 88437), ("DMC5", 62970)):
            with self.subTest(game=game):
                r = self.inspect(game)
                self.assertEqual(r["schema"]["status"], "alternate")
                self.assertEqual(r["schema"]["class_count"], count)
                self.assertNotEqual(r["schema"]["sha256"], r["schema"]["upstream_sha256"])
                self.assertGreater(r["enum_count"], 0)
                if game == "DMC5":
                    self.assertIsNone(r["wrinkle"])
                else:
                    self.assertEqual(r["wrinkle"]["game"], game)
                    if game.endswith("RT"):
                        self.assertEqual(r["wrinkle"]["resource_version"], 2109101635)
                        self.assertEqual(r["wrinkle"]["target"], 3)
        report = self.inspect("RE7RT", "--class", "via.Transform")
        self.assertEqual(report["schema"]["class_count"], 79447)
        self.assertEqual(report["schema"]["status"], "alternate")
        self.assertEqual(report["name_profile"], "re7-rt")
        self.assertEqual(report["wrinkle"]["resource_version"], 220128762)
        self.inspect("RE7RT", "--enum", "missing", code=1)
        self.inspect("RE3", "--game", "RE3RT", code=2)
        self.inspect("../RE3", code=2)

    def test_untrusted_files(self):
        data = cli.parent / "resources/metadata"
        wr = self.root / "wrinkle"
        wr.mkdir()
        target = wr / "re3rt.2109101635.json"
        shutil.copyfile(data / "wrinkle/re2rt.2109101635.json", target)
        (self.root / "manifest.json").write_text("{}")
        self.assertIn(b"SHA-256", self.inspect("RE3RT", "--root", self.root, code=1))
        target.write_bytes(b"{}")
        self.assertIn(b"SHA-256", self.inspect("RE3RT", "--root", self.root, code=1))
        target.unlink()
        self.inspect("RE3RT", "--root", self.root, code=1)
        (self.root / "schemas").mkdir()
        (self.root / "schemas/rszdmc5.json").write_bytes(b"{}")
        self.assertIn(b"SHA-256", self.inspect("DMC5", "--root", self.root, code=1))

    def test_scene_gate(self):
        path = self.root / "example.scn.20"
        args = ["scene", "inspect", path, "--profile", "re3-legacy", "--bundled"]
        self.invoke(*args, "--catalog", self.root, code=2)
        shared = bytearray(scene())
        for i in range(1, 8):
            struct.pack_into("<II", shared, 0x97e + 80 + 8*i, 0x1000A459, 0x037E3FCB)
        for data, status in ((scene(), "non-rt-candidate"), (scene(variant="rt"), "rt-only"),
                             (shared, "ambiguous")):
            path.write_bytes(data)
            report = self.invoke(*args, code=0 if status == "non-rt-candidate" else 3)
            self.assertEqual(report["catalog"]["status"], status)
            self.assertTrue(report["catalog"]["snapshots"][1]["alternate"])
            self.assertFalse(report["rsz"]["fields_decoded"])
            self.assertEqual(path.read_bytes(), data)
            self.assertEqual("reasy_name" in report["rsz"]["instances"][3],
                             status == "non-rt-candidate")

    def test_archive(self):
        path = self.root / "example.pak"
        key = "natives/stm/escape/scene/location/clocktower/aimap.scn.20"
        data = scene()
        path.write_bytes(pak((0xB259191E8C56006E, 0, data, len(data))))
        opts = ["--pak", path, "--profile", "re3-legacy", "--bundled-names"]
        listing = self.invoke("resource", "list", *opts)
        self.assertEqual(listing["entries"][0]["name_candidates"], [key])
        self.invoke("resource", "list", *opts, "--names", path, code=2)
        self.invoke("resource", "list", *opts, "--bundled", code=2)
        inspected = self.invoke("resource", "inspect", key, *opts, "--scene", "--bundled")
        self.assertEqual(inspected["inspection"]["rsz"]["instances"][3]["reasy_name"], "via.Transform")

    def test_format_versions(self):
        root = Path(__file__).resolve().parents[2] / "resources/format_profiles"
        tables = json.loads((root / "global/file_extensions.json").read_bytes())
        summary = self.invoke("resource", "formats")["games"]
        self.assertEqual(summary.keys(), tables.keys())
        for game, table in tables.items():
            local = root / game / "file_extensions.json"
            source = json.loads(local.read_bytes()) if local.exists() else {}
            expected = {}
            for ext, v in table["Versions"].items():
                peer = source.get("Versions", {}).get(ext)
                info = table["Info"][ext].get("Version")
                detail = source.get("Info", {}).get(ext, {}).get("Version")
                valid = v > 0 and v == info and (peer is None or v == peer == detail)
                expected[ext] = {"candidate": v if valid else None, "global": v,
                                 "global_info": info, "individual": peer, "individual_info": detail}
            data = self.invoke("resource", "formats", "--game", game)
            self.assertEqual(data["game"], game)
            self.assertEqual(data["extensions"], expected)
            count = sum(item["candidate"] is not None for item in expected.values())
            self.assertEqual(summary[game], {"candidates": count, "unresolved": len(expected) - count})
        for args in (("--game",), ("--game", "RE2"), ("--game", "unknown"), ("--profile", "re2")):
            self.invoke("resource", "formats", *args, code=2)

    def test_ekey_profiles(self):
        profiles = self.invoke("resource", "profiles")
        self.assertEqual(profiles["repository"], "Ekey/REE.PAK.Tool")
        # Independent UTF-16LE Murmur3 vectors. The RE3 legacy name is absent
        # from the older REasy list. Several releases share an identical key.
        cases = [
            ("re2z-rt", 0x07F4801B5BC7293F, "natives/stm/vfx/collision.fxct.4"),
            ("re2-rt", 0xD40E251BD4B24E8C, "natives/stm/gen/psopatch.psop.1"),
            ("re2-legacy", 0x494B52C7548D2A3F, "natives/x64/vfx/collision.fxct.1"),
            ("re3z-rt", 0xD40E251BD4B24E8C, "natives/stm/gen/psopatch.psop.1"),
            ("re3-rt", 0xD40E251BD4B24E8C, "natives/stm/gen/psopatch.psop.1"),
            ("re3-legacy", 0xFD12BC89FD18956A, "natives/stm/escape/ui/ui0600/tex/ui0601_00_02.uvs.7"),
            ("re7-rt", 0xD40E251BD4B24E8C, "natives/stm/gen/psopatch.psop.1"),
            ("re7-legacy", 0x9BC30F99ACF85FC6, "natives/x64/ui/config.gcf.12"),
        ]
        shipped = [k for k, v in profiles["profiles"].items()
                   if not profiles["files"][v["list"]].get("optional")]
        self.assertCountEqual(shipped, [c[0] for c in cases])
        self.assertEqual(profiles["profiles"]["dmc5"]["root"], "x64")
        self.assertEqual(profiles["profiles"]["re4"]["count"], 167618)
        self.assertEqual(len(profiles["profiles"]), 25)
        path = self.root / "example.pak"
        for profile, key, name in cases:
            with self.subTest(profile=profile):
                path.write_bytes(pak((key, 0, b"example", 7)))
                args = ["--profile", profile, "--pak", path, "--bundled-names"]
                report = self.invoke("resource", "inspect", name[12:].upper(), *args)
                spec = profiles["profiles"][profile]
                self.assertEqual(report["name_list"], spec["list"])
                self.assertEqual(report["unmatched_names"], spec["count"] - 1)
                self.assertEqual(report["duplicate_names"], 0)
                self.assertEqual(report["entry"]["name_candidates"], [name])
                self.assertEqual(report["match"]["key"], name)
                self.assertEqual("profile_suffix" in report["match"], profile == "re3-legacy")

    def test_native_root_and_decoder_isolation(self):
        (self.root / "Example.user.2").write_bytes(b"not a RE3 user file")
        args = ["--profile", "re7-legacy", "--x64", self.root]
        result = self.invoke("resource", "inspect", "example.user.2", *args)
        self.assertEqual(result["entry"]["key"], "natives/x64/example.user.2")
        self.assertEqual(result["mounts"][0]["source"], "x64")
        self.assertNotIn("inspection", result)
        self.invoke("resource", "inspect", "natives/stm/example.user.2", *args, code=2)
        self.invoke("resource", "inspect", "../secret", *args, code=2)
        self.invoke("resource", "deps", "example.user.2", *args, code=2)
        self.invoke("resource", "list", "--profile", "re2-legacy", "--stm", self.root, code=2)
        self.invoke("resource", "list", "--profile", "re3-legacy", "--x64", self.root, code=2)
        self.invoke("resource", "inspect", "item.scn.20", "--profile", "re3-rt",
                    "--stm", self.root, "--scene", code=2)

    def test_rank(self):
        path = self.root / "example.user.2"
        data, _ = control()
        path.write_bytes(data)
        args = ["user", "inspect", path, "--profile", "re3-legacy", "--bundled-rank", "--json"]
        report = self.invoke(*args)
        self.assertEqual([r["value"] for r in report["trace"]["rows"] if r["name"] == "RankLimit"], [19])
        self.assertEqual(path.read_bytes(), data)
        self.invoke(*args, "--rank-fields", path, code=2)


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--cli", type=Path, required=True)
    cli = parser.parse_args().cli.resolve()
    unittest.main(argv=[__file__], verbosity=2)
