import copy
import io
import json
import subprocess
import sys
import tempfile
import unittest

from contextlib import redirect_stdout, redirect_stderr
from pathlib import Path
from unittest.mock import patch


REPOSITORY_ROOT = Path(__file__).resolve().parents[2]

sys.path.insert(
    0,
    str(REPOSITORY_ROOT / "tools" / "rsz")
)

import download_schemas as downloader
import validate_schema_loader as validator


def make_statistics(unknown=0):
    return {
        "class_count": 2,
        "field_count": 3,
        "unknown_field_count": unknown,
        "recognized_field_count": 3 - unknown,
        "reported_only_count": 2 - unknown,
        "candidate_correction_count": 0,
        "conflicting_metadata_count": 0,
        "opaque_data_count": 1,
        "unresolved_count": unknown,
        "total_classified_count": 3,
        "research_count": 1 + unknown,
        "diagnostic_count": unknown,
    }


def make_cli_output(
    statistics,
    profile="unspecified",
    unknown_tokens=()
):
    lines = [
        "REClone v0.1.0",
        "RSZ Schema Inspector",
        f"Profile: {profile}",
        "Status: Success",
    ]

    for key in (
        "class_count",
        "field_count",
        "unknown_field_count",
        "recognized_field_count",
    ):
        label = validator.STATISTIC_LABELS[key]

        lines.append(
            f"{label}: {statistics[key]}"
        )

    if unknown_tokens:
        lines.append(
            "Unknown RSZ Field Diagnostics"
        )

        for index, token in enumerate(
            unknown_tokens,
            start=1
        ):
            escaped = token.replace(
                "\\", "\\\\"
            ).replace(
                '"', '\\"'
            )

            lines.extend([
                f"Unknown field #{index}",
                f'  Serialized type: "{escaped}"',
            ])

    lines.append(
        "RSZ Field Resolution Statistics"
    )

    for key, label in (
        validator.STATISTIC_LABELS.items()
    ):
        if key in (
            "class_count",
            "field_count",
            "unknown_field_count",
            "recognized_field_count",
        ):
            continue

        lines.append(
            f"{label}: {statistics[key]}"
        )

    if unknown_tokens:
        lines.append(
            "RSZ Field Resolution Diagnostics"
        )

        for token in unknown_tokens:
            lines.append(
                f'  Serialized type: "{token}"'
            )

    lines.append(
        "Schema metadata successfully loaded."
    )

    return "\n".join(lines) + "\n"


class SchemaLoaderValidationTests(unittest.TestCase):

    def setUp(self):
        temporary_directory = (
            tempfile.TemporaryDirectory()
        )

        self.addCleanup(
            temporary_directory.cleanup
        )

        self.root = Path(
            temporary_directory.name
        )

        self.schema_directory = (
            self.root / "schemas"
        )

        self.report_directory = (
            self.root / "reports"
        )

        self.manifest_path = (
            self.root / "manifest.json"
        )

        self.executable = (
            self.root / "reclone"
        )

        self.executable.write_bytes(
            b"mock executable"
        )

        self.schema_directory.mkdir()

        self.schema_data = (
            b'{"1000":{"name":"via.Test",'
            b'"crc":"1234","fields":[]}}\n'
        )

        self.schema_path = (
            self.schema_directory / "test.json"
        )

        self.schema_path.write_bytes(
            self.schema_data
        )

        hashes = downloader.calculate_hashes(
            self.schema_data
        )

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

        self.entry = {
            "id": "test-schema",
            "game": "Synthetic test game",
            "variant": "Test fixture",
            "source": "test-source",
            "filename": "test.json",
            "git_blob_sha1": hashes["git_blob_sha1"],
            "sha256": hashes["sha256"],
            "profile": "unspecified",
            "validation_status": "pending",
            "expected_statistics": {
                "class_count": 2,
                "field_count": 3,
                "opaque_data_count": 1,
            },
        }

        self.manifest = {
            "manifest_version": 1,
            "sources": {
                "test-source": self.source,
            },
            "schemas": [
                self.entry,
            ],
        }

        self.write_manifest()


    def write_manifest(self):
        self.manifest_path.write_text(
            json.dumps(self.manifest),
            encoding="utf-8"
        )


    def completed_process(
        self,
        statistics=None,
        unknown_tokens=(),
        profile="unspecified",
        returncode=0
    ):
        if statistics is None:
            statistics = make_statistics()

        output = make_cli_output(
            statistics,
            profile,
            unknown_tokens
        )

        return subprocess.CompletedProcess(
            args=[],
            returncode=returncode,
            stdout=output
        )


    def inspect(self):
        with (
            redirect_stdout(io.StringIO()),
            redirect_stderr(io.StringIO())
        ):
            return validator.inspect_schema(
                self.executable,
                self.entry,
                self.source,
                self.schema_directory,
                self.report_directory
            )


    def execute_main(self, *arguments):
        argv = [
            "validate_schema_loader.py",
            "--cli",
            str(self.executable),
            "--manifest",
            str(self.manifest_path),
            "--schemas",
            str(self.schema_directory),
            "--output",
            str(self.report_directory),
            *arguments,
        ]

        stdout = io.StringIO()
        stderr = io.StringIO()

        with (
            patch.object(sys, "argv", argv),
            redirect_stdout(stdout),
            redirect_stderr(stderr)
        ):
            exit_code = validator.main()

        return (
            exit_code,
            stdout.getvalue(),
            stderr.getvalue()
        )


    # CLI statistics parsing.

    def test_parse_complete_statistics(self):
        expected = make_statistics()

        output = make_cli_output(expected)

        self.assertEqual(
            validator.parse_statistics(output),
            expected
        )


    def test_reject_missing_statistic(self):
        output = make_cli_output(
            make_statistics()
        )

        output = output.replace(
            "Registered classes: 2\n",
            ""
        )

        with self.assertRaisesRegex(
            ValueError,
            "Missing or duplicate statistic"
        ):
            validator.parse_statistics(output)


    def test_reject_duplicate_statistic(self):
        output = make_cli_output(
            make_statistics()
        )

        output += "Registered classes: 2\n"

        with self.assertRaisesRegex(
            ValueError,
            "Missing or duplicate statistic"
        ):
            validator.parse_statistics(output)


    def test_reject_negative_statistic(self):
        output = make_cli_output(
            make_statistics()
        )

        output = output.replace(
            "Serialized fields: 3",
            "Serialized fields: -3"
        )

        with self.assertRaises(ValueError):
            validator.parse_statistics(output)


    # Unknown serialized token diagnostics.

    def test_no_unknown_tokens(self):
        output = make_cli_output(
            make_statistics()
        )

        self.assertEqual(
            validator.parse_unknown_tokens(
                output,
                0
            ),
            {}
        )


    def test_aggregate_unknown_tokens(self):
        output = make_cli_output(
            make_statistics(unknown=2),
            unknown_tokens=(
                "FutureType",
                "FutureType",
            )
        )

        self.assertEqual(
            validator.parse_unknown_tokens(
                output,
                2
            ),
            {"FutureType": 2}
        )


    def test_distinct_unknown_tokens(self):
        output = make_cli_output(
            make_statistics(unknown=2),
            unknown_tokens=(
                "FutureTypeA",
                "FutureTypeB",
            )
        )

        self.assertEqual(
            validator.parse_unknown_tokens(
                output,
                2
            ),
            {
                "FutureTypeA": 1,
                "FutureTypeB": 1,
            }
        )


    def test_decode_quoted_tokens(self):
        token = 'Future"Type\\Value'

        output = make_cli_output(
            make_statistics(unknown=1),
            unknown_tokens=(token,)
        )

        self.assertEqual(
            validator.parse_unknown_tokens(
                output,
                1
            ),
            {token: 1}
        )


    def test_reject_incomplete_unknown_diagnostics(self):
        output = make_cli_output(
            make_statistics(unknown=2),
            unknown_tokens=("FutureType",)
        )

        with self.assertRaisesRegex(
            ValueError,
            "Unknown token diagnostic total"
        ):
            validator.parse_unknown_tokens(
                output,
                2
            )


    # Regression baseline and invariant checks.

    def test_valid_statistics(self):
        validator.validate_statistics(
            make_statistics(),
            self.entry
        )


    def test_valid_unknown_statistics(self):
        validator.validate_statistics(
            make_statistics(unknown=1),
            self.entry
        )


    def test_reject_inconsistent_recognition(self):
        statistics = make_statistics()

        statistics["recognized_field_count"] = 2

        with self.assertRaisesRegex(
            ValueError,
            "token recognition total"
        ):
            validator.validate_statistics(
                statistics,
                self.entry
            )


    def test_reject_incomplete_classification(self):
        statistics = make_statistics()

        statistics["reported_only_count"] = 1

        with self.assertRaisesRegex(
            ValueError,
            "classification total"
        ):
            validator.validate_statistics(
                statistics,
                self.entry
            )


    def test_reject_inconsistent_classified_total(self):
        statistics = make_statistics()

        statistics["total_classified_count"] = 2

        with self.assertRaisesRegex(
            ValueError,
            "reported classification total"
        ):
            validator.validate_statistics(
                statistics,
                self.entry
            )


    def test_reject_inconsistent_research_count(self):
        statistics = make_statistics()

        statistics["research_count"] = 0

        with self.assertRaisesRegex(
            ValueError,
            "semantic research total"
        ):
            validator.validate_statistics(
                statistics,
                self.entry
            )


    def test_reject_inconsistent_diagnostic_count(self):
        statistics = make_statistics(
            unknown=1
        )

        statistics["diagnostic_count"] = 0

        with self.assertRaisesRegex(
            ValueError,
            "resolution diagnostic total"
        ):
            validator.validate_statistics(
                statistics,
                self.entry
            )


    def test_reject_generic_candidate_correction(self):
        statistics = make_statistics()

        statistics["reported_only_count"] = 1
        statistics["candidate_correction_count"] = 1
        statistics["research_count"] = 2
        statistics["diagnostic_count"] = 1

        with self.assertRaisesRegex(
            ValueError,
            "generic candidate corrections"
        ):
            validator.validate_statistics(
                statistics,
                self.entry
            )


    def test_reject_generic_metadata_conflict(self):
        statistics = make_statistics()

        statistics["reported_only_count"] = 1
        statistics["conflicting_metadata_count"] = 1
        statistics["research_count"] = 2
        statistics["diagnostic_count"] = 1

        with self.assertRaisesRegex(
            ValueError,
            "generic metadata conflicts"
        ):
            validator.validate_statistics(
                statistics,
                self.entry
            )


    def test_accept_profile_specific_candidates(self):
        entry = copy.deepcopy(
            self.entry
        )

        entry["profile"] = (
            "re2-legacy-re-rsz-56f45a8"
        )

        statistics = make_statistics()

        statistics["reported_only_count"] = 1
        statistics["candidate_correction_count"] = 1
        statistics["research_count"] = 2
        statistics["diagnostic_count"] = 1

        validator.validate_statistics(
            statistics,
            entry
        )


    def test_reject_baseline_regression(self):
        statistics = make_statistics()

        statistics["class_count"] = 99

        with self.assertRaisesRegex(
            ValueError,
            "baseline class_count"
        ):
            validator.validate_statistics(
                statistics,
                self.entry
            )


    def test_reject_unsupported_baseline(self):
        self.entry["expected_statistics"][
            "unsupported_statistic"
        ] = 1

        with self.assertRaisesRegex(
            ValueError,
            "Unsupported baseline statistic"
        ):
            validator.validate_statistics(
                make_statistics(),
                self.entry
            )


    # Command construction.

    def test_build_generic_inspection_command(self):
        command = validator.build_inspection_command(
            self.executable,
            self.schema_path,
            "unspecified"
        )

        self.assertEqual(
            command,
            [
                str(self.executable),
                "schema",
                "inspect",
                str(self.schema_path),
                "--profile",
                "unspecified",
                "--resolution-details",
            ]
        )


    def test_build_strict_inspection_command(self):
        command = validator.build_inspection_command(
            self.executable,
            self.schema_path,
            "re2-legacy-re-rsz-56f45a8",
            strict=True
        )

        self.assertIn("--strict", command)

        self.assertIn(
            "re2-legacy-re-rsz-56f45a8",
            command
        )


    # Mocked C++ executable integration.

    def test_successful_inspection(self):
        with patch.object(
            validator.subprocess,
            "run",
            return_value=self.completed_process()
        ) as process:
            result = self.inspect()

        process.assert_called_once()

        self.assertEqual(
            result["status"],
            "passed"
        )

        self.assertEqual(
            result["statistics"],
            make_statistics()
        )

        self.assertTrue(
            result["provenance"]["git_blob_verified"]
        )

        self.assertTrue(
            result["provenance"]["sha256_verified"]
        )

        self.assertFalse(
            result["strict_mode"]
        )

        self.assertTrue(
            Path(result["log_path"]).is_file()
        )


    def test_pending_schema_with_unknown_tokens(self):
        completed = self.completed_process(
            make_statistics(unknown=1),
            unknown_tokens=("FutureType",)
        )

        with patch.object(
            validator.subprocess,
            "run",
            return_value=completed
        ):
            result = self.inspect()

        self.assertEqual(
            result["status"],
            "loaded_with_unknown_tokens"
        )

        self.assertEqual(
            result["unknown_tokens"],
            {"FutureType": 1}
        )


    def test_validated_schema_uses_strict_mode(self):
        self.entry["validation_status"] = (
            "validated"
        )

        self.entry["expected_statistics"][
            "unknown_field_count"
        ] = 0

        with patch.object(
            validator.subprocess,
            "run",
            return_value=self.completed_process()
        ) as process:
            result = self.inspect()

        self.assertTrue(
            result["strict_mode"]
        )

        self.assertIn(
            "--strict",
            process.call_args.args[0]
        )

        self.assertEqual(
            result["status"],
            "passed"
        )


    def test_modified_schema_never_reaches_cpp_loader(self):
        self.schema_path.write_bytes(
            b"corrupted"
        )

        with patch.object(
            validator.subprocess,
            "run"
        ) as process:
            result = self.inspect()

        process.assert_not_called()

        self.assertEqual(
            result["status"],
            "failed"
        )

        self.assertIn(
            "Git blob hash mismatch",
            result["error"]
        )


    def test_cpp_loader_failure(self):
        completed = subprocess.CompletedProcess(
            args=[],
            returncode=1,
            stdout=(
                "Schema loading failed.\n"
                "Status: InvalidSchema\n"
            )
        )

        with patch.object(
            validator.subprocess,
            "run",
            return_value=completed
        ):
            result = self.inspect()

        self.assertEqual(
            result["status"],
            "failed"
        )

        self.assertEqual(
            result["exit_code"],
            1
        )

        self.assertTrue(
            Path(result["log_path"]).is_file()
        )


    def test_reject_missing_success_status(self):
        completed = self.completed_process()

        completed.stdout = (
            completed.stdout.replace(
                "Status: Success\n",
                ""
            )
        )

        with patch.object(
            validator.subprocess,
            "run",
            return_value=completed
        ):
            result = self.inspect()

        self.assertEqual(
            result["status"],
            "failed"
        )

        self.assertIn(
            "Missing successful loader status",
            result["error"]
        )


    def test_reject_unexpected_profile(self):
        completed = self.completed_process(
            profile="unexpected-profile"
        )

        with patch.object(
            validator.subprocess,
            "run",
            return_value=completed
        ):
            result = self.inspect()

        self.assertEqual(
            result["status"],
            "failed"
        )

        self.assertIn(
            "Unexpected schema profile",
            result["error"]
        )


    def test_inspection_timeout_preserves_partial_log(self):
        error = subprocess.TimeoutExpired(
            cmd=["reclone"],
            timeout=validator.INSPECTION_TIMEOUT,
            output=b"Partial inspection output"
        )

        with patch.object(
            validator.subprocess,
            "run",
            side_effect=error
        ):
            result = self.inspect()

        self.assertEqual(
            result["status"],
            "failed"
        )

        self.assertIn(
            "inspection exceeded",
            result["error"]
        )

        self.assertEqual(
            Path(result["log_path"]).read_bytes(),
            b"Partial inspection output"
        )


    # Aggregated cross-game reports.

    def test_summary_aggregation(self):
        results = [
            {
                "status": "passed",
                "unknown_tokens": {},
            },
            {
                "status": "loaded_with_unknown_tokens",
                "unknown_tokens": {
                    "FutureType": 2,
                },
            },
            {
                "status": "loaded_with_unknown_tokens",
                "unknown_tokens": {
                    "FutureType": 3,
                    "OtherType": 1,
                },
            },
            {
                "status": "failed",
                "unknown_tokens": {},
            },
        ]

        summary = validator.summarize_results(
            results
        )

        self.assertEqual(summary["schema_count"], 4)
        self.assertEqual(summary["passed_count"], 1)
        self.assertEqual(summary["failed_count"], 1)

        self.assertEqual(
            summary["loaded_with_unknown_tokens_count"],
            2
        )

        self.assertEqual(
            summary["unique_unknown_token_count"],
            2
        )

        self.assertEqual(
            summary["unknown_token_occurrences"],
            6
        )

        self.assertEqual(
            summary["unknown_tokens"],
            {
                "FutureType": 5,
                "OtherType": 1,
            }
        )


    def test_generate_validation_report(self):
        with patch.object(
            validator.subprocess,
            "run",
            return_value=self.completed_process()
        ):
            exit_code, stdout, stderr = (
                self.execute_main()
            )

        self.assertEqual(exit_code, 0, stderr)

        report_path = (
            self.report_directory
            / "loader-validation.json"
        )

        report = json.loads(
            report_path.read_text(
                encoding="utf-8"
            )
        )

        self.assertEqual(
            report["summary"]["passed_count"],
            1
        )

        self.assertEqual(
            report["summary"]["failed_count"],
            0
        )

        self.assertEqual(
            report["schemas"][0]["schema_id"],
            "test-schema"
        )


    def test_allow_unknown_tokens_in_research_mode(self):
        completed = self.completed_process(
            make_statistics(unknown=1),
            unknown_tokens=("FutureType",)
        )

        with patch.object(
            validator.subprocess,
            "run",
            return_value=completed
        ):
            exit_code, stdout, stderr = (
                self.execute_main()
            )

        self.assertEqual(exit_code, 0, stderr)


    def test_require_complete_recognition(self):
        completed = self.completed_process(
            make_statistics(unknown=1),
            unknown_tokens=("FutureType",)
        )

        with patch.object(
            validator.subprocess,
            "run",
            return_value=completed
        ):
            exit_code, stdout, stderr = (
                self.execute_main(
                    "--require-complete-recognition"
                )
            )

        self.assertEqual(exit_code, 1)

        self.assertIn(
            "Complete token recognition required",
            stderr
        )

        self.assertTrue(
            (
                self.report_directory
                / "loader-validation.json"
            ).is_file()
        )


    def test_failed_schema_produces_failure_report(self):
        self.schema_path.write_bytes(
            b"corrupted"
        )

        with patch.object(
            validator.subprocess,
            "run"
        ) as process:
            exit_code, stdout, stderr = (
                self.execute_main()
            )

        process.assert_not_called()

        self.assertEqual(exit_code, 1)

        report = json.loads(
            (
                self.report_directory
                / "loader-validation.json"
            ).read_text(encoding="utf-8")
        )

        self.assertEqual(
            report["summary"]["failed_count"],
            1
        )


    def test_reject_unknown_schema_selection(self):
        with patch.object(
            validator.subprocess,
            "run"
        ) as process:
            exit_code, stdout, stderr = (
                self.execute_main(
                    "--schema",
                    "missing-schema"
                )
            )

        process.assert_not_called()

        self.assertEqual(exit_code, 1)

        self.assertIn(
            "Unknown schema IDs",
            stderr
        )


    def test_reject_missing_executable(self):
        self.executable.unlink()

        with patch.object(
            validator.subprocess,
            "run"
        ) as process:
            exit_code, stdout, stderr = (
                self.execute_main()
            )

        process.assert_not_called()

        self.assertEqual(exit_code, 1)

        self.assertIn(
            "REClone executable not found",
            stderr
        )


    def test_reject_report_directory_collision(self):
        with patch.object(
            validator.subprocess,
            "run"
        ) as process:
            exit_code, stdout, stderr = (
                self.execute_main(
                    "--output",
                    str(self.schema_directory)
                )
            )

        process.assert_not_called()

        self.assertEqual(exit_code, 1)

        self.assertIn(
            "Report directory must differ",
            stderr
        )


if __name__ == "__main__":
    unittest.main(verbosity=2)
