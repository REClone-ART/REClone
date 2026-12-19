"""Verify extracted source references offline, including each license."""

import collections
import hashlib
import json
from pathlib import Path
import sys
import tempfile
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "tools"))
import stage_references


class EngineReferences(unittest.TestCase):
    def test_upstream_blobs(self):
        root = Path(__file__).resolve().parents[2] / "third_party/references"
        sources = json.loads((root / "manifest.json").read_bytes())
        by_blob = collections.defaultdict(list)
        self.assertEqual({i["root"] for i in sources.values()}, {p.name for p in root.iterdir() if p.is_dir()})
        for repo, source in sources.items():
            folder = root / source["root"]
            self.assertRegex(source["revision"], r"^[a-f0-9]{40}$")
            notice = "LICENSE.txt" if "shared_license" in source else "LICENSE"
            self.assertIn(notice, source["files"])
            files = {path.relative_to(folder).as_posix() for path in folder.rglob("*") if path.is_file()}
            if "shared_license" in source:
                self.assertIn(repo, {"seifhassine/REasy", "kagenocookie/REasy"})
                self.assertNotIn(notice, files)
                files.add(notice)
            self.assertEqual(files, set(source["files"]), repo)
            for name, blob_id in source["files"].items():
                data = stage_references.source_path(source, name).read_bytes()
                if name != notice:
                    by_blob[blob_id].append((repo, name))
                oid = hashlib.sha1(f"blob {len(data)}\0".encode() + data).hexdigest()
                self.assertEqual(oid, blob_id, name)

        # Upstream ReClass.hpp selects distinct include names for these two games.
        repeated = [set(group) for group in by_blob.values() if len(group) > 1]
        self.assertEqual(repeated, [{
            ("praydog/REFramework", "shared/sdk/ReClass_Internal_MHWILDS.hpp"),
            ("praydog/REFramework", "shared/sdk/ReClass_Internal_RE9.hpp"),
        }])

    def test_complete_library(self):
        sources = json.loads((stage_references.ROOT / "manifest.json").read_bytes())
        library = sources["kagenocookie/RE-Engine-Lib"]
        self.assertEqual(len(library["files"]), 172)
        sln = stage_references.source_path(library, "REE-Lib.sln").read_text(encoding="utf-8-sig")
        projects = [name for name in library["files"] if name.endswith(".csproj")]
        self.assertEqual(len(projects), 3)
        for project in projects:
            self.assertIn(project.replace("/", chr(92)), sln)

    def test_project_and_include_paths(self):
        import re
        from xml.etree import ElementTree

        with tempfile.TemporaryDirectory() as work:
            root = Path(work) / "review"
            sources = json.loads((stage_references.ROOT / "manifest.json").read_bytes())
            expected = sum(len(source["files"]) for source in sources.values())
            self.assertEqual(stage_references.stage(root), expected)
            self.assertEqual((root / "asset_formats/LICENSE.txt").read_bytes(),
                             (stage_references.ROOT.parents[1] / "resources/metadata/LICENSE.txt").read_bytes())
            with self.assertRaises(FileExistsError):
                stage_references.stage(root)
            projects = list(root.rglob("*.csproj"))
            self.assertEqual(len(projects), 10)
            for project in projects:
                for dep in ElementTree.parse(project).iter("ProjectReference"):
                    relative = dep.attrib["Include"].replace(chr(92), "/")
                    self.assertTrue((project.parent / relative).is_file(), (project, relative))

            sdk = root / "runtime_sdk"
            self.assertTrue((sdk / "include/reframework/API.h").is_file())
            roots = (sdk / "include", sdk / "shared", root / "sdk_support/include")
            pattern = re.compile(r'^\s*#\s*include\s*(["<])([^">]+)', re.MULTILINE)
            for folder in (sdk, root / "sdk_support", root / "editor/ContentEditor.App/Shaders"):
                for file in folder.rglob("*"):
                    if not file.is_file():
                        continue
                    for opening, name in pattern.findall(file.read_text(encoding="utf-8-sig")):
                        name = name.replace(chr(92), "/")
                        # System and external package imports are outside these snapshots.
                        if opening == "<" and not name.startswith(("sdk/", "utility/", "reframework/")):
                            continue
                        self.assertTrue(any((base / name).is_file() for base in (file.parent, *roots)),
                                        (file, name))
