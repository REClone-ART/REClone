"""Cross-check record layouts without executing imported source."""

import json
from pathlib import Path
import re
import struct
import unittest


ROOT = Path(__file__).resolve().parents[2]
REFS = ROOT / "third_party/references"
RSZ = REFS / "asset_formats/file_handlers/rsz"
LIB = REFS / "serialization/REE-Lib/RszFile"


def header(source, name):
    text = (RSZ / source).read_text(encoding="utf-8").split("class " + name + ":", 1)[1]
    definition = text.split("class ", 1)[0]
    size = int(re.search(r"SIZE = (\d+)", definition)[1])
    fmt = re.search(r'fmt = "([^"]+)"', definition)[1]
    fields = re.findall(r"self\.(\w+)", definition.split("(self.signature,", 1)[1].split(") =", 1)[0])
    return size, struct.calcsize(fmt), fields


class SerializationReferences(unittest.TestCase):
    def test_scene_counts(self):
        old = header("scn_19/scn_19_structure.py", "Scn19Header")
        new = header("rsz_file.py", "ScnHeader")
        self.assertEqual(old[:2], (64, 64))
        self.assertEqual(new[:2], (64, 64))
        self.assertEqual(old[2][3:5], ["userdata_count", "prefab_count"])
        self.assertEqual(new[2][3:5], ["prefab_count", "userdata_count"])
        self.assertEqual(old[2][5:], new[2][5:])
        reader = (LIB / "ScnFile.cs").read_text(encoding="utf-8-sig")
        branch = reader.split("if (handler.FileVersion > 19)", 1)[1]
        self.assertEqual(re.findall(r"handler.Read\(ref (\w+Count)\)", branch)[:4],
                         ["prefabCount", "userdataCount", "userdataCount", "prefabCount"])

    def test_prefab_and_user_headers(self):
        for file, name, size in (("scn_18/scn_18_structure.py", "Scn18Header", 56),
                                 ("pfb_16/pfb_structure.py", "Pfb16Header", 40),
                                 ("rsz_file.py", "PfbHeader", 56), ("rsz_file.py", "UsrHeader", 48)):
            self.assertEqual(header(file, name)[:2], (size, size))
        reader = (LIB / "PfbFile.cs").read_text(encoding="utf-8-sig")
        for field in ("userdataCount", "userdataInfoOffset"):
            self.assertIn(f"if (handler.FileVersion > 16) handler.Read(ref {field});", reader)

    def test_external_references_are_independent(self):
        profile = ROOT / "resources/format_profiles"
        links = json.loads((profile / "resource-info.json").read_bytes())["resources"]
        sources = json.loads((REFS / "manifest.json").read_bytes())
        for game, repo, path in (
            ("dd2", "kagenocookie/REasy", "resources/data/dumps/rszdd2.json"),
            ("mhrise", "kagenocookie/ReachForGodot", "addons/ReachForGodot/game_config/global/rsz_patches.json"),
            ("mhwilds", "kagenocookie/ReachForGodot", "addons/ReachForGodot/game_config/global/rsz_patches.json"),
        ):
            self.assertIn(path, sources[repo]["files"])
            self.assertIn(f"https://raw.githubusercontent.com/{repo}/refs/heads/master/{path}",
                          links[game]["RszPatchFiles"])
        template = json.loads((profile / "catalog.json").read_bytes())["files"]["dd2/rsz_template.json"]
        fork = sources["kagenocookie/REasy"]["files"]["resources/data/dumps/rszdd2.json"]
        self.assertNotEqual(fork, template["git_blob_sha1"])
