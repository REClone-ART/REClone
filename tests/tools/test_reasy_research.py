import json
import sys
import tempfile
import unittest
from collections import Counter
from pathlib import Path

TOOLS = Path(__file__).resolve().parents[2] / "tools" / "rsz"
sys.path.insert(0, str(TOOLS))

import download_schemas as download
from schema_document import read_classes
from validate_schema_loader import parse_statistics


class ResearchTests(unittest.TestCase):
    def setUp(self):
        self.base = download.load_manifest(TOOLS / "reasy_manifest.json")
        self.extra = download.load_manifest(TOOLS / "reasy_research_manifest.json")

    def test_complete_reasy_snapshot(self):
        self.assertEqual(self.base["sources"], self.extra["sources"])
        self.assertEqual(len(self.extra["schemas"]), 14)
        rows = self.base["schemas"] + self.extra["schemas"]
        for key in ("id", "filename", "sha256", "git_blob_sha1"):
            self.assertEqual(len({entry[key] for entry in rows}), 22)
        self.assertEqual({row["filename"] for row in rows}, {
            f"rsz{stem}.json" for stem in (
                "dd2 dmc5 drdr kunitsugami mhrise mhst3 mhwa mhwilds o2 oniwots "
                "pragmata re2 re2rt re3 re3rt re4 re7 re7rt re8 re9 reresistance sf6"
            ).split()
        })
        stats, tokens = Counter(), Counter()
        for row in rows:
            expected = row["expected_statistics"]
            self.assertEqual(sum(row["expected_unknown_tokens"].values()),
                             expected["unknown_field_count"])
            stats.update(expected)
            tokens.update(row["expected_unknown_tokens"])
        self.assertEqual(stats, dict(
            class_count=3045114, field_count=2018500, unknown_field_count=554,
            opaque_data_count=58565, declared_parent_count=1754240,
            missing_parent_count=1, ambiguous_parent_count=22807, ambiguous_name_count=5312,
        ))
        self.assertEqual(tokens, {
            "RawBytes": 240, "Sfix": 168, "Sfix3": 56, "Uint4": 35, "C16": 24,
            "Bits": 12, "Sfix2": 8, " Quaternion": 6, "MlShape": 3, "Ray": 1, "Rect3D": 1,
        })

    def test_research_namespace(self):
        path = download.validation_path
        default = download.DEFAULT_OUTPUT
        research = Path("validation/reasy/research/schemas")
        self.assertEqual(path(self.extra, None, default), research)
        for folder in (default, Path("validation/reasy/schemas")):
            with self.assertRaises(ValueError):
                path(self.extra, folder, default)
        with self.assertRaises(ValueError):
            path(self.base, research, default)

    def test_lfs_object_and_pointer(self):
        row, = [s for s in self.extra["schemas"] if "lfs_size" in s]
        source = self.extra["sources"][row["source"]]
        self.assertEqual(download.build_download_url(source, row),
                         "https://media.githubusercontent.com/media/seifhassine/REasy/"
                         + source["revision"] + "/resources/data/dumps/rszmhwa.json")
        data = b'{"0":{}}\n'
        sha = download.calculate_hashes(data)["sha256"]
        pointer = (f"version https://git-lfs.github.com/spec/v1\noid sha256:{sha}\n"
                   f"size {len(data)}\n").encode()
        blob = download.calculate_hashes(pointer)["git_blob_sha1"]
        row.update(sha256=sha, git_blob_sha1=blob, lfs_size=len(data))
        verified = download.verify_schema(data, row)
        self.assertEqual(verified["git_blob_sha1"], blob)
        self.assertEqual(verified["sha256"], sha)
        for bad in (pointer, data[:-1], data.replace(b"0", b"1")):
            with self.assertRaises(ValueError):
                download.verify_schema(bad, row)

    def test_lfs_manifest_rejects_drift(self):
        row, = [s for s in self.extra["schemas"] if "lfs_size" in s]
        with tempfile.TemporaryDirectory() as temp:
            path = Path(temp) / "manifest.json"
            for size in (True, 0, row["lfs_size"] + 1, download.MAX_SCHEMA_BYTES + 1):
                row["lfs_size"] = size
                path.write_text(json.dumps(self.extra), encoding="utf-8")
                with self.assertRaisesRegex(ValueError, "Git LFS"):
                    download.load_manifest(path)

    def test_comment_header_only_in_research(self):
        header = {"comment": "check arrays", "fields": []}
        data = json.dumps({"metadata": header, "0": {}}).encode()
        self.assertEqual(read_classes(data, "reasy_json", research=True), {"0": {}})
        with self.assertRaises(ValueError):
            read_classes(data, "reasy_json")
        with self.assertRaises(ValueError):
            read_classes(data, "re_rsz_json", research=True)
        for change in ({"fields": [{}]}, {"complete": False}, {"comment": ""}):
            bad = json.dumps({"metadata": {**header, **change}}).encode()
            with self.assertRaises(ValueError):
                read_classes(bad, "reasy_json", research=True)

    def test_research_diagnostics_required(self):
        from validate_schema_loader import STATISTIC_LABELS
        output = "".join(f"{label}: 0\n" for label in STATISTIC_LABELS.values())
        with self.assertRaisesRegex(ValueError, "Ambiguous parent"):
            parse_statistics(output, research=True)
