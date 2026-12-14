import argparse
import csv
import json
from collections import Counter
from pathlib import Path


def main():
    parser = argparse.ArgumentParser(
        description="Audit RSZ field metadata"
    )

    parser.add_argument("schema", type=Path)
    parser.add_argument("report", type=Path)

    args = parser.parse_args()

    with args.schema.open(encoding="utf-8-sig") as stream:
        schema = json.load(stream)

    groups = Counter()
    tokens = Counter()
    examples = {}

    for class_id, definition in schema.items():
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
