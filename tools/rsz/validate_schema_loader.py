import argparse
import json
import re
import subprocess
import sys

from collections import Counter
from pathlib import Path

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
    "validation/loader"
)

INSPECTION_TIMEOUT = 120


STATISTIC_LABELS = {
    "class_count": "Registered classes",
    "field_count": "Serialized fields",
    "unknown_field_count": "Unknown field types",
    "recognized_field_count": "Recognized field types",
    "reported_only_count": "Reported-only fields",
    "candidate_correction_count": "Candidate corrections",
    "conflicting_metadata_count": "Conflicting metadata",
    "opaque_data_count": "Opaque Data fields",
    "unresolved_count": "Unresolved fields",
    "total_classified_count": "Total classified fields",
    "research_count": "Fields requiring semantic research",
    "diagnostic_count": "Resolution diagnostic entries",
}


def require_equal(actual, expected, label):
    if actual != expected:
        raise ValueError(
            f"{label}: expected {expected!r}, "
            f"received {actual!r}"
        )


def parse_statistics(output, *, include_parents=False, research=False):
    statistics = {}
    labels = STATISTIC_LABELS.copy()
    if include_parents:
        labels.update(
            declared_parent_count="Declared parent links",
            missing_parent_count="Missing parent targets",
        )

    if research:
        labels.update(
            ambiguous_parent_count="Ambiguous parent targets",
            ambiguous_name_count="Ambiguous class names",
        )

    for key, label in labels.items():
        matches = re.findall(
            rf"^{re.escape(label)}: ([0-9]+)$",
            output,
            re.MULTILINE
        )

        if len(matches) != 1:
            raise ValueError(
                f"Missing or duplicate statistic: {label}"
            )

        statistics[key] = int(matches[0])

    return statistics


def parse_unknown_tokens(output, expected_count):
    counts = Counter()

    heading = "Unknown RSZ Field Diagnostics"

    if heading in output:
        section = output.split(
            heading,
            1
        )[1].split(
            "RSZ Field Resolution Statistics",
            1
        )[0]

        tokens = re.findall(
            r'^  Serialized type: "((?:\\.|[^"\\])*)"$',
            section,
            re.MULTILINE
        )

        for token in tokens:
            # Decode escaping introduced by
            # C++ std::quoted output.

            token = re.sub(
                r"\\(.)",
                r"\1",
                token
            )

            counts[token] += 1

    require_equal(
        sum(counts.values()),
        expected_count,
        "Unknown token diagnostic total"
    )

    return dict(
        sorted(counts.items())
    )


def validate_statistics(statistics, entry):
    schema_id = entry["id"]

    fields = statistics["field_count"]

    unknown = statistics["unknown_field_count"]

    recognized = statistics[
        "recognized_field_count"
    ]

    reported = statistics[
        "reported_only_count"
    ]

    candidates = statistics[
        "candidate_correction_count"
    ]

    conflicts = statistics[
        "conflicting_metadata_count"
    ]

    opaque = statistics[
        "opaque_data_count"
    ]

    unresolved = statistics[
        "unresolved_count"
    ]

    classified = (
        reported
        + candidates
        + conflicts
        + opaque
        + unresolved
    )

    require_equal(
        recognized + unknown,
        fields,
        f"{schema_id}: token recognition total"
    )

    require_equal(
        classified,
        fields,
        f"{schema_id}: classification total"
    )

    require_equal(
        statistics["total_classified_count"],
        classified,
        f"{schema_id}: reported classification total"
    )

    require_equal(
        statistics["research_count"],
        candidates + conflicts + opaque + unresolved,
        f"{schema_id}: semantic research total"
    )

    require_equal(
        statistics["diagnostic_count"],
        candidates + conflicts + unresolved,
        f"{schema_id}: resolution diagnostic total"
    )

    if unknown > unresolved:
        raise ValueError(
            f"{schema_id}: Unknown tokens must "
            "remain unresolved"
        )

    if entry["profile"] == "unspecified":
        require_equal(
            candidates,
            0,
            f"{schema_id}: generic candidate corrections"
        )

        require_equal(
            conflicts,
            0,
            f"{schema_id}: generic metadata conflicts"
        )

        require_equal(
            unresolved,
            unknown,
            f"{schema_id}: generic unresolved fields"
        )

    baseline = entry.get(
        "expected_statistics"
    )

    if baseline is not None:
        for key, expected in baseline.items():
            if key not in statistics:
                raise ValueError(
                    f"{schema_id}: Unsupported "
                    f"baseline statistic: {key}"
                )

            require_equal(
                statistics[key],
                expected,
                f"{schema_id}: baseline {key}"
            )


def build_inspection_command(
    executable,
    schema_path,
    profile,
    strict=False,
    metadata_format="re_rsz_json",
):
    command = [
        str(executable),
        "schema",
        "inspect",
        str(schema_path),
        "--profile",
        profile,
        "--resolution-details",
    ]

    if metadata_format == "reasy_json":
        command.extend(["--format", "reasy"])
    elif metadata_format != "re_rsz_json":
        raise ValueError(f"Unknown metadata format: {metadata_format}")

    if strict:
        command.append("--strict")

    return command


def write_json(path, value):
    data = (
        json.dumps(
            value,
            indent=4,
            ensure_ascii=False
        )
        + "\n"
    ).encode("utf-8")

    atomic_write(
        path,
        data
    )


def inspect_schema(
    executable,
    entry,
    source,
    schema_directory,
    report_directory
):
    schema_id = entry["id"]

    schema_path = (
        schema_directory
        / entry["filename"]
    )

    log_path = (
        report_directory
        / f"{schema_id}.txt"
    )

    result = {
        "schema_id": schema_id,
        "game": entry["game"],
        "variant": entry["variant"],
        "profile": entry["profile"],
        "repository": source["repository"],
        "revision": source["revision"],
        "metadata_format": source["metadata_format"],
        "filename": entry["filename"],
        "status": "failed",
        "statistics": None,
        "unknown_tokens": {},
        "log_path": log_path.as_posix(),
    }

    print(f"\n[{schema_id}]")

    try:
        # Never pass an unverified schema
        # to the C++ schema inspector.

        data = read_cached_schema(
            schema_path
        )

        hashes = verify_schema(
            data,
            entry
        )

        del data

        result["provenance"] = {
            "git_blob_sha1": hashes["git_blob_sha1"],
            "git_blob_verified": True,
            "sha256": hashes["sha256"],
            "sha256_verified": (
                entry.get("sha256") is not None
            ),
            "size_bytes": hashes["size_bytes"],
        }

        # Previously validated schemas with
        # zero unknown tokens use strict mode.
        #
        # Pending schemas are initially inspected
        # permissively to collect unsupported tokens.

        baseline = (
            entry.get("expected_statistics")
            or {}
        )

        research = entry["validation_status"] == "experimental"
        strict = (
            (entry["validation_status"] == "validated" or research)
            and baseline.get("unknown_field_count") == 0
        )

        result["strict_mode"] = strict
        result["research_mode"] = research

        command = build_inspection_command(
            executable,
            schema_path,
            entry["profile"],
            strict,
            source["metadata_format"],
        )

        if research:
            command.append("--research")

        completed = subprocess.run(
            command,
            stdout=subprocess.PIPE,
            stderr=subprocess.STDOUT,
            encoding="utf-8",
            errors="replace",
            timeout=INSPECTION_TIMEOUT,
            check=False
        )

        output = completed.stdout

        result["exit_code"] = completed.returncode

        atomic_write(
            log_path,
            output.encode("utf-8")
        )

        if completed.returncode != 0:
            raise RuntimeError(
                "C++ schema inspector failed "
                f"with exit code {completed.returncode}"
            )

        if "Status: Success" not in output.splitlines():
            raise ValueError(
                "Missing successful loader status"
            )

        if (
            f"Profile: {entry['profile']}"
            not in output.splitlines()
        ):
            raise ValueError(
                "Unexpected schema profile"
            )

        is_reasy = source["metadata_format"] == "reasy_json"
        if is_reasy and output.splitlines().count("Schema format: reasy") != 1:
            raise ValueError("Missing or duplicate REasy format confirmation")
        if research:
            header = "yes" if entry["comment_header"] else "no"
            require_equal(output.splitlines().count(f"REasy comment header: {header}"),
                          1, "REasy comment header")
        statistics = parse_statistics(output, include_parents=is_reasy, research=research)

        result["statistics"] = statistics

        unknown_tokens = parse_unknown_tokens(
            output,
            statistics["unknown_field_count"]
        )

        result["unknown_tokens"] = unknown_tokens
        if "expected_unknown_tokens" in entry:
            require_equal(
                unknown_tokens, entry["expected_unknown_tokens"],
                f"{schema_id}: unknown token histogram",
            )

        validate_statistics(
            statistics,
            entry
        )

        if statistics["unknown_field_count"] > 0:
            result["status"] = (
                "loaded_with_unknown_tokens"
            )
        else:
            result["status"] = "passed"

        print(
            f"Registered classes: "
            f"{statistics['class_count']}"
        )

        print(
            f"Serialized fields: "
            f"{statistics['field_count']}"
        )

        print(
            f"Recognized fields: "
            f"{statistics['recognized_field_count']}"
        )

        print(
            f"Unknown fields: "
            f"{statistics['unknown_field_count']}"
        )

        print(
            f"Candidate corrections: "
            f"{statistics['candidate_correction_count']}"
        )

        print(
            f"Opaque Data fields: "
            f"{statistics['opaque_data_count']}"
        )

        print(
            f"Unresolved fields: "
            f"{statistics['unresolved_count']}"
        )

        if unknown_tokens:
            print("Unknown serialized tokens:")

            for token, count in unknown_tokens.items():
                print(
                    f"  {token}: {count}"
                )

        print(
            f"Status: {result['status']}"
        )

    except subprocess.TimeoutExpired as error:
        result["error"] = (
            f"Schema inspection exceeded "
            f"{INSPECTION_TIMEOUT} seconds"
        )

        partial_output = error.stdout or b""

        if isinstance(partial_output, str):
            partial_output = partial_output.encode(
                "utf-8"
            )

        atomic_write(
            log_path,
            partial_output
        )

        print(
            f"[FAIL] {schema_id}: {result['error']}",
            file=sys.stderr
        )

    except (
        OSError,
        ValueError,
        KeyError,
        TypeError,
        RuntimeError,
    ) as error:
        result["error"] = str(error)

        print(
            f"[FAIL] {schema_id}: {error}",
            file=sys.stderr
        )

    return result


def summarize_results(results):
    statuses = Counter(
        result["status"]
        for result in results
    )

    unknown_tokens = Counter()

    for result in results:
        unknown_tokens.update(
            result["unknown_tokens"]
        )

    return {
        "schema_count": len(results),
        "passed_count": statuses["passed"],
        "loaded_with_unknown_tokens_count": (
            statuses["loaded_with_unknown_tokens"]
        ),
        "failed_count": statuses["failed"],
        "unique_unknown_token_count": len(
            unknown_tokens
        ),
        "unknown_token_occurrences": sum(
            unknown_tokens.values()
        ),
        "unknown_tokens": dict(
            sorted(unknown_tokens.items())
        ),
    }


def main():
    parser = argparse.ArgumentParser(
        description=(
            "Validate the REClone C++ schema loader "
            "against verified multi-game RSZ metadata"
        )
    )

    parser.add_argument(
        "--cli",
        type=Path,
        required=True,
        help="Path to the compiled REClone executable"
    )

    parser.add_argument(
        "--manifest",
        type=Path,
        default=DEFAULT_MANIFEST
    )

    parser.add_argument(
        "--schemas",
        type=Path,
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

    parser.add_argument(
        "--require-complete-recognition",
        action="store_true",
        help="Fail if any unknown serialized tokens remain"
    )

    args = parser.parse_args()

    try:
        executable = args.cli.resolve()

        if not executable.is_file():
            raise ValueError(
                f"REClone executable not found: "
                f"{executable}"
            )

        manifest = load_manifest(
            args.manifest
        )

        args.schemas = validation_path(manifest, args.schemas, DEFAULT_OUTPUT)
        args.output = validation_path(manifest, args.output, DEFAULT_REPORT_DIRECTORY)
        entries = manifest["schemas"]

        if args.schema:
            requested = set(args.schema)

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

        protected_paths = {
            executable,
            args.manifest.resolve(),
            *(
                (
                    args.schemas / entry["filename"]
                ).resolve()
                for entry in manifest["schemas"]
            ),
        }

        report_names = [
            "loader-validation.json",
            *[
                f"{entry['id']}.txt"
                for entry in entries
            ],
        ]

        for filename in report_names:
            report_path = (
                args.output / filename
            ).resolve()

            if report_path in protected_paths:
                raise ValueError(
                    f"Report path conflict: {report_path}"
                )

        print(
            "REClone Cross-Game C++ Schema Validation"
        )

        print(
            f"Selected schemas: {len(entries)}"
        )

        results = []

        for entry in entries:
            source = manifest["sources"][
                entry["source"]
            ]

            result = inspect_schema(
                executable,
                entry,
                source,
                args.schemas,
                args.output
            )

            results.append(result)

        summary = summarize_results(
            results
        )

        report = {
            "report_version": 1,
            "manifest_version": 1,
            "executable": executable.as_posix(),
            "summary": summary,
            "schemas": results,
            "limitations": [
                (
                    "Successful metadata loading does "
                    "not establish binary compatibility."
                ),
                (
                    "Recognized tokens may still require "
                    "semantic and binary layout research."
                ),
                (
                    "Candidate corrections remain "
                    "provisional interpretations."
                ),
            ],
        }

        report_path = (
            args.output
            / "loader-validation.json"
        )

        write_json(
            report_path,
            report
        )

        print("\nValidation summary")

        print(
            f"Selected schemas: "
            f"{summary['schema_count']}"
        )

        print(
            f"Passed schemas: "
            f"{summary['passed_count']}"
        )

        print(
            "Loaded with unknown tokens: "
            f"{summary['loaded_with_unknown_tokens_count']}"
        )

        print(
            f"Failed schemas: "
            f"{summary['failed_count']}"
        )

        print(
            f"Unique unknown tokens: "
            f"{summary['unique_unknown_token_count']}"
        )

        print(
            f"Unknown token occurrences: "
            f"{summary['unknown_token_occurrences']}"
        )

        print(f"Report: {report_path}")

        if summary["failed_count"] > 0:
            return 1

        if (
            args.require_complete_recognition
            and summary[
                "loaded_with_unknown_tokens_count"
            ] > 0
        ):
            print(
                "Complete token recognition required.",
                file=sys.stderr
            )

            return 1

        return 0

    except (
        OSError,
        ValueError,
        KeyError,
        TypeError,
        RuntimeError,
    ) as error:
        print(
            f"Loader validation failed: {error}",
            file=sys.stderr
        )

        return 1


if __name__ == "__main__":
    sys.exit(main())
