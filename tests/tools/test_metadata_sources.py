import copy
import io
import json
import subprocess
import sys
import tempfile
import unittest
from contextlib import redirect_stderr, redirect_stdout
from pathlib import Path
from unittest.mock import patch

TOOLS = Path(__file__).resolve().parents[2] / "tools" / "rsz"
sys.path.insert(0, str(TOOLS))

import audit_schema_types as audit
import compare_parent_links as links
import compare_schemas as comparison
import download_schemas as downloader
import validate_schema_loader as validator
from schema_document import read_classes


class MetadataSourcesTests(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name)
        self.legacy = downloader.load_manifest(TOOLS / "schema_manifest.json")
        self.reasy = downloader.load_manifest(TOOLS / "reasy_manifest.json")
        self.entry = self.reasy["schemas"][0]
        self.source = self.reasy["sources"][self.entry["source"]]
        self.header = {"complete": False, "resources_identified": True, "fields": []}
        self.classes = {
            "0": {"name": "", "crc": "0", "fields": []},
            "1": {"name": "Child", "crc": "a", "fields": [], "parent": "Base"},
            "2": {"name": "Base", "crc": "b", "fields": []},
        }
        self.data = json.dumps({"metadata": self.header, **self.classes}).encode()

    def test_two_independent_pins(self):
        self.assertEqual(len(self.reasy["schemas"]), 8)
        self.assertEqual(
            {s["id"] for s in self.reasy["schemas"]},
            {s["id"] for s in self.legacy["schemas"]},
        )
        for entry in self.reasy["schemas"]:
            stats = entry["expected_statistics"]
            self.assertEqual(stats["missing_parent_count"], 0)
            self.assertEqual(sum(entry["expected_unknown_tokens"].values()),
                             stats["unknown_field_count"])
            self.assertEqual(entry["profile"], "unspecified")
        url = downloader.build_download_url(self.source, self.entry)
        self.assertEqual(
            url, "https://raw.githubusercontent.com/seifhassine/REasy/"
            + self.source["revision"] + "/resources/data/dumps/" + self.entry["filename"],
        )

    def test_invalid_source_options(self):
        bad = self.root / "bad.json"
        for target, key, value in (
            (self.source, "directory", "../dumps"),
            (self.source, "metadata_format", "unlisted"),
            (self.entry, "profile", "re2-legacy-re-rsz-56f45a8"),
            (self.entry, "sha256", None),
        ):
            with self.subTest(key=key), patch.dict(target, {key: value}):
                bad.write_text(json.dumps(self.reasy), encoding="utf-8")
                with self.assertRaises(ValueError):
                    downloader.load_manifest(bad)
        self.reasy["sources"].update(self.legacy["sources"])
        bad.write_text(json.dumps(self.reasy), encoding="utf-8")
        with self.assertRaisesRegex(ValueError, "separate manifests"):
            downloader.load_manifest(bad)

    def test_duplicate_manifest_members(self):
        bad = self.root / "bad.json"
        bad.write_text('{"manifest_version":1,"manifest_version":1}', encoding="utf-8")
        with self.assertRaisesRegex(ValueError, "Duplicate JSON"):
            downloader.load_manifest(bad)

    def test_default_caches_and_reports_are_disjoint(self):
        for default in (downloader.DEFAULT_OUTPUT, downloader.DEFAULT_REPORT,
                        comparison.DEFAULT_REPORT_DIRECTORY, validator.DEFAULT_REPORT_DIRECTORY):
            path = downloader.validation_path
            other = Path("validation/reasy") / default.name
            self.assertEqual(path(self.legacy, None, default), default)
            self.assertEqual(path(self.reasy, None, default), other)
            with self.assertRaises(ValueError):
                path(self.reasy, default, default)
            with self.assertRaises(ValueError):
                path(self.legacy, other, default)
            self.assertEqual(path(self.reasy, self.root, default), self.root)

    def test_load_raw_bytes_without_rewriting(self):
        path = self.root / self.entry["filename"]
        path.write_bytes(self.data)
        self.entry.update(downloader.calculate_hashes(self.data))
        inventory, _ = comparison.load_verified_inventory(
            self.entry, self.root, "reasy_json"
        )
        self.assertEqual(inventory.class_count, 3)
        self.assertIn(0, inventory.class_ids)
        self.assertEqual(path.read_bytes(), self.data)
        with self.assertRaisesRegex(ValueError, "explicit"):
            comparison.load_verified_inventory(self.entry, self.root)
        path.write_bytes(self.data + b" ")
        with self.assertRaisesRegex(ValueError, "hash mismatch"):
            comparison.load_verified_inventory(self.entry, self.root, "reasy_json")

    def test_headerless_and_invalid_headers(self):
        self.assertEqual(
            read_classes(json.dumps(self.classes).encode(), "reasy_json"), self.classes
        )
        for value in (None, {}, [], dict(self.header, complete=1),
                      dict(self.header, fields=[{}]), dict(self.header, resources_identified=0)):
            with self.subTest(value=value), self.assertRaises(ValueError):
                read_classes(json.dumps({"metadata": value}).encode(), "reasy_json")
        with self.assertRaisesRegex(ValueError, "Duplicate JSON"):
            read_classes(b'{"metadata":{"fields":[],"fields":[]}}', "reasy_json")

    def test_audit_excludes_header_and_counts_zero_id(self):
        path = self.root / "schema.json"
        path.write_bytes(self.data)
        report = self.root / "report.csv"
        output = io.StringIO()
        with patch.object(sys, "argv", ["audit", str(path), str(report), "--format", "reasy"]):
            with redirect_stdout(output):
                audit.main()
        self.assertIn("Classes: 3\n", output.getvalue())
        self.assertIn("Fields: 0\n", output.getvalue())
        self.assertTrue(report.is_file())

    def test_cross_source_join_checks_both_ends(self):
        right = links.index_classes(self.classes)
        left = copy.deepcopy(self.classes)
        del left["1"]["parent"]
        result = links.compare_links(links.index_classes(left), right)
        self.assertEqual(result["re_rsz_links"], 0)
        self.assertEqual(result["both_endpoints_match"], 1)
        for key in ("1", "2"):
            for field in ("name", "crc"):
                with patch.dict(left[key], {field: "ff"}):
                    result = links.compare_links(links.index_classes(left), right)
                    self.assertEqual(result["endpoint_mismatch"], 1)
        self.assertNotIn("parent", left["1"])

    def test_missing_and_ambiguous_names(self):
        left = links.index_classes(self.classes)
        del self.classes["2"]
        result = links.compare_links(left, links.index_classes(self.classes))
        self.assertEqual(result["missing_reasy_targets"], 1)
        self.classes["3"] = self.classes["1"]
        with self.assertRaisesRegex(ValueError, "Ambiguous"):
            links.index_classes(self.classes)

    def test_reasy_statistics_and_token_drift(self):
        data = self.data
        (self.root / self.entry["filename"]).write_bytes(data)
        self.entry.update(downloader.calculate_hashes(data))
        self.entry["expected_statistics"] = {
            "unknown_field_count": 1, "declared_parent_count": 1, "missing_parent_count": 0,
        }
        self.entry["expected_unknown_tokens"] = {" Quaternion": 1}
        output = """Status: Success
Profile: unspecified
Schema format: reasy
Declared parent links: 1
Missing parent targets: 0
Registered classes: 3
Serialized fields: 1
Unknown field types: 1
Recognized field types: 0
Unknown RSZ Field Diagnostics
  Serialized type: " Quaternion"
RSZ Field Resolution Statistics
Reported-only fields: 0
Candidate corrections: 0
Conflicting metadata: 0
Opaque Data fields: 0
Unresolved fields: 1
Total classified fields: 1
Fields requiring semantic research: 1
Resolution diagnostic entries: 1
"""
        for message, expected in (
            (output, "loaded_with_unknown_tokens"),
            (output.replace(" Quaternion", "Quaternion"), "failed"),
            (output.replace("links: 1", "links: 0"), "failed"),
            (output.replace("reasy", "re-rsz"), "failed"),
            (output + "Missing parent targets: 0\n", "failed"),
        ):
            completed = subprocess.CompletedProcess([], 0, stdout=message)
            with patch.object(validator.subprocess, "run", return_value=completed) as run:
                with redirect_stdout(io.StringIO()), redirect_stderr(io.StringIO()):
                    result = validator.inspect_schema(
                        self.root / "cli", self.entry, self.source, self.root, self.root / "logs"
                    )
            self.assertEqual(run.call_args.args[0][-2:], ["--format", "reasy"])
            self.assertEqual(result["status"], expected)


if __name__ == "__main__":
    unittest.main()
