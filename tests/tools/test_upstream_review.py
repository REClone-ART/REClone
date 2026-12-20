"""Exercise the audit offline. No user assets or GitHub credentials required."""
import hashlib
import json
from pathlib import Path
import sys
import unittest
from unittest.mock import Mock

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "tools"))
import verify_upstream as audit


class UpstreamReview(unittest.TestCase):
    def test_inventory(self):
        inventory = json.loads(audit.INVENTORY.read_bytes())
        review = inventory["asset_review"]
        sources = json.loads(audit.MANIFEST.read_bytes())
        repos = audit.pins(inventory)
        self.assertEqual(len({name.lower() for name in repos}), 80)
        self.assertEqual(len(repos), review["verified"]["repositories"])
        self.assertTrue(sources.keys() <= repos.keys())
        self.assertTrue(review["source_patterns"].keys() <= repos.keys())
        self.assertEqual(sum(r["paths"] for r in repos.values()), review["verified"]["paths"])
        self.assertEqual(sum(len(s["files"]) for s in sources.values()), review["verified"]["reference_paths"])
        self.assertEqual(len({oid for s in sources.values() for oid in s["files"].values()}),
                         review["verified"]["reference_blobs"])
        for repo in repos.values():
            self.assertRegex(repo["revision"], r"^[0-9a-f]{40}$")
            self.assertRegex(repo["tree_index_sha256"], r"^[0-9a-f]{64}$")
        for alias, name in review["aliases"].items():
            self.assertNotIn(alias, repos)
            self.assertIn(name, repos)

    def test_tree_identity_includes_paths_and_omits_submodules(self):
        pin = {"paths": 1, "tree_index_sha256": hashlib.sha256(b"a\tid\n").hexdigest()}
        row = {"type": "blob", "path": "a", "sha": "id"}
        response = {"truncated": False, "tree": [{"type": "commit"}, {"type": "tree"}, row]}
        self.assertEqual(audit.checked_tree("repo", pin, response), {"a": "id"})
        for bad in (dict(response, truncated=True), dict(response, tree=[row, row]),
                    dict(response, tree=[dict(row, path="moved")])):
            with self.assertRaises(ValueError):
                audit.checked_tree("repo", pin, bad)

    def test_download_once_and_reject_wrong_bytes(self):
        oid = hashlib.sha1(b"blob 3\0abc").hexdigest()
        trees = {"a": {"d/test.py": oid}, "b": {"file.py": oid}}
        globs = {"a": ["*.py", "d/test.py"], "b": ["file.py"]}
        download = Mock(return_value=b"abc")
        result = audit.verify(trees, globs, {}, download)
        self.assertEqual((result["selected_paths"], result["selected_blobs"], result["selected_bytes"]),
                         (2, 1, 3))
        download.assert_called_once()
        with self.assertRaises(ValueError):
            audit.verify(trees, globs, {}, lambda *_: b"abd")
        with self.assertRaises(ValueError):
            audit.select(trees, {"b": ["missing"]})
        with self.assertRaises(ValueError):
            audit.verify(trees, globs, {"b": {"files": {"file.py": "stale"}}}, download)
