"""Verify extracted source references offline, including each license."""

import hashlib
import json
from pathlib import Path
import unittest


class EngineReferences(unittest.TestCase):
    def test_upstream_blobs(self):
        root = Path(__file__).resolve().parents[2] / "third_party/references"
        sources = json.loads((root / "manifest.json").read_bytes())
        for repo, source in sources.items():
            folder = root / source["root"]
            self.assertRegex(source["revision"], r"^[a-f0-9]{40}$")
            self.assertIn("LICENSE", source["files"])
            files = {path.relative_to(folder).as_posix() for path in folder.rglob("*") if path.is_file()}
            self.assertEqual(files, set(source["files"]))
            for name, blob_id in source["files"].items():
                data = (folder / name).read_bytes()
                oid = hashlib.sha1(f"blob {len(data)}\0".encode() + data).hexdigest()
                self.assertEqual(oid, blob_id, name)

    def test_project_and_include_paths(self):
        import re
        import sys
        import tempfile
        from xml.etree import ElementTree

        sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "tools"))
        import stage_references

        with tempfile.TemporaryDirectory() as work:
            root = Path(work) / "review"
            self.assertEqual(stage_references.stage(root), 782)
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
