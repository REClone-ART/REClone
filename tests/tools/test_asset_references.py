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
    def test_scene_resource_lookup_references(self):
        helper = (HANDLERS.parent / "utils/resource_file_utils.py").read_text(encoding="utf-8")
        for path, symbols in [
            ("motion/scene_poser.py", {"resource_key"}),
            ("mesh/scene_lit.py", {"PrefetchedFiles", "held_folder_lookups"}),
        ]:
            with self.subTest(path=path):
                source = (HANDLERS / path).read_text(encoding="utf-8")
                imports = re.search(r"from utils\.resource_file_utils import ([^\n]+)", source)
                self.assertIsNotNone(imports)
                self.assertEqual({name.strip() for name in imports[1].split(",")}, symbols)
                for name in symbols:
                    self.assertRegex(helper, rf"(?m)^(?:class|def) {name}\(")

    def test_gdeflate_tile_header_agreement(self):
        # Compare declarations without importing the Python wrapper or loading a DLL.
        managed = REFS / "compression/GDeflateNet"
        wrapper = (HANDLERS / "tex/gdeflate.py").read_text(encoding="utf-8")
        header = (managed / "TileStreamHeader.cs").read_text(encoding="utf-8-sig")
        codec = (managed / "GDeflate.cs").read_text(encoding="utf-8-sig")
        ids = (managed / "TileStreamCompressor.cs").read_text(encoding="utf-8-sig")
        self.assertIn("GDeflate = 4", ids)
        self.assertIn("0xFF ^ (byte) value", header)
        self.assertIn("_GDEFLATE_ID = 4", wrapper)
        self.assertIn("GDEFLATE_MAGIC = 0xFB04", wrapper)
        self.assertIn("TileSize = 0x10000", codec)
        self.assertIn("_TILE_SIZE = 0x10000", wrapper)
        self.assertIn("(Flags >> 2) & 0x3FFFFU", header)
        self.assertIn("(flags >> 2) & 0x3FFFF", wrapper)
        self.assertIn("Pack = 1, Size = 8", header)
        self.assertIn("int.from_bytes(view[2:4], \"little\")", wrapper)
        self.assertIn("int.from_bytes(view[4:8], \"little\")", wrapper)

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

    def test_mesh_registry_dependencies(self):
        profiles = HANDLERS / "mesh/profiles"
        registry = (profiles / "__init__.py").read_text(encoding="utf-8")
        modules = set(re.findall(r"^from \.(\w+) import", registry, re.MULTILINE))
        self.assertEqual({p.stem for p in profiles.glob("*.py")}, modules | {"__init__"})
        for module in modules:
            source = (profiles / f"{module}.py").read_text(encoding="utf-8")
            for dependency in re.findall(r"^from \.(\w+) import", source, re.MULTILINE):
                self.assertIn(dependency, modules, module)
        self.assertIn("def game_key(", (HANDLERS.parent / "utils/game_keys.py").read_text(encoding="utf-8"))
        models = (HANDLERS / "mesh/models.py").read_text(encoding="utf-8")
        magic = re.search(r"MESH_MAGIC = (0x[0-9A-F]+)", models)
        self.assertEqual(struct.pack("<I", int(magic[1], 16)), b"MESH")

    def test_shared_mesh_versions(self):
        profiles = HANDLERS / "mesh/profiles"

        def source(module):
            return (profiles / f"{module}.py").read_text(encoding="utf-8")

        lib = (LIB / "MeshFile.cs").read_text(encoding="utf-8-sig")
        entries = re.findall(r'\{\s*"([^"]+)",\s*new\s*\((\d+),\s*(\d+),', lib)
        pairs = {game: (int(header), int(suffix)) for game, header, suffix in entries}
        for game in ("RE2", "RE3", "DMC5"):
            profile = source(game.lower() + "_profile")
            self.assertIn(str(pairs[game]), profile)
            self.assertIn("header_trailing_padding = 8", profile)
        shared = source("re3_resistance_profile")
        self.assertIn(str(pairs["RE3"]), source("resistance_profile"))
        self.assertIn(str(pairs["RE3"]), shared)
        self.assertIn("primary_version_pairs = version_pairs", shared)
        self.assertIn("read_only_version_pairs = frozenset({(21011200, 1902042334)})", shared)
        self.assertIn("_PRIMARY_PAIR_PROFILES.get(pair)", source("base"))

    def test_texture_profile_layouts(self):
        profiles = (HANDLERS / "tex/profiles.py").read_text(encoding="utf-8")
        self.assertIn('TexCookProfile(10, LAYOUT_LEGACY, ("RE2",), type_field_used=False)', profiles)
        self.assertIn(f'TexCookProfile({VERSIONS["tex"]}, LAYOUT_LEGACY, ("RE3", "REResistance")',
                      profiles)
        self.assertIn('TexCookProfile(34, LAYOUT_INLINE, ("RE2RT", "RE3RT")', profiles)
        flags = (HANDLERS / "tex/flags.py").read_text(encoding="utf-8")
        self.assertIn("class TexFlags", flags)
        self.assertIn("tex_profile(version)", flags)

    def test_static_mesh_material_indirection(self):
        # The two string tables can be ordered differently from the draw slots.
        lib = (LIB / "MeshFile.cs").read_text(encoding="utf-8-sig")
        mesh = (HANDLERS / "mesh/mesh_file.py").read_text(encoding="utf-8")
        self.assertIn("MaterialNames.Add(strings[idx])", lib)
        self.assertIn("self.names[idx] for idx in self.material_indices", mesh)
        self.assertIn("return (count + 1) & ~1", mesh)
        rules = (HANDLERS / "mesh/canonical_contract.py").read_text(encoding="utf-8")
        self.assertIn("sum(int(submesh.allocated_index_count)", rules)
        self.assertIn("sum(int(submesh.vert_count)", rules)

    def test_re2_material_records(self):
        lib = (LIB / "MdfFile.cs").read_text(encoding="utf-8-sig")
        reader = (HANDLERS / "mdf/mdf_file.py").read_text(encoding="utf-8")
        layout = (HANDLERS / "mdf/material_layout.py").read_text(encoding="utf-8")
        self.assertIn("header_size = 32 if version >= 13 else 24", reader)
        self.assertIn("len(set(names)) != len(names)", layout)
        # Both locate the relative offset at byte 20. REE-Lib skips the
        # upper half of the preceding word, so only small counts are proven.
        self.assertRegex(lib, r"handler.Read\(ref componentCount\);\s*handler.Skip\(2\);\s*"
                              r"handler.Read\(ref paramRelOffset\);")
        self.assertRegex(reader, r"self.component_count,\s*self.param_rel_offset\) = h.read\('<qIIii'\)")
        self.assertEqual(struct.calcsize("<qIIii"), 24)
