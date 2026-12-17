import io
import json
import sys
import tempfile
import unittest
from contextlib import redirect_stdout
from pathlib import Path
from unittest.mock import patch

TOOLS = Path(__file__).resolve().parents[2] / "tools" / "rsz"
sys.path.insert(0, str(TOOLS))

import download_schemas as download
import metadata_catalog as catalog


class LocalCatalogTests(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name)
        self.folder = self.root / "RE RSZ FILES"
        self.folder.mkdir()
        self.cache = self.root / "cache"
        self.path = self.folder / "renamed.TXT"
        self.field = {"name": "a", "type": "Data", "align": 1, "size": 1, "array": False}
        self.data = json.dumps({
            "a": {"name": "Test", "crc": "1", "fields": [self.field]},
        }).encode()
        self.path.write_bytes(self.data)
        self.pins = {}
        for data, fmt, target in (
            (self.data, "reasy_json", "reasy/schemas/same.json"),
            (self.data + b"\n", "re_rsz_json", "schemas/same.json"),
        ):
            hashes = download.calculate_hashes(data)
            entry = dict(id="same", profile="unspecified", validation_status="validated", **hashes)
            source = dict(repository="test/repo", revision="a" * 40, metadata_format=fmt)
            self.pins[hashes["sha256"]] = (entry, source, Path(target))

    def test_pins_disjoint(self):
        pins = catalog.load_pins()
        self.assertEqual(len(pins), 30)
        self.assertEqual(sum(s["metadata_format"] == "reasy_json"
                             for _, s, _ in pins.values()), 22)
        with self.assertRaisesRegex(ValueError, "Ambiguous"):
            catalog.load_pins([catalog.MANIFESTS[0]] * 2)

    def test_content_wins_and_cache_stays_separate(self):
        (self.folder / "same.json").write_bytes(self.data + b"\n")
        (self.folder / "sub").mkdir()
        (self.folder / "sub" / "dup.json").write_bytes(self.data)
        (self.folder / "unknown.json").write_bytes(self.data + b" ")
        (self.folder / "ignore.rar").write_bytes(self.data)
        found, skipped = catalog.discover([self.folder], self.pins)
        self.assertEqual(len(found), 2)
        self.assertEqual(len(skipped), 1)
        self.assertEqual(skipped[0]["reason"], "unrecognized")
        self.assertEqual(sum(len(s["duplicates"]) for s in found.values()), 1)
        catalog.install(found, self.pins, self.cache)
        catalog.install(found, self.pins, self.cache)
        self.assertEqual((self.cache / "schemas/same.json").read_bytes(), self.data + b"\n")
        self.assertEqual((self.cache / "reasy/schemas/same.json").read_bytes(), self.data)
        self.assertEqual(self.path.read_bytes(), self.data)

    def test_no_overwrite_or_stale_copy(self):
        found, _ = catalog.discover([self.folder], self.pins)
        self.path.write_bytes(b"changed")
        with self.assertRaises(ValueError):
            catalog.install(found, self.pins, self.cache)
        self.path.write_bytes(self.data)
        conflict = self.cache / "reasy/schemas/same.json"
        conflict.parent.mkdir(parents=True)
        conflict.write_bytes(b"other version")
        with self.assertRaises(ValueError):
            catalog.install(found, self.pins, self.cache)
        self.assertEqual(conflict.read_bytes(), b"other version")

    def test_incomplete_requirement_blocks_install(self):
        with patch.object(catalog, "load_pins", return_value=self.pins), \
                patch.object(download, "urlopen", side_effect=AssertionError), \
                redirect_stdout(io.StringIO()) as output:
            args = [str(self.folder), "--install", str(self.cache), "--require"]
            self.assertEqual(catalog.main(args + ["all"]), 1)
            self.assertFalse(self.cache.exists())
            self.assertEqual(json.loads(output.getvalue())["missing_required"], ["schemas/same.json"])
            self.assertEqual(catalog.main(args + ["reasy"]), 0)
            self.assertTrue(self.cache.is_dir())

    def test_oversize_and_invalid_directories(self):
        with patch.object(catalog, "MAX_SCHEMA_BYTES", 1):
            found, skipped = catalog.discover([self.folder], self.pins)
            self.assertFalse(found)
            self.assertEqual(skipped[0]["reason"], "oversize")
        with self.assertRaises(ValueError):
            catalog.discover([self.path], self.pins)

    def test_check_candidate_without_mutation(self):
        found, _ = catalog.discover([self.folder], self.pins)
        row = dict(type_id="a", crc="1", field_index=0, expected_field=self.field,
                   candidate_type="U8", evidence="Synthetic one-byte control")
        sidecar = self.root / "proposals.json"

        def check(rows, digest=next(iter(found))):
            sidecar.write_text(json.dumps({"sha256": digest, "candidates": rows}), encoding="utf-8")
            return catalog.check_candidates(sidecar, found, self.pins)

        self.assertEqual(check([row])["candidates"], [row])
        with self.assertRaises(ValueError):
            check([row], "0" * 64)
        with self.assertRaises(ValueError):
            check([row, row])
        for change in (
            {"type_id": "b"}, {"crc": "2"}, {"field_index": -1}, {"field_index": False},
            {"expected_field": {**self.field, "array": 0}},
            {"expected_field": {**self.field, "size": 4}}, {"candidate_type": "Data"},
            {"evidence": " "}, {"apply": True},
        ):
            with self.subTest(change=change), self.assertRaises(ValueError):
                check([{**row, **change}])
        self.assertEqual(self.path.read_bytes(), self.data)
