import argparse
import csv
import json
import sys

from collections import Counter, defaultdict
from dataclasses import dataclass, field
from itertools import combinations
from pathlib import Path

from schema_document import parse_class_id, read_classes, reject_duplicate_keys
from download_schemas import (
    DEFAULT_MANIFEST,
    DEFAULT_OUTPUT,
    load_manifest,
    read_cached_schema,
    verify_schema,
    validation_path,
    atomic_write,
)


DEFAULT_REPORT_DIRECTORY = Path(
    "validation/comparison"
)


@dataclass
class SchemaInventory:
    schema_id: str

    class_count: int = 0

    named_class_count: int = 0

    unnamed_class_count: int = 0

    field_count: int = 0

    array_field_count: int = 0

    native_field_count: int = 0

    opaque_data_count: int = 0

    missing_original_type_count: int = 0

    token_counts: Counter = field(
        default_factory=Counter
    )

    metadata_counts: Counter = field(
        default_factory=Counter
    )

    class_names: set = field(
        default_factory=set
    )

    class_ids: set = field(
        default_factory=set
    )

    # A name only has meaning within a class. Never collapse its ordinals.
    repeated_fields: list = field(default_factory=list)

    duplicate_class_names: set = field(
        default_factory=set
    )

    original_type_tokens: dict = field(
        default_factory=lambda: defaultdict(Counter)
    )

    metadata_examples: dict = field(
        default_factory=dict
    )


def require_string(value, label):
    if not isinstance(value, str):
        raise ValueError(
            f"{label} must be a string"
        )

    return value


def require_unsigned(value, label):
    if (
        type(value) is not int
        or value < 0
        or value > 0xFFFFFFFF
    ):
        raise ValueError(
            f"{label} must be an unsigned "
            "32-bit integer"
        )

    return value


def require_boolean(value, label):
    if type(value) is not bool:
        raise ValueError(
            f"{label} must be a Boolean"
        )

    return value


def metadata_signature(field_definition):
    token = require_string(
        field_definition["type"],
        "Serialized type"
    )

    if not token:
        raise ValueError(
            "Empty serialized type token"
        )

    original_type = require_string(
        field_definition.get(
            "original_type",
            ""
        ),
        "Original type"
    )

    size = require_unsigned(
        field_definition["size"],
        "Field size"
    )

    alignment = require_unsigned(
        field_definition["align"],
        "Field alignment"
    )

    is_array = require_boolean(
        field_definition.get(
            "array",
            False
        ),
        "Array flag"
    )

    is_native = require_boolean(
        field_definition.get(
            "native",
            False
        ),
        "Native flag"
    )

    return (
        token,
        original_type,
        size,
        alignment,
        is_array,
        is_native,
    )


def analyze_schema(schema_id, schema):
    if not isinstance(schema, dict):
        raise ValueError(
            f"{schema_id}: Expected a JSON object"
        )

    inventory = SchemaInventory(
        schema_id=schema_id
    )

    for raw_id, definition in schema.items():
        class_id = parse_class_id(raw_id)

        if class_id in inventory.class_ids:
            raise ValueError(
                f"{schema_id}: Duplicate numeric "
                f"class ID: {raw_id}"
            )

        inventory.class_ids.add(
            class_id
        )

        if not isinstance(definition, dict):
            raise ValueError(
                f"{schema_id}: Invalid class definition"
            )

        class_name = require_string(
            definition["name"],
            "Class name"
        )

        fields = definition["fields"]

        if not isinstance(fields, list):
            raise ValueError(
                f"{schema_id}: Invalid field array "
                f"in class {raw_id}"
            )

        inventory.class_count += 1

        if class_name:
            inventory.named_class_count += 1

            if class_name in inventory.class_names:
                inventory.duplicate_class_names.add(
                    class_name
                )

            inventory.class_names.add(
                class_name
            )

        else:
            inventory.unnamed_class_count += 1

        positions = {}
        for field_index, definition_field in enumerate(
            fields
        ):
            if not isinstance(definition_field, dict):
                raise ValueError(
                    f"{schema_id}: Invalid field "
                    f"in class {raw_id}"
                )

            field_name = require_string(
                definition_field["name"],
                "Field name"
            )

            if field_name:
                positions.setdefault(field_name, []).append(field_index)
            signature = metadata_signature(
                definition_field
            )

            (
                token,
                original_type,
                size,
                alignment,
                is_array,
                is_native
            ) = signature

            inventory.field_count += 1

            inventory.token_counts[token] += 1

            inventory.metadata_counts[
                signature
            ] += 1

            inventory.metadata_examples.setdefault(
                signature,
                (
                    f"{class_id:08X}",
                    class_name,
                    field_index,
                    field_name,
                )
            )

            if is_array:
                inventory.array_field_count += 1

            if is_native:
                inventory.native_field_count += 1

            if token == "Data":
                inventory.opaque_data_count += 1

            if not original_type:
                inventory.missing_original_type_count += 1

            else:
                inventory.original_type_tokens[
                    original_type
                ][token] += 1

        for name, ordinals in positions.items():
            if len(ordinals) > 1:
                inventory.repeated_fields.append({
                    "class_id": raw_id, "class_name": class_name,
                    "field_name": name, "ordinals": ordinals,
                })

    return inventory


def load_verified_inventory(
    schema_entry,
    schema_directory,
    metadata_format="re_rsz_json",
):
    path = (
        schema_directory
        / schema_entry["filename"]
    )

    data = read_cached_schema(path)

    hashes = verify_schema(
        data,
        schema_entry
    )

    schema = read_classes(
        data, metadata_format,
        research=schema_entry.get("validation_status") == "experimental",
    )

    inventory = analyze_schema(
        schema_entry["id"],
        schema
    )

    return inventory, hashes


def inventory_summary(inventory):
    return {
        "schema_id": inventory.schema_id,
        "class_count": inventory.class_count,
        "named_class_count": (
            inventory.named_class_count
        ),
        "unnamed_class_count": (
            inventory.unnamed_class_count
        ),
        "unique_class_names": len(
            inventory.class_names
        ),
        "duplicate_class_names": len(
            inventory.duplicate_class_names
        ),
        "field_count": inventory.field_count,
        "array_field_count": (
            inventory.array_field_count
        ),
        "native_field_count": (
            inventory.native_field_count
        ),
        "opaque_data_count": (
            inventory.opaque_data_count
        ),
        "missing_original_type_count": (
            inventory.missing_original_type_count
        ),
        "unique_serialized_tokens": len(
            inventory.token_counts
        ),
        "unique_metadata_signatures": len(
            inventory.metadata_counts
        ),
    }


def compare_inventories(left, right):
    left_tokens = set(
        left.token_counts
    )

    right_tokens = set(
        right.token_counts
    )

    left_signatures = set(
        left.metadata_counts
    )

    right_signatures = set(
        right.metadata_counts
    )

    return {
        "left_schema": left.schema_id,
        "right_schema": right.schema_id,

        "shared_tokens": sorted(
            left_tokens & right_tokens
        ),

        "left_only_tokens": sorted(
            left_tokens - right_tokens
        ),

        "right_only_tokens": sorted(
            right_tokens - left_tokens
        ),

        "shared_metadata_signatures": len(
            left_signatures & right_signatures
        ),

        "left_only_metadata_signatures": len(
            left_signatures - right_signatures
        ),

        "right_only_metadata_signatures": len(
            right_signatures - left_signatures
        ),

        "shared_numeric_class_ids": len(
            left.class_ids & right.class_ids
        ),

        "shared_class_names": len(
            left.class_names & right.class_names
        ),

        "left_only_class_names": len(
            left.class_names - right.class_names
        ),

        "right_only_class_names": len(
            right.class_names - left.class_names
        ),
    }


def find_original_type_variations(inventories):
    combined = defaultdict(dict)

    for inventory in inventories:
        for original_type, tokens in (
            inventory.original_type_tokens.items()
        ):
            combined[original_type][
                inventory.schema_id
            ] = dict(
                sorted(tokens.items())
            )

    variations = []

    for original_type, schemas in sorted(
        combined.items()
    ):
        # A cross-schema variation must occur
        # in at least two separate schemas.

        if len(schemas) < 2:
            continue

        token_sets = {
            frozenset(tokens)
            for tokens in schemas.values()
        }

        if len(token_sets) <= 1:
            continue

        all_tokens = sorted({
            token
            for tokens in schemas.values()
            for token in tokens
        })

        variations.append({
            "original_type": original_type,
            "serialized_tokens": all_tokens,
            "schema_count": len(schemas),
            "schemas": schemas,
        })

    return variations


def write_csv(path, headers, rows):
    path.parent.mkdir(
        parents=True,
        exist_ok=True
    )

    with path.open(
        "w",
        encoding="utf-8",
        newline=""
    ) as stream:
        writer = csv.writer(stream)

        writer.writerow(headers)

        writer.writerows(rows)


def write_json(path, value):
    data = (
        json.dumps(
            value,
            indent=4,
            ensure_ascii=False
        )
        + "\n"
    ).encode("utf-8")

    atomic_write(path, data)


def write_summary_report(
    directory,
    inventories
):
    summaries = [
        inventory_summary(inventory)
        for inventory in inventories
    ]

    headers = list(
        summaries[0].keys()
    )

    write_csv(
        directory / "schema-summary.csv",
        headers,
        (
            [
                summary[key]
                for key in headers
            ]
            for summary in summaries
        )
    )


def write_token_matrix(
    directory,
    inventories
):
    tokens = sorted({
        token
        for inventory in inventories
        for token in inventory.token_counts
    })

    headers = [
        "serialized_type",
        *[
            inventory.schema_id
            for inventory in inventories
        ],
    ]

    rows = (
        [
            token,
            *[
                inventory.token_counts[token]
                for inventory in inventories
            ],
        ]
        for token in tokens
    )

    write_csv(
        directory / "token-matrix.csv",
        headers,
        rows
    )


def write_metadata_matrix(
    directory,
    inventories
):
    signatures = sorted({
        signature
        for inventory in inventories
        for signature in inventory.metadata_counts
    })

    headers = [
        "serialized_type",
        "original_type",
        "size",
        "alignment",
        "is_array",
        "is_native",
        *[
            inventory.schema_id
            for inventory in inventories
        ],
    ]

    rows = (
        [
            *signature,
            *[
                inventory.metadata_counts[
                    signature
                ]
                for inventory in inventories
            ],
        ]
        for signature in signatures
    )

    write_csv(
        directory / "metadata-matrix.csv",
        headers,
        rows
    )


def write_metadata_examples(
    directory,
    inventories
):
    headers = [
        "schema_id",
        "serialized_type",
        "original_type",
        "size",
        "alignment",
        "is_array",
        "is_native",
        "count",
        "example_class_id",
        "example_class_name",
        "example_field_index",
        "example_field_name",
    ]

    rows = (
        [
            inventory.schema_id,
            *signature,
            inventory.metadata_counts[signature],
            *inventory.metadata_examples[signature],
        ]
        for inventory in inventories
        for signature in sorted(
            inventory.metadata_counts
        )
    )

    write_csv(
        directory / "metadata-examples.csv",
        headers,
        rows
    )


def write_variation_report(
    directory,
    variations
):
    headers = [
        "original_type",
        "schema_id",
        "serialized_type",
        "count",
    ]

    rows = (
        [
            variation["original_type"],
            schema_id,
            token,
            count,
        ]
        for variation in variations
        for schema_id, tokens in sorted(
            variation["schemas"].items()
        )
        for token, count in sorted(
            tokens.items()
        )
    )

    write_csv(
        directory / "original-type-variations.csv",
        headers,
        rows
    )


def generate_reports(
    directory,
    inventories,
    provenance
):
    if not inventories:
        raise ValueError(
            "No schema inventories available"
        )

    directory.mkdir(
        parents=True,
        exist_ok=True
    )

    comparisons = [
        compare_inventories(left, right)
        for left, right in combinations(
            inventories,
            2
        )
    ]

    variations = find_original_type_variations(
        inventories
    )

    write_summary_report(
        directory,
        inventories
    )

    write_token_matrix(
        directory,
        inventories
    )

    write_metadata_matrix(
        directory,
        inventories
    )

    write_metadata_examples(
        directory,
        inventories
    )

    write_variation_report(
        directory,
        variations
    )

    report = {
        "report_version": 1,

        "schema_count": len(inventories),

        "pairwise_comparison_count": len(
            comparisons
        ),

        "original_type_variation_count": len(
            variations
        ),

        "provenance": provenance,

        "schemas": [
            inventory_summary(inventory)
            for inventory in inventories
        ],

        "repeated_field_names": {
            item.schema_id: item.repeated_fields for item in inventories
        },

        "pairwise_comparisons": comparisons,

        "original_type_variations": variations,

        "limitations": [
            (
                "Metadata equality does not establish "
                "binary layout compatibility."
            ),
            (
                "Shared class names or numeric IDs "
                "do not establish identical runtime types."
            ),
            (
                "Different serialized tokens are "
                "research candidates, not automatic "
                "type corrections."
            ),
            (
                "Generic Data fields remain opaque."
            ),
        ],
    }

    write_json(
        directory / "schema-comparison.json",
        report
    )

    return report


def print_inventory(inventory):
    print(
        f"\n[{inventory.schema_id}]"
    )

    for label, value in (
        inventory_summary(inventory).items()
    ):
        if label == "schema_id":
            continue

        print(
            f"  {label}: {value}"
        )


def main():
    parser = argparse.ArgumentParser(
        description=(
            "Compare verified RSZ metadata "
            "across multiple RE Engine games"
        )
    )

    parser.add_argument(
        "--manifest",
        type=Path,
        default=DEFAULT_MANIFEST
    )

    parser.add_argument(
        "--schemas",
        type=Path,
        help="Directory containing verified schemas"
    )

    parser.add_argument(
        "--output",
        type=Path,
    )

    parser.add_argument(
        "--schema",
        action="append",
        help="Select specific schema IDs"
    )

    args = parser.parse_args()

    try:
        manifest = load_manifest(
            args.manifest
        )

        args.schemas = validation_path(manifest, args.schemas, DEFAULT_OUTPUT)
        args.output = validation_path(manifest, args.output, DEFAULT_REPORT_DIRECTORY)
        entries = manifest["schemas"]

        if args.schema:
            requested = set(
                args.schema
            )

            available = {
                entry["id"]
                for entry in entries
            }

            unknown = requested - available

            if unknown:
                raise ValueError(
                    "Unknown schema IDs: "
                    + ", ".join(sorted(unknown))
                )

            entries = [
                entry
                for entry in entries
                if entry["id"] in requested
            ]

        if args.output.resolve() == args.schemas.resolve():
            raise ValueError(
                "Report directory must differ "
                "from schema directory"
            )

        report_names = (
            "schema-summary.csv",
            "token-matrix.csv",
            "metadata-matrix.csv",
            "metadata-examples.csv",
            "original-type-variations.csv",
            "schema-comparison.json",
        )

        protected_paths = {
            args.manifest.resolve(),
            *(
                (
                    args.schemas / entry["filename"]
                ).resolve()
                for entry in manifest["schemas"]
            ),
        }

        for name in report_names:
            report_path = (
                args.output / name
            ).resolve()

            if report_path in protected_paths:
                raise ValueError(
                    f"Report path conflict: {report_path}"
                )

        inventories = []

        provenance = []

        print(
            "REClone Cross-Game RSZ Schema Comparison"
        )

        print(
            f"Selected schemas: {len(entries)}"
        )

        for entry in entries:
            source = manifest["sources"][entry["source"]]
            inventory, hashes = load_verified_inventory(
                entry, args.schemas, source["metadata_format"]
            )

            inventories.append(
                inventory
            )

            provenance.append({
                "schema_id": entry["id"],
                "repository": source["repository"],
                "revision": source["revision"],
                "metadata_format": source["metadata_format"],
                "filename": entry["filename"],
                "git_blob_sha1": hashes["git_blob_sha1"],
                "git_blob_verified": True,
                "sha256": hashes["sha256"],
                "sha256_verified": (
                    entry.get("sha256") is not None
                ),
                "size_bytes": hashes["size_bytes"],
            })

            print_inventory(
                inventory
            )

        report = generate_reports(
            args.output,
            inventories,
            provenance
        )

        print(
            "\nCross-game comparison completed."
        )

        print(
            f"Compared schemas: "
            f"{report['schema_count']}"
        )

        print(
            f"Pairwise comparisons: "
            f"{report['pairwise_comparison_count']}"
        )

        print(
            f"Original type variations: "
            f"{report['original_type_variation_count']}"
        )

        print(
            f"Reports: {args.output}"
        )

        print(
            "\nMetadata variations do not "
            "establish binary layout differences."
        )

        return 0

    except (
        OSError,
        ValueError,
        KeyError,
        TypeError,
        RuntimeError,
    ) as error:
        print(
            f"Schema comparison failed: {error}",
            file=sys.stderr
        )

        return 1


if __name__ == "__main__":
    sys.exit(main())
