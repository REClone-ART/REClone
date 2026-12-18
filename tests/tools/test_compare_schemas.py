import copy
import csv
import io
import json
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

import compare_schemas as comparison
import download_schemas as downloader


def make_field(
    name,
    token,
    original_type="",
    size=4,
    alignment=4,
    is_array=False,
    is_native=False
):
    return {
        "name": name,
        "type": token,
        "original_type": original_type,
        "size": size,
        "align": alignment,
        "array": is_array,
        "native": is_native,
    }


def make_class(name, fields):
    return {
        "name": name,
        "crc": "1234",
        "fields": fields,
    }


class SchemaComparisonTests(unittest.TestCase):

    def test_repeated_field_names_preserve_positions(self):
        field = make_field("EchoPrevRate", "F32")
        schema = {
            "a": make_class("Tone", [field, make_field("echoPrevRate", "F32"), field, field]),
            "b": make_class("Other", [field, make_field("", "U32"), make_field("", "U32")]),
        }
        inventory = comparison.analyze_schema("test", schema)
        self.assertEqual(inventory.field_count, 7)
        self.assertEqual(inventory.repeated_fields, [{
            "class_id": "a", "class_name": "Tone", "field_name": "EchoPrevRate",
            "ordinals": [0, 2, 3],
        }])

    def setUp(self):
        temporary_directory = tempfile.TemporaryDirectory()

        self.addCleanup(
            temporary_directory.cleanup
        )

        self.root = Path(
            temporary_directory.name
        )

        self.schema_directory = self.root / "schemas"

        self.report_directory = self.root / "reports"

        self.manifest_path = self.root / "manifest.json"

        self.schema_directory.mkdir()

        self.left = {
            "1000": make_class(
                "via.Shared",
                [
                    make_field(
                        "Value",
                        "U32",
                        "System.UInt32"
                    ),
                    make_field(
                        "Box",
                        "LineSegment",
                        "via.OBB",
                        80,
                        16
                    ),
                    make_field(
                        "BoxArray",
                        "LineSegment",
                        "via.OBB",
                        80,
                        16,
                        is_array=True
                    ),
                    make_field(
                        "UnknownData",
                        "Data",
                        size=16,
                        is_native=True
                    ),
                ]
            ),
            "2000": make_class("", []),
        }

        self.right = {
            "1000": make_class(
                "via.Shared",
                [
                    make_field(
                        "Value",
                        "U32",
                        "System.UInt32"
                    ),
                    make_field(
                        "Box",
                        "OBB",
                        "via.OBB",
                        80,
                        16
                    ),
                ]
            ),
            "3000": make_class(
                "via.RightOnly",
                [
                    make_field(
                        "Position",
                        "Vec3",
                        "via.vec3",
                        12,
                        4
                    )
                ]
            ),
        }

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

        self.left_entry = self.write_schema(
            "left",
            self.left
        )

        self.right_entry = self.write_schema(
            "right",
            self.right
        )

        self.manifest = {
            "manifest_version": 1,
            "sources": {
                "test-source": self.source,
            },
            "schemas": [
                self.left_entry,
                self.right_entry,
            ],
        }

        self.manifest_path.write_text(
            json.dumps(self.manifest),
            encoding="utf-8"
        )


    def write_schema(self, schema_id, schema):
        data = (
            json.dumps(schema, indent=4) + "\n"
        ).encode("utf-8")

        filename = f"{schema_id}.json"

        path = self.schema_directory / filename

        path.write_bytes(data)

        hashes = downloader.calculate_hashes(data)

        return {
            "id": schema_id,
            "game": "Synthetic test game",
            "variant": schema_id,
            "source": "test-source",
            "filename": filename,
            "git_blob_sha1": hashes["git_blob_sha1"],
            "sha256": hashes["sha256"],
            "profile": "unspecified",
            "validation_status": "pending",
            "expected_statistics": None,
        }


    def inventories(self):
        return [
            comparison.analyze_schema(
                "left",
                self.left
            ),
            comparison.analyze_schema(
                "right",
                self.right
            ),
        ]


    def execute_main(self, *arguments):
        argv = [
            "compare_schemas.py",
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
            exit_code = comparison.main()

        return (
            exit_code,
            stdout.getvalue(),
            stderr.getvalue()
        )


    def read_csv(self, filename):
        path = self.report_directory / filename

        with path.open(
            encoding="utf-8",
            newline=""
        ) as stream:
            return list(csv.DictReader(stream))


    # Schema inventory tests.

    def test_inventory_statistics(self):
        inventory = comparison.analyze_schema(
            "left",
            self.left
        )

        self.assertEqual(inventory.class_count, 2)
        self.assertEqual(inventory.named_class_count, 1)
        self.assertEqual(inventory.unnamed_class_count, 1)
        self.assertEqual(inventory.field_count, 4)
        self.assertEqual(inventory.array_field_count, 1)
        self.assertEqual(inventory.native_field_count, 1)
        self.assertEqual(inventory.opaque_data_count, 1)

        self.assertEqual(
            inventory.missing_original_type_count,
            1
        )

        self.assertEqual(
            dict(inventory.token_counts),
            {
                "U32": 1,
                "LineSegment": 2,
                "Data": 1,
            }
        )


    def test_metadata_signature(self):
        definition = self.left["1000"]["fields"][2]

        signature = comparison.metadata_signature(
            definition
        )

        self.assertEqual(
            signature,
            (
                "LineSegment",
                "via.OBB",
                80,
                16,
                True,
                False,
            )
        )


    def test_metadata_defaults(self):
        definition = {
            "name": "Unknown",
            "type": "Data",
            "size": 8,
            "align": 4,
        }

        self.assertEqual(
            comparison.metadata_signature(definition),
            ("Data", "", 8, 4, False, False)
        )


    def test_metadata_examples(self):
        inventory = comparison.analyze_schema(
            "left",
            self.left
        )

        signature = (
            "LineSegment",
            "via.OBB",
            80,
            16,
            True,
            False,
        )

        self.assertEqual(
            inventory.metadata_examples[signature],
            (
                "00001000",
                "via.Shared",
                2,
                "BoxArray",
            )
        )


    def test_preserve_original_metadata(self):
        original = copy.deepcopy(self.left)

        comparison.analyze_schema(
            "left",
            self.left
        )

        self.assertEqual(
            self.left,
            original
        )


    def test_duplicate_class_name_tracking(self):
        schema = {
            "1000": make_class("via.Duplicate", []),
            "2000": make_class("via.Duplicate", []),
        }

        inventory = comparison.analyze_schema(
            "duplicate",
            schema
        )

        self.assertEqual(inventory.class_count, 2)

        self.assertEqual(
            inventory.duplicate_class_names,
            {"via.Duplicate"}
        )

        self.assertEqual(
            len(inventory.class_names),
            1
        )


    def test_multiple_unnamed_classes(self):
        schema = {
            "1000": make_class("", []),
            "2000": make_class("", []),
        }

        inventory = comparison.analyze_schema(
            "unnamed",
            schema
        )

        self.assertEqual(
            inventory.unnamed_class_count,
            2
        )

        self.assertEqual(
            inventory.duplicate_class_names,
            set()
        )

        self.assertEqual(
            inventory.class_names,
            set()
        )


    # Input validation tests.

    def test_reject_duplicate_json_keys(self):
        with self.assertRaisesRegex(
            ValueError,
            "Duplicate JSON key"
        ):
            json.loads(
                '{"1000": {}, "1000": {}}',
                object_pairs_hook=(
                    comparison.reject_duplicate_keys
                )
            )


    def test_reject_duplicate_numeric_class_ids(self):
        schema = {
            "a": make_class("via.First", []),
            "0000000A": make_class("via.Second", []),
        }

        with self.assertRaisesRegex(
            ValueError,
            "Duplicate numeric"
        ):
            comparison.analyze_schema(
                "duplicate",
                schema
            )


    def test_reject_invalid_class_ids(self):
        for value in ("", "xyz", "100000000", "-1"):
            with self.subTest(value=value):
                with self.assertRaises(ValueError):
                    comparison.parse_class_id(value)


    def test_reject_invalid_schema_root(self):
        with self.assertRaisesRegex(
            ValueError,
            "Expected a JSON object"
        ):
            comparison.analyze_schema(
                "invalid",
                []
            )


    def test_reject_invalid_field_array(self):
        schema = {
            "1000": make_class(
                "via.Invalid",
                {}
            )
        }

        with self.assertRaisesRegex(
            ValueError,
            "Invalid field array"
        ):
            comparison.analyze_schema(
                "invalid",
                schema
            )


    def test_reject_empty_serialized_token(self):
        with self.assertRaisesRegex(
            ValueError,
            "Empty serialized type token"
        ):
            comparison.metadata_signature(
                make_field("Invalid", "")
            )


    def test_reject_invalid_sizes(self):
        for value in (-1, True, 1.5, 0x100000000):
            with self.subTest(value=value):
                definition = make_field(
                    "Invalid",
                    "U32",
                    size=value
                )

                with self.assertRaisesRegex(
                    ValueError,
                    "Field size"
                ):
                    comparison.metadata_signature(
                        definition
                    )


    def test_reject_invalid_alignment(self):
        definition = make_field(
            "Invalid",
            "U32",
            alignment=-1
        )

        with self.assertRaisesRegex(
            ValueError,
            "Field alignment"
        ):
            comparison.metadata_signature(
                definition
            )


    def test_reject_invalid_serialization_flags(self):
        for flag in ("array", "native"):
            with self.subTest(flag=flag):
                definition = make_field(
                    "Invalid",
                    "U32"
                )

                definition[flag] = 1

                with self.assertRaisesRegex(
                    ValueError,
                    "must be a Boolean"
                ):
                    comparison.metadata_signature(
                        definition
                    )


    # Pairwise comparison tests.

    def test_pairwise_comparison(self):
        left, right = self.inventories()

        result = comparison.compare_inventories(
            left,
            right
        )

        self.assertEqual(
            result["shared_tokens"],
            ["U32"]
        )

        self.assertEqual(
            result["left_only_tokens"],
            ["Data", "LineSegment"]
        )

        self.assertEqual(
            result["right_only_tokens"],
            ["OBB", "Vec3"]
        )

        self.assertEqual(
            result["shared_metadata_signatures"],
            1
        )

        self.assertEqual(
            result["left_only_metadata_signatures"],
            3
        )

        self.assertEqual(
            result["right_only_metadata_signatures"],
            2
        )

        self.assertEqual(
            result["shared_numeric_class_ids"],
            1
        )

        self.assertEqual(
            result["shared_class_names"],
            1
        )

        self.assertEqual(
            result["right_only_class_names"],
            1
        )


    def test_original_type_variations(self):
        variations = (
            comparison.find_original_type_variations(
                self.inventories()
            )
        )

        self.assertEqual(len(variations), 1)

        variation = variations[0]

        self.assertEqual(
            variation["original_type"],
            "via.OBB"
        )

        self.assertEqual(
            variation["serialized_tokens"],
            ["LineSegment", "OBB"]
        )

        self.assertEqual(
            variation["schema_count"],
            2
        )

        self.assertEqual(
            variation["schemas"],
            {
                "left": {"LineSegment": 2},
                "right": {"OBB": 1},
            }
        )


    def test_single_schema_has_no_cross_game_variations(self):
        left, _ = self.inventories()

        self.assertEqual(
            comparison.find_original_type_variations(
                [left]
            ),
            []
        )


    def test_identical_token_sets_are_not_variations(self):
        left = comparison.analyze_schema(
            "left",
            self.left
        )

        right = comparison.analyze_schema(
            "right",
            self.left
        )

        self.assertEqual(
            comparison.find_original_type_variations(
                [left, right]
            ),
            []
        )


    # File integrity and provenance tests.

    def test_load_verified_inventory(self):
        inventory, hashes = (
            comparison.load_verified_inventory(
                self.left_entry,
                self.schema_directory
            )
        )

        self.assertEqual(inventory.field_count, 4)

        self.assertEqual(
            hashes["git_blob_sha1"],
            self.left_entry["git_blob_sha1"]
        )

        self.assertEqual(
            hashes["sha256"],
            self.left_entry["sha256"]
        )


    def test_reject_modified_schema_file(self):
        path = self.schema_directory / "left.json"

        path.write_bytes(b"modified")

        with self.assertRaisesRegex(
            ValueError,
            "Git blob hash mismatch"
        ):
            comparison.load_verified_inventory(
                self.left_entry,
                self.schema_directory
            )


    # Generated report tests.

    def test_generate_complete_reports(self):
        report = comparison.generate_reports(
            self.report_directory,
            self.inventories(),
            []
        )

        self.assertEqual(report["schema_count"], 2)

        self.assertEqual(
            report["pairwise_comparison_count"],
            1
        )

        self.assertEqual(
            report["original_type_variation_count"],
            1
        )

        expected_files = {
            "schema-summary.csv",
            "token-matrix.csv",
            "metadata-matrix.csv",
            "metadata-examples.csv",
            "original-type-variations.csv",
            "schema-comparison.json",
        }

        actual_files = {
            path.name
            for path in self.report_directory.iterdir()
        }

        self.assertEqual(
            actual_files,
            expected_files
        )


    def test_token_matrix(self):
        comparison.generate_reports(
            self.report_directory,
            self.inventories(),
            []
        )

        rows = self.read_csv("token-matrix.csv")

        indexed = {
            row["serialized_type"]: row
            for row in rows
        }

        self.assertEqual(indexed["U32"]["left"], "1")
        self.assertEqual(indexed["U32"]["right"], "1")

        self.assertEqual(
            indexed["LineSegment"]["left"],
            "2"
        )

        self.assertEqual(
            indexed["LineSegment"]["right"],
            "0"
        )

        self.assertEqual(indexed["OBB"]["right"], "1")


    def test_metadata_matrix(self):
        comparison.generate_reports(
            self.report_directory,
            self.inventories(),
            []
        )

        rows = self.read_csv("metadata-matrix.csv")

        box_rows = [
            row for row in rows
            if row["serialized_type"] == "LineSegment"
        ]

        self.assertEqual(len(box_rows), 2)

        self.assertEqual(
            {row["is_array"] for row in box_rows},
            {"True", "False"}
        )

        self.assertEqual(
            sum(int(row["left"]) for row in box_rows),
            2
        )


    def test_metadata_example_report(self):
        comparison.generate_reports(
            self.report_directory,
            self.inventories(),
            []
        )

        rows = self.read_csv("metadata-examples.csv")

        box_array = next(
            row for row in rows
            if row["example_field_name"] == "BoxArray"
        )

        self.assertEqual(
            box_array["schema_id"],
            "left"
        )

        self.assertEqual(
            box_array["example_class_id"],
            "00001000"
        )

        self.assertEqual(
            box_array["example_field_index"],
            "2"
        )


    def test_original_type_variation_report(self):
        comparison.generate_reports(
            self.report_directory,
            self.inventories(),
            []
        )

        rows = self.read_csv(
            "original-type-variations.csv"
        )

        self.assertEqual(len(rows), 2)

        self.assertEqual(
            {row["original_type"] for row in rows},
            {"via.OBB"}
        )

        self.assertEqual(
            {row["serialized_type"] for row in rows},
            {"LineSegment", "OBB"}
        )


    def test_reject_empty_inventory_list(self):
        with self.assertRaisesRegex(
            ValueError,
            "No schema inventories available"
        ):
            comparison.generate_reports(
                self.report_directory,
                [],
                []
            )


    # Command-line integration tests.

    def test_complete_comparison_command(self):
        exit_code, stdout, stderr = self.execute_main()

        self.assertEqual(exit_code, 0, stderr)

        self.assertIn(
            "Compared schemas: 2",
            stdout
        )

        self.assertIn(
            "Pairwise comparisons: 1",
            stdout
        )

        report_path = (
            self.report_directory
            / "schema-comparison.json"
        )

        report = json.loads(
            report_path.read_text(encoding="utf-8")
        )

        self.assertEqual(len(report["provenance"]), 2)

        for entry in report["provenance"]:
            self.assertTrue(entry["git_blob_verified"])
            self.assertTrue(entry["sha256_verified"])


    def test_select_one_schema(self):
        exit_code, stdout, stderr = self.execute_main(
            "--schema",
            "left"
        )

        self.assertEqual(exit_code, 0, stderr)

        self.assertIn(
            "Compared schemas: 1",
            stdout
        )

        self.assertIn(
            "Pairwise comparisons: 0",
            stdout
        )


    def test_reject_unknown_schema_selection(self):
        exit_code, stdout, stderr = self.execute_main(
            "--schema",
            "missing"
        )

        self.assertEqual(exit_code, 1)

        self.assertIn(
            "Unknown schema IDs",
            stderr
        )

        self.assertFalse(
            self.report_directory.exists()
        )


    def test_reject_report_directory_collision(self):
        exit_code, stdout, stderr = self.execute_main(
            "--output",
            str(self.schema_directory)
        )

        self.assertEqual(exit_code, 1)

        self.assertIn(
            "Report directory must differ",
            stderr
        )


    def test_reject_missing_schema_file(self):
        path = self.schema_directory / "right.json"

        path.unlink()

        exit_code, stdout, stderr = self.execute_main()

        self.assertEqual(exit_code, 1)

        self.assertIn(
            "Schema comparison failed",
            stderr
        )

        self.assertFalse(
            self.report_directory.exists()
        )


    def test_integrity_failure_prevents_reports(self):
        path = self.schema_directory / "right.json"

        path.write_bytes(b"invalid")

        exit_code, stdout, stderr = self.execute_main()

        self.assertEqual(exit_code, 1)

        self.assertIn(
            "Git blob hash mismatch",
            stderr
        )

        self.assertFalse(
            self.report_directory.exists()
        )


if __name__ == "__main__":
    unittest.main(verbosity=2)
