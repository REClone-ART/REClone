import argparse
import csv
from collections import Counter
from pathlib import Path

from schema_document import parse_class_id, read_classes


def main():
    parser = argparse.ArgumentParser(
        description="Audit RSZ field metadata"
    )

    parser.add_argument("schema", type=Path)
    parser.add_argument("report", type=Path)

    parser.add_argument("--format", choices=("re-rsz", "reasy"), default="re-rsz")
    args = parser.parse_args()

    metadata_format = "reasy_json" if args.format == "reasy" else "re_rsz_json"
    schema = read_classes(args.schema.read_bytes(), metadata_format)

    groups = Counter()
    tokens = Counter()
    examples = {}

    seen = set()
    for class_id, definition in schema.items():
        numeric_id = parse_class_id(class_id)
        if numeric_id in seen:
            raise ValueError(f"Duplicate numeric class ID: {class_id}")
        seen.add(numeric_id)
        for index, field in enumerate(definition["fields"]):
            token = field["type"]

            key = (
                token,
                field.get("original_type", ""),
                field["size"],
                field["align"],
                field.get("array", False),
                field.get("native", False),
            )

            groups[key] += 1
            tokens[token] += 1

            examples.setdefault(
                key,
                (
                    class_id,
                    definition["name"],
                    index,
                    field["name"],
                ),
            )

    args.report.parent.mkdir(
        parents=True,
        exist_ok=True
    )

    with args.report.open(
        "w",
        encoding="utf-8",
        newline=""
    ) as stream:

        writer = csv.writer(stream)

        writer.writerow([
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
        ])

        for key in sorted(groups):
            writer.writerow([
                *key,
                groups[key],
                *examples[key],
            ])

    print(f"Schema: {args.schema}")
    print(f"Classes: {len(schema)}")
    print(f"Fields: {sum(tokens.values())}")
    print(f"Unique serialized tokens: {len(tokens)}")
    print(f"Metadata combinations: {len(groups)}")

    print("\nSerialized token counts:")

    for token, count in sorted(tokens.items()):
        print(f"  {token}: {count}")

    print(f"\nReport: {args.report}")


if __name__ == "__main__":
    main()
