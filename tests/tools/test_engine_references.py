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
            folder = root / repo.split("/")[1]
            self.assertRegex(source["revision"], r"^[a-f0-9]{40}$")
            self.assertIn("LICENSE", source["files"])
            files = {path.relative_to(folder).as_posix() for path in folder.rglob("*") if path.is_file()}
            self.assertEqual(files, set(source["files"]))
            for name, blob_id in source["files"].items():
                data = (folder / name).read_bytes()
                oid = hashlib.sha1(f"blob {len(data)}\0".encode() + data).hexdigest()
                self.assertEqual(oid, blob_id, name)
