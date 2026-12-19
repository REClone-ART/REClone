"""Compare pinned source declarations without importing code or executing templates."""

import json
from pathlib import Path
import re
import struct
import unittest


ROOT = Path(__file__).resolve().parents[2]
REFS = ROOT / "third_party/references"
HANDLERS = REFS / "asset_formats/file_handlers"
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

    def test_mesh_header_prefix(self):
        reader = (HANDLERS / "mesh/mesh_file.py").read_text(encoding="utf-8")
        lib = (LIB / "MeshFile.cs").read_text(encoding="utf-8-sig")
        # Skip helper methods that read optional fields in other header layouts.
        reader = reader.split("class Header:", 1)[1].split("    def read(", 1)[1]
        fields = re.findall(r"self\.(\w+) = (?:native_mesh_version\()?h\.read_uint32\(\)", reader)
        native = re.findall(r"action\.Do\(ref (\w+)\)", lib)
        self.assertEqual(fields[:4], ["magic", "version", "file_size", "lod_hash"])
        self.assertEqual([name.replace("_", "") for name in fields[:4]],
                         [name.lower() for name in native[:4]])
        self.assertIn("mesh_profile_for_versions(self.version, file_version)", reader)

    def test_legacy_texture_counts(self):
        reader = (HANDLERS / "tex/tex_file.py").read_text(encoding="utf-8")
        lib = (LIB / "TexFile.cs").read_text(encoding="utf-8-sig")
        self.assertIn('struct.unpack_from("<IihhhBBiiIi", data, 0)', reader)
        self.assertEqual(struct.calcsize("<IihhhBBiiIi"), 32)
        self.assertIn("mips_at, mip_count, image_count = 32, count_a, count_b", reader)
        self.assertRegex(lib, r"action\.Do\(ref mipCount\);\s*action\.Do\(ref imageCount\);")

    def test_tex_legacy_branch_and_dxgi_ids(self):
        tex = template("TEX")
        reader = (LIB / "TexFile.cs").read_text(encoding="utf-8-sig")
        version = VERSIONS["tex"]
        self.assertIn(f'"RE3", new ({version}, TexSerializerVersion.Legacy', reader)
        self.assertIn(f"version != {version}", tex)
        source = (HANDLERS / "tex/dxgi.py").read_text(encoding="utf-8")
        ids = dict(re.findall(r"^DXGI_FORMAT_(\w+) = (\d+)$", source, re.MULTILINE))
        enum = dict(re.findall(r"^(\w+) = (\d+),?", tex, re.MULTILINE))
        self.assertEqual(len(ids), 47)
        for name, value in ids.items():
            self.assertEqual(enum[name], value, name)

    def test_mdf_property_offset_precedes_count(self):
        # Both readers split the last four bytes. The template uses one count.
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
        reasy = (HANDLERS / "mdf/mdf_file.py").read_text(encoding="utf-8")
        self.assertRegex(reasy, rf"elif version >= {version}:\s*"
                                r"\(name_off, self.hash, self.ascii_hash, self.param_rel_offset,\s*"
                                r"self.component_count, self.component_locked\) = h.read\('<qIIihh'\)")
        self.assertEqual(struct.calcsize("<qIIihh"), 24)
