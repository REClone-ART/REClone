"""Offline regression checks for the component inventory and its update path."""
import hashlib
import json
from pathlib import Path
import sys
import unittest
from unittest.mock import Mock

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "tools"))
import check_component_sources as audit
from verify_upstream import index_digest


def record(path, oid):
    return {"type": "blob", "path": path, "sha": oid}


def tree(*records):
    return {"truncated": False, "tree": list(records)}


class ComponentSources(unittest.TestCase):
    def setUp(self):
        self.data = b"sample"
        self.oid = hashlib.sha1(b"blob 6\0" + self.data).hexdigest()
        self.pin = {"revision": "a" * 40, "paths": 1,
                    "tree_index_sha256": index_digest({"file": self.oid})}
        self.old = tree(record("file", self.oid))

    def test_inventory(self):
        report = json.loads(audit.REPORT.read_bytes())
        original = audit.pins(json.loads(audit.INVENTORY.read_bytes()))
        current = audit.catalog(report, original)
        self.assertNotEqual(current["maxhorng/sf6-mod-viewer"], original["maxhorng/sf6-mod-viewer"])
        self.assertEqual(current["seifhassine/REasy"], original["seifhassine/REasy"])
        selected = audit.select(report["repositories"], "physics")
        self.assertIn("Dimcirui/RE-GPUC-Editor", selected)
        self.assertIn("seifhassine/REasy", selected)
        self.assertNotIn("Silvris/RingingBloom", selected)
        del report["repositories"]["seifhassine/REasy"]
        with self.assertRaises(ValueError):
            audit.catalog(report, original)

    def test_identical_head_needs_no_tree_fetch(self):
        request = Mock(return_value=[{"sha": self.pin["revision"]}])
        self.assertIsNone(audit.changes("a/b", self.pin, request))
        request.assert_called_once_with("a/b/commits?per_page=1")

    def test_rename_and_new_content(self):
        new = tree(record("renamed", self.oid), record("new", "f" * 40))
        request = Mock(side_effect=[[{"sha": "b" * 40}], self.old, new])
        delta = audit.changes("a/b", self.pin, request)
        self.assertEqual(delta["removed"], ["file"])
        self.assertEqual(delta["new_blob_count"], 1)
        self.assertEqual(set(delta["added_or_changed"]), {"renamed", "new"})

    def test_incomplete_or_replaced_tree(self):
        for old, new in ((self.old, {"truncated": True}), (tree(record("file", "f" * 40)), self.old)):
            with self.assertRaises(ValueError):
                audit.changes("a/b", self.pin, Mock(side_effect=[[{"sha": "b" * 40}], old, new]))

    def test_shared_blob_and_fork_coverage(self):
        entry = {"blob": self.oid, "sha256": hashlib.sha256(self.data).hexdigest()}
        repos = {"a/b": self.pin, "c/d": self.pin}
        report = {"repositories": {repo: {"files": {"file": entry}} for repo in repos},
                  "counts": {"distinct_blobs": 1}}
        fork = report["repositories"]["c/d"]
        fork.update(fork_of="a/b", distinct_blobs_outside_parent=0)
        fetch = Mock(return_value=self.data)
        audit.verify(report, repos, Mock(return_value=self.old), fetch)
        fetch.assert_called_once()
        with self.assertRaises(ValueError):
            audit.verify(report, repos, Mock(return_value=self.old), Mock(return_value=b"changed"))
        fork["distinct_blobs_outside_parent"] = 1
        with self.assertRaises(ValueError):
            audit.verify(report, repos, Mock(return_value=self.old), fetch)
        fork["distinct_blobs_outside_parent"] = 0
        entry["sha256"] = "0" * 64
        with self.assertRaises(ValueError):
            audit.verify(report, repos, Mock(return_value=self.old), fetch)
