"""Exercise the local installer without network or game files."""

import io
import json
from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "tools"))
import install_path_lists as lists


class PathLists(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name)
        self.catalog = json.loads(lists.CATALOG.read_bytes())
        self.source = lists.CATALOG.parent / "path_lists"
        self.key = self.catalog["profiles"]["re3-legacy"]["list"]
        self.target = self.root / self.key
        self.target.parent.mkdir()

    def install(self):
        return lists.install(self.catalog, "re3-legacy", self.root, self.source)

    def test_offline_install_is_repeatable_and_refuses_overwrite(self):
        self.assertEqual(self.install(), "installed")
        self.assertEqual(self.install(), "verified")
        self.target.write_bytes(b"personal copy")
        with self.assertRaises(ValueError):
            self.install()
        self.assertEqual(self.target.read_bytes(), b"personal copy")

    def test_identity_checks_before_publication(self):
        pin = self.catalog["files"][self.key]
        for field in ("git_blob", "sha256", "bytes"):
            with self.subTest(field=field), patch.dict(pin, {field: 1}):
                with self.assertRaises(ValueError):
                    self.install()
                self.assertFalse(self.target.exists())

    def test_download_is_pinned_and_rejects_bad_content(self):
        with patch.object(lists, "urlopen", return_value=io.BytesIO(b"wrong")) as fetch:
            with self.assertRaises(ValueError):
                lists.install(self.catalog, "re3-legacy", self.root, None)
        self.assertIn(self.catalog["revision"] + "/Projects/RE3_STM_Release.list", fetch.call_args.args[0])
        self.assertFalse(self.target.exists())

    def test_no_traversal(self):
        self.catalog["profiles"]["re3-legacy"]["list"] = "../escape.list"
        with self.assertRaises(ValueError):
            self.install()
