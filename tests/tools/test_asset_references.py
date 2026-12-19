"""Compare pinned source declarations without importing code or executing templates."""

import json
from pathlib import Path
import re
import unittest


ROOT = Path(__file__).resolve().parents[2]
REFS = ROOT / "third_party/references"
LIB = REFS / "serialization/REE-Lib/OtherFiles"
VERSIONS = json.loads((ROOT / "resources/format_profiles/re3/file_extensions.json").read_bytes())["Versions"]


def template(kind):
    return (REFS / "binary_layouts" / f"RE_Engine_{kind}.bt").read_text(encoding="utf-8-sig")


class AssetReferences(unittest.TestCase):
    def test_mesh_internal_version_is_shared(self):
        source = (LIB / "MeshFile.cs").read_text(encoding="utf-8-sig")
        entries = re.findall(r'\{\s*"([^"]+)",\s*new\s*\((\d+),\s*(\d+),', source)
        rows = {game: (int(header), int(suffix)) for game, header, suffix in entries}
        self.assertEqual(rows["RE3"], (386270720, VERSIONS["mesh"]))
        games = ("RE3", "RE2", "DMC5")
        self.assertEqual({rows[g][0] for g in games}, {386270720})
        self.assertEqual(len({rows[g][1] for g in games}), 3)
        # The template accepts both numbers. It cannot identify a retail build.
        for value in rows["RE3"]:
            self.assertIn(f"Header.version == {value}", template("MESH"))

    def test_tex_legacy_branch_and_dxgi_ids(self):
        tex = template("TEX")
        reader = (LIB / "TexFile.cs").read_text(encoding="utf-8-sig")
        version = VERSIONS["tex"]
        self.assertIn(f'"RE3", new ({version}, TexSerializerVersion.Legacy', reader)
        self.assertIn(f"version != {version}", tex)
        source = (REFS / "texture_formats/file_handlers/tex/dxgi.py").read_text(encoding="utf-8")
        ids = dict(re.findall(r"^DXGI_FORMAT_(\w+) = (\d+)$", source, re.MULTILINE))
        enum = dict(re.findall(r"^(\w+) = (\d+),?", tex, re.MULTILINE))
        self.assertEqual(len(ids), 47)
        for name, value in ids.items():
            self.assertEqual(enum[name], value, name)

    def test_mdf_property_offset_precedes_count(self):
        # Both references agree on the offset position. They model the final
        # four bytes differently, so preserve that disagreement explicitly.
        version = VERSIONS["mdf2"]
        mdf = template("MDF")
        reader = (LIB / "MdfFile.cs").read_text(encoding="utf-8-sig")
        self.assertRegex(mdf, rf"(?s)if \(numVersion >= {version}\)\s*\{{\s*"
                              r"uint32 propOffs [^;]+;\s*uint32 numParams ")
        self.assertRegex(reader, rf"if \(handler.FileVersion >= {version}\)\s*\{{\s*"
                                 r"handler.Read\(ref paramRelOffset\);\s*"
                                 r"handler.Read\(ref componentCount\);[^{}]*handler.Read\(ref extraValue\);")
        self.assertIn("public short componentCount;", reader)
        self.assertIn("public short extraValue;", reader)
