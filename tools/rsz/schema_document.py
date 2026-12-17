"""Read the JSON class map without silently treating a header as a class."""

import json


def reject_duplicate_keys(pairs):
    result = {}
    for key, value in pairs:
        if key in result:
            raise ValueError(f"Duplicate JSON key: {key}")
        result[key] = value
    return result


def parse_class_id(value):
    if (
        not isinstance(value, str)
        or not 1 <= len(value) <= 8
        or any(
            character not in "0123456789abcdefABCDEF"
            for character in value
        )
    ):
        raise ValueError(
            f"Invalid class type ID: {value}"
        )

    return int(value, 16)


def read_classes(data, metadata_format, *, research=False):
    root = json.loads(
        data.decode("utf-8-sig"),
        object_pairs_hook=reject_duplicate_keys,
    )
    if not isinstance(root, dict):
        raise ValueError("Expected a JSON object")
    if metadata_format not in ("re_rsz_json", "reasy_json"):
        raise ValueError("Unsupported metadata format")
    if "metadata" in root:
        if metadata_format != "reasy_json":
            raise ValueError("REasy header requires explicit REasy format")
        header = root.pop("metadata")
        if (
            research and isinstance(header, dict)
            and set(header) == {"comment", "fields"}
            and isinstance(header["comment"], str) and header["comment"]
            and header["fields"] == []
        ):
            return root
        if (
            not isinstance(header, dict)
            or not isinstance(header.get("complete"), bool)
            or not isinstance(header.get("resources_identified"), bool)
            or header.get("fields") != []
        ):
            raise ValueError("Unsupported REasy metadata header")
    return root
