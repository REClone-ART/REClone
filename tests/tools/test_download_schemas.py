import copy
import hashlib
import io
import json
import sys
import tempfile
import unittest

from contextlib import redirect_stdout, redirect_stderr
from pathlib import Path
from unittest.mock import patch
from urllib.error import URLError


REPOSITORY_ROOT = (
    Path(__file__).resolve().parents[2]
)

TOOLS_DIRECTORY = (
    REPOSITORY_ROOT / "tools" / "rsz"
)

sys.path.insert(
    0,
    str(TOOLS_DIRECTORY)
)

import download_schemas as downloader


class SchemaDownloaderTests(unittest.TestCase):

    def setUp(self):
        self.temporary_directory = (
            tempfile.TemporaryDirectory()
        )

        self.addCleanup(
            self.temporary_directory.cleanup
        )

        self.root = Path(
            self.temporary_directory.name
        )

        self.output = (
            self.root / "schemas"
        )

        self.manifest_path = (
            self.root / "manifest.json"
        )

        self.report_path = (
            self.root / "downloads.json"
        )

        self.data = b'{ "1000": {"fields": []} }\n'

        self.source = {
            "repository": "example/schema-repository",
            "revision": "a" * 40,
            "raw_base_url": (
                "https://raw.githubusercontent.com/"
                "example/schema-repository"
            ),
            "metadata_format": "re_rsz_json",
            "git_blob_hash_algorithm": "sha1",
        }

        blob_header = (
            f"blob {len(self.data)}\0"
        ).encode("ascii")

        self.schema = {
            "id": "test-schema",
            "game": "Synthetic test game",
            "variant": "Test fixture",
            "source": "test-source",
            "filename": "test.json",
            "git_blob_sha1": hashlib.sha1(
                blob_header + self.data
            ).hexdigest(),
            "sha256": hashlib.sha256(
                self.data
            ).hexdigest(),
            "profile": "unspecified",
            "validation_status": "pending",
            "expected_statistics": None,
        }

        self.manifest = {
            "manifest_version": 1,
            "sources": {
                "test-source": self.source
            },
            "schemas": [
                self.schema
            ],
        }

        self.write_manifest(
            self.manifest
        )

        self.addCleanup(
            patch.stopall
        )


    def write_manifest(self, manifest):
        self.manifest_path.write_text(
            json.dumps(
                manifest,
                indent=4
            ),
            encoding="utf-8"
        )


    def execute_main(self, *arguments):
        argv = [
            "download_schemas.py",
            "--manifest",
            str(self.manifest_path),
            "--output",
            str(self.output),
            "--report",
            str(self.report_path),
            *arguments,
        ]

        stdout = io.StringIO()
        stderr = io.StringIO()

        with (
            patch.object(sys, "argv", argv),
            redirect_stdout(stdout),
            redirect_stderr(stderr)
        ):
            exit_code = downloader.main()

        return (
            exit_code,
            stdout.getvalue(),
            stderr.getvalue()
        )


    # Hash calculation and integrity verification.

    def test_known_git_blob_hash(self):
        hashes = downloader.calculate_hashes(
            b"hello\n"
        )

        self.assertEqual(
            hashes["git_blob_sha1"],
            "ce013625030ba8dba906f756967f9e9ca394464a"
        )

        self.assertEqual(
            hashes["size_bytes"],
            6
        )


    def test_sha256_calculation(self):
        hashes = downloader.calculate_hashes(
            b"abc"
        )

        self.assertEqual(
            hashes["sha256"],
            (
                "ba7816bf8f01cfea414140de5dae2223"
                "b00361a396177a9cb410ff61f20015ad"
            )
        )


    def test_valid_schema_integrity(self):
        hashes = downloader.verify_schema(
            self.data,
            self.schema
        )

        self.assertEqual(
            hashes["git_blob_sha1"],
            self.schema["git_blob_sha1"]
        )

        self.assertEqual(
            hashes["sha256"],
            self.schema["sha256"]
        )


    def test_reject_modified_schema(self):
        with self.assertRaisesRegex(
            ValueError,
            "Git blob hash mismatch"
        ):
            downloader.verify_schema(
                self.data + b"modified",
                self.schema
            )


    def test_reject_sha256_mismatch(self):
        schema = copy.deepcopy(
            self.schema
        )

        schema["sha256"] = "0" * 64

        with self.assertRaisesRegex(
            ValueError,
            "SHA-256 mismatch"
        ):
            downloader.verify_schema(
                self.data,
                schema
            )


    def test_calculate_unpinned_sha256(self):
        schema = copy.deepcopy(
            self.schema
        )

        schema["sha256"] = None

        hashes = downloader.verify_schema(
            self.data,
            schema
        )

        self.assertEqual(
            hashes["sha256"],
            self.schema["sha256"]
        )


    def test_reject_empty_schema(self):
        with self.assertRaisesRegex(
            ValueError,
            "Empty schema file"
        ):
            downloader.verify_schema(
                b"",
                self.schema
            )


    def test_reject_oversized_schema(self):
        with patch.object(
            downloader,
            "MAX_SCHEMA_BYTES",
            4
        ):
            with self.assertRaisesRegex(
                ValueError,
                "exceeds size limit"
            ):
                downloader.verify_schema(
                    self.data,
                    self.schema
                )


    # Manifest validation.

    def test_valid_manifest(self):
        manifest = downloader.load_manifest(
            self.manifest_path
        )

        self.assertEqual(
            manifest,
            self.manifest
        )


    def test_reject_unsupported_manifest_version(self):
        manifest = copy.deepcopy(
            self.manifest
        )

        manifest["manifest_version"] = 2

        self.write_manifest(manifest)

        with self.assertRaisesRegex(
            ValueError,
            "Unsupported schema manifest version"
        ):
            downloader.load_manifest(
                self.manifest_path
            )


    def test_reject_duplicate_schema_ids(self):
        manifest = copy.deepcopy(
            self.manifest
        )

        manifest["schemas"].append(
            copy.deepcopy(self.schema)
        )

        self.write_manifest(manifest)

        with self.assertRaisesRegex(
            ValueError,
            "Duplicate schema ID"
        ):
            downloader.load_manifest(
                self.manifest_path
            )


    def test_reject_duplicate_filenames(self):
        manifest = copy.deepcopy(
            self.manifest
        )

        second = copy.deepcopy(
            self.schema
        )

        second["id"] = "second-schema"
        second["filename"] = "TEST.json"

        manifest["schemas"].append(
            second
        )

        self.write_manifest(manifest)

        with self.assertRaisesRegex(
            ValueError,
            "Duplicate schema filename"
        ):
            downloader.load_manifest(
                self.manifest_path
            )


    def test_reject_path_traversal(self):
        self.schema["filename"] = (
            "../outside.json"
        )

        self.write_manifest(
            self.manifest
        )

        with self.assertRaisesRegex(
            ValueError,
            "Invalid schema filename"
        ):
            downloader.load_manifest(
                self.manifest_path
            )


    def test_reject_unknown_source(self):
        self.schema["source"] = (
            "missing-source"
        )

        self.write_manifest(
            self.manifest
        )

        with self.assertRaisesRegex(
            ValueError,
            "Unknown source"
        ):
            downloader.load_manifest(
                self.manifest_path
            )


    def test_reject_unpinned_revision(self):
        self.source["revision"] = "main"

        self.write_manifest(
            self.manifest
        )

        with self.assertRaisesRegex(
            ValueError,
            "revision"
        ):
            downloader.load_manifest(
                self.manifest_path
            )


    def test_reject_untrusted_source_url(self):
        self.source["raw_base_url"] = (
            "https://example.invalid"
        )

        self.write_manifest(
            self.manifest
        )

        with self.assertRaisesRegex(
            ValueError,
            "Invalid raw source URL"
        ):
            downloader.load_manifest(
                self.manifest_path
            )


    def test_reject_invalid_blob_hash(self):
        self.schema["git_blob_sha1"] = (
            "invalid"
        )

        self.write_manifest(
            self.manifest
        )

        with self.assertRaisesRegex(
            ValueError,
            "Git blob SHA-1"
        ):
            downloader.load_manifest(
                self.manifest_path
            )


    def test_reject_invalid_sha256(self):
        self.schema["sha256"] = "invalid"

        self.write_manifest(
            self.manifest
        )

        with self.assertRaisesRegex(
            ValueError,
            "SHA-256"
        ):
            downloader.load_manifest(
                self.manifest_path
            )


    # URL construction and local storage.

    def test_pinned_download_url(self):
        url = downloader.build_download_url(
            self.source,
            self.schema
        )

        expected = (
            self.source["raw_base_url"]
            + "/"
            + self.source["revision"]
            + "/test.json"
        )

        self.assertEqual(
            url,
            expected
        )


    def test_atomic_file_write(self):
        path = (
            self.output / "test.json"
        )

        downloader.atomic_write(
            path,
            self.data
        )

        self.assertEqual(
            path.read_bytes(),
            self.data
        )

        self.assertEqual(
            list(self.output.glob("*.tmp")),
            []
        )


    def test_atomic_replacement(self):
        path = (
            self.output / "test.json"
        )

        downloader.atomic_write(
            path,
            b"old data"
        )

        downloader.atomic_write(
            path,
            self.data
        )

        self.assertEqual(
            path.read_bytes(),
            self.data
        )


    # Acquisition and cache verification.
    #
    # Mock network downloads so that unit tests
    # never require internet access.

    def test_download_verified_schema(self):
        with patch.object(
            downloader,
            "download_bytes",
            return_value=self.data
        ) as download:
            result = downloader.process_schema(
                self.schema,
                self.source,
                self.output
            )

        download.assert_called_once()

        self.assertEqual(
            result["acquisition"],
            "downloaded"
        )

        self.assertTrue(
            result["git_blob_verified"]
        )

        self.assertTrue(
            result["sha256_verified"]
        )

        self.assertEqual(
            (
                self.output / "test.json"
            ).read_bytes(),
            self.data
        )


    def test_reuse_verified_cache(self):
        destination = (
            self.output / "test.json"
        )

        downloader.atomic_write(
            destination,
            self.data
        )

        with patch.object(
            downloader,
            "download_bytes"
        ) as download:
            result = downloader.process_schema(
                self.schema,
                self.source,
                self.output
            )

        download.assert_not_called()

        self.assertEqual(
            result["acquisition"],
            "cache"
        )


    def test_replace_invalid_cache(self):
        destination = (
            self.output / "test.json"
        )

        downloader.atomic_write(
            destination,
            b"corrupted"
        )

        with patch.object(
            downloader,
            "download_bytes",
            return_value=self.data
        ) as download:
            result = downloader.process_schema(
                self.schema,
                self.source,
                self.output
            )

        download.assert_called_once()

        self.assertEqual(
            result["acquisition"],
            "downloaded"
        )

        self.assertEqual(
            destination.read_bytes(),
            self.data
        )


    def test_force_download(self):
        destination = (
            self.output / "test.json"
        )

        downloader.atomic_write(
            destination,
            self.data
        )

        with patch.object(
            downloader,
            "download_bytes",
            return_value=self.data
        ) as download:
            result = downloader.process_schema(
                self.schema,
                self.source,
                self.output,
                force_download=True
            )

        download.assert_called_once()

        self.assertEqual(
            result["acquisition"],
            "downloaded"
        )


    def test_do_not_publish_invalid_download(self):
        destination = (
            self.output / "test.json"
        )

        with patch.object(
            downloader,
            "download_bytes",
            return_value=b"invalid"
        ):
            with self.assertRaisesRegex(
                ValueError,
                "Git blob hash mismatch"
            ):
                downloader.process_schema(
                    self.schema,
                    self.source,
                    self.output
                )

        self.assertFalse(
            destination.exists()
        )


    def test_failed_download_preserves_valid_cache(self):
        destination = (
            self.output / "test.json"
        )

        downloader.atomic_write(
            destination,
            self.data
        )

        with patch.object(
            downloader,
            "download_bytes",
            return_value=b"invalid"
        ):
            with self.assertRaisesRegex(
                ValueError,
                "Git blob hash mismatch"
            ):
                downloader.process_schema(
                    self.schema,
                    self.source,
                    self.output,
                    force_download=True
                )

        self.assertEqual(
            destination.read_bytes(),
            self.data
        )


    def test_unpinned_sha256_reporting(self):
        self.schema["sha256"] = None

        with patch.object(
            downloader,
            "download_bytes",
            return_value=self.data
        ):
            result = downloader.process_schema(
                self.schema,
                self.source,
                self.output
            )

        self.assertTrue(
            result["git_blob_verified"]
        )

        self.assertFalse(
            result["sha256_pinned"]
        )

        self.assertFalse(
            result["sha256_verified"]
        )

        self.assertEqual(
            len(result["sha256"]),
            64
        )


    # Network retry behavior.

    def test_retry_after_network_failure(self):
        url = downloader.build_download_url(
            self.source,
            self.schema
        )

        with (
            patch.object(
                downloader,
                "urlopen",
                side_effect=[
                    URLError("temporary failure"),
                    io.BytesIO(self.data),
                ]
            ) as request,
            patch.object(
                downloader.time,
                "sleep"
            ) as sleep
        ):
            data = downloader.download_bytes(
                url
            )

        self.assertEqual(
            data,
            self.data
        )

        self.assertEqual(
            request.call_count,
            2
        )

        sleep.assert_called_once()


    def test_retry_limit(self):
        url = downloader.build_download_url(
            self.source,
            self.schema
        )

        with (
            patch.object(
                downloader,
                "urlopen",
                side_effect=URLError(
                    "network unavailable"
                )
            ) as request,
            patch.object(
                downloader.time,
                "sleep"
            ) as sleep
        ):
            with self.assertRaises(URLError):
                downloader.download_bytes(
                    url
                )

        self.assertEqual(
            request.call_count,
            downloader.DOWNLOAD_ATTEMPTS
        )

        self.assertEqual(
            sleep.call_count,
            downloader.DOWNLOAD_ATTEMPTS - 1
        )


    # Command-line execution and provenance reports.

    def test_generate_download_report(self):
        with patch.object(
            downloader,
            "download_bytes",
            return_value=self.data
        ):
            exit_code, stdout, stderr = (
                self.execute_main()
            )

        self.assertEqual(
            exit_code,
            0,
            stderr
        )

        report = json.loads(
            self.report_path.read_text(
                encoding="utf-8"
            )
        )

        self.assertEqual(
            report["report_version"],
            1
        )

        self.assertEqual(
            report["schema_count"],
            1
        )

        entry = report["schemas"][0]

        self.assertEqual(
            entry["id"],
            self.schema["id"]
        )

        self.assertEqual(
            entry["revision"],
            self.source["revision"]
        )

        self.assertEqual(
            entry["sha256"],
            self.schema["sha256"]
        )

        self.assertTrue(
            entry["git_blob_verified"]
        )

        self.assertIn(
            "Verified schemas: 1",
            stdout
        )


    def test_select_specific_schema(self):
        with patch.object(
            downloader,
            "download_bytes",
            return_value=self.data
        ) as download:
            exit_code, stdout, stderr = (
                self.execute_main(
                    "--schema",
                    "test-schema"
                )
            )

        self.assertEqual(
            exit_code,
            0,
            stderr
        )

        download.assert_called_once()


    def test_reject_unknown_schema_selection(self):
        with patch.object(
            downloader,
            "download_bytes"
        ) as download:
            exit_code, stdout, stderr = (
                self.execute_main(
                    "--schema",
                    "missing-schema"
                )
            )

        self.assertEqual(
            exit_code,
            1
        )

        self.assertIn(
            "Unknown schema IDs",
            stderr
        )

        download.assert_not_called()

        self.assertFalse(
            self.report_path.exists()
        )


    def test_reject_report_manifest_collision(self):
        self.report_path = (
            self.manifest_path
        )

        original = (
            self.manifest_path.read_bytes()
        )

        with patch.object(
            downloader,
            "download_bytes"
        ) as download:
            exit_code, stdout, stderr = (
                self.execute_main()
            )

        self.assertEqual(
            exit_code,
            1
        )

        self.assertIn(
            "Report path conflicts",
            stderr
        )

        download.assert_not_called()

        self.assertEqual(
            self.manifest_path.read_bytes(),
            original
        )


    def test_reject_report_schema_collision(self):
        self.report_path = (
            self.output / "test.json"
        )

        with patch.object(
            downloader,
            "download_bytes"
        ) as download:
            exit_code, stdout, stderr = (
                self.execute_main()
            )

        self.assertEqual(
            exit_code,
            1
        )

        self.assertIn(
            "Report path conflicts",
            stderr
        )

        download.assert_not_called()


    def test_failed_integrity_produces_no_report(self):
        with patch.object(
            downloader,
            "download_bytes",
            return_value=b"invalid"
        ):
            exit_code, stdout, stderr = (
                self.execute_main()
            )

        self.assertEqual(
            exit_code,
            1
        )

        self.assertIn(
            "Git blob hash mismatch",
            stderr
        )

        self.assertFalse(
            self.report_path.exists()
        )

        self.assertFalse(
            (
                self.output / "test.json"
            ).exists()
        )


if __name__ == "__main__":
    unittest.main(
        verbosity=2
    )
