# Phase 2C · Export and restore an RE3 game-rank copy

Use `reclone user export` to save an unchanged file, change one scalar or reverse that change. Every operation requires a **new destination**. Keep the original file and save the JSON receipt from each edit. The inspector remains read-only.

This command supports the [Phase 2B subset](PHASE_2B.md) of RE3 non-RT game-rank USER.2 with RSZ v16. A successful export proves the requested byte change on that layout. The exact game build, gameplay limits and in-game acceptance remain unverified.

## Build and validate without an IDE

From the repository root in Linux or Ubuntu under WSL, use the [build prerequisites](PHASE_2A.md#build-and-validate-without-an-ide). On GitHub the pull request's **Checks** tab covers Windows and Linux native builds and both metadata workflows. No game installation is needed for those checks.

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DRECLONE_BUILD_TESTS=ON
cmake --build build --parallel 3
ctest --test-dir build --output-on-failure
python3 -m unittest discover -s tests/tools
```

Use the [local catalog importer](PHASE_2B5.md#import-a-local-folder) for offline installation. Only the full REasy RE3 legacy pin is needed for this command. If the file is absent, the downloader can acquire it explicitly.

```bash
python3 tools/rsz/download_schemas.py --manifest tools/rsz/reasy_manifest.json --schema re3-legacy
cli=./build/apps/cli/reclone
schema=validation/reasy/schemas/rszre3.json
python3 tests/cli/rank_field_tests.py --cli "$cli" --schema "$schema"
python3 tests/cli/rank_export_tests.py --cli "$cli" --schema "$schema"
```

The identical filename under `validation/schemas` belongs to RE_RSZ. The CLI checks the SHA-256 of exactly the bytes it parses against the REasy manifest and the validated layout digest. Export uses local files only.

## Try a complete round trip on synthetic data

Run this Bash block from the repository root after setting `cli` and `schema` above. It creates a fresh directory under the ignored validation cache. The test file contains a signed `RankLimit` of 19 on instance 3, field 5. The value 42 exercises storage only.

```bash
(
  set -eu
  demo=$(mktemp -d validation/rank-demo.XXXXXX)
  python3 - "$demo" <<'PY'
from pathlib import Path
import runpy, sys
data, _ = runpy.run_path("tests/cli/rank_field_tests.py")["control"]()
Path(sys.argv[1], "source.user.2").write_bytes(data)
PY
  opts=(--profile re3-legacy --rank-fields "$schema")
  input="$demo/source.user.2"
  "$cli" user inspect "$input" "${opts[@]}" --json > "$demo/inspect.json"
  hash=$(python3 -c 'import json,sys; print(json.load(open(sys.argv[1]))["sha256"])' "$demo/inspect.json")
  "$cli" user export "$input" "${opts[@]}" --expect-sha256 "$hash" --output "$demo/copy.user.2"
  cmp "$input" "$demo/copy.user.2"
  "$cli" user export "$input" "${opts[@]}" --expect-sha256 "$hash" --output "$demo/edited.user.2" \
    --set 3 5 - RankLimit S32 0x00000013 42 > "$demo/receipt.json"
  python3 - "$cli" "$schema" "$demo" <<'PY'
from pathlib import Path
import hashlib, json, subprocess, sys
cli, schema, directory = sys.argv[1:]
folder = Path(directory)
receipt = json.loads((folder / "receipt.json").read_bytes())
edited = folder / "edited.user.2"
restored = folder / "restored.user.2"
assert hashlib.sha256(edited.read_bytes()).hexdigest() == receipt["output_sha256"]
subprocess.run([cli, "user", "export", edited, "--profile", "re3-legacy",
                "--rank-fields", schema, "--output", restored, *receipt["undo_args"]], check=True)
PY
  cmp "$input" "$demo/restored.user.2"
  echo "Exact restoration verified in $demo"
)
```

Both `cmp` calls should succeed silently. Changing 19 to 42 changes one byte of a four-byte field. The initial copy and restored file have the original digest. The edited file keeps its own digest.

## Using a private resource

Inspect the intended input with `user inspect <file> --profile re3-legacy --rank-fields <schema> --json`. Keep private resources and reports outside the checkout. Read the top-level `sha256` and locate the desired row in `trace.rows`. Never reuse the synthetic selector above on a different resource.

```text
reclone user export <input> --profile re3-legacy --rank-fields <schema> --expect-sha256 <input-hash> --output <new-file>
  [--set <instance> <ordinal> <index-or-dash> <name> <kind> <old-bits> <value>]
```

Omit the bracketed option for an unchanged export. Supply the seven arguments after `--set` in order. Quote paths containing spaces. The CLI derives the byte location itself.

| Argument | Required value |
| --- | --- |
| `instance`, `ordinal` | Exact instance slot and zero-based field ordinal from the row |
| `index-or-dash` | Zero-based array element, or a literal `-` for a scalar |
| `name`, `kind` | Exact field name and token. Only `S32`, `F32` and `Bool` are editable |
| `old-bits` | Reported hex string with `0x` and eight digits, or two digits for Bool |
| `value` | Signed 32-bit decimal integer, finite float in decimal or scientific notation, or lowercase `true` / `false` |

The CLI rounds a new decimal F32 value to binary32. The receipt gives the actual stored bits. Unchanged exports preserve signed zero and NaN bits. Edits reject non-finite endpoints, identical bit patterns, count words, object indices, unverified layouts and multiple changes. A shared child is one serialized instance. Editing its scalar affects every reference to it.

### Undo and failure handling

On success the command prints one JSON receipt with `operation`, input/output/schema hashes, file size and changed-byte count. A change includes the resolved offset, width, original bits and new bits. Keep the receipt on a separate path. Shell redirection can truncate a file before REClone starts.

To reverse an edit, use the edited resource as input, a fresh destination, the same profile and schema, and append the receipt's `undo_args` as individual arguments. The demo shows this without evaluating shell text. Those arguments carry `--expect-sha256 <edited-hash> --restore <original-hash> <instance> <ordinal> <index-or-dash> <name> <kind> <current-bits> <original-bits>`. The edited source must match the receipt and restoration must yield the recorded original digest. Compare with your retained original. Receipts have no digital signature. Use only a receipt you trust.

Exit 0 means the CLI published the verified copy. Exit 2 indicates invalid arguments. Exit 1 indicates an input, digest, layout, validation or filesystem error. Check standard error and keep the original. If the receipt is lost, the untouched input remains your recovery copy.

Use a trusted local directory on a filesystem that supports hard links, such as NTFS or ext4. The CLI exclusively creates a sibling staging file, closes it, rereads it, compares bytes and SHA-256, parses it again and rechecks the input. It creates a new hard link to publish the verified file, then removes the staging name. An existing file or link, including a destination created during verification, blocks publication. Unsupported filesystems fail safely. Avoid shared writable directories or concurrent changes. A crash can leave a `.reclone-*.tmp` file. The operation provides no power-loss durability guarantee.

## Verification evidence

- **Preservation.** `RszWriter::write` accepts retained standard v16 spans up to 64 MiB with at most 65,536 records per table. It reparses the original span and requires equality with every modeled member. This guards against discarding changes to the logical document. It cannot authenticate opaque bytes without the caller's original digest.
- **Editing.** `user::prepare_rank_export` requires authenticated source bytes and a trusted registry. It checks the entire rank layout, reconstructs the original USER bytes, verifies the expected field and writes only the resolved span in a copy. A fresh parse must reproduce every row identity and all expected bits. Applying the inverse through this new trace must reproduce the whole original. The core has no filesystem dependency.
- **Public tests.** The synthetic checks use independently specified positions, Python `struct` packing and byte comparison. Native tests exercise noncanonical gaps, both table placements, descriptor and target checks, cleanup on verification failure and a competing destination. The multi-game workflow also checks the CLI against the pinned schema, including incorrect hashes and stale undo arguments.
- **Local runs.** Release and ASan/UBSan builds passed 12 tests each. The core-only build passed nine. The 131 Python tool tests, eight structural integration tests, four field tests and six export tests passed.
- **Private sample.** On the [3,364-byte resource](../research/RSZ_BINARY_FORMAT.md#study-of-one-re3-user-resource) unchanged export was byte-identical. In separate trials the core flipped one low bit in each of 540 scalar occurrences and reversed each edit exactly. All 17 count and 84 reference edits were rejected. A separate local harness reopened and rebuilt each candidate using the [REasy USER parser](https://github.com/seifhassine/REasy/blob/51336e71740970d350af1a2827ce82d8bdfaf2da/file_handlers/rsz/rsz_file.py). All 641 observations per file agreed at byte precision. That harness used the same pinned class data with a direct ID lookup and Python 3.12 compatibility changes for imports, sentinels, frozen dictionaries and bytearray conversion. No field parsing rules were changed. CLI disk tests separately covered `RankLimit`, `RankPlayerDamageRate[0]` and `IsRate` with recovery to the original digest.

These checks include no game installation, load test, archive write, variable-size rebuild or general USER editing. [The roadmap](DEVELOPMENT_ROADMAP.md) keeps those claims separate.

## Commit guide

Base [b0c034e](https://github.com/REClone-ART/REClone/tree/b0c034e6dbcca7ae176ad56cd538d70dcaaa83ac) includes the Phase 2B.5 catalog. Review branch `phase2c/re3-rank-preservation`. Each link opens the complete file at this guide's revision. Select **Raw** on GitHub to copy it. A file touched by more than one commit appears under each relevant title.

### 1. Preserve an unchanged RSZ v16 span after checking every decoded member

Implement the no-op path of RszWriter. Reparse retained bytes and reject conflicting logical state, layout overrides or missing data. Test shifted tables, opaque bytes and independent output ownership before enabling edits.

- **update** [`include/reclone/rsz/rsz_document.hpp`](../../include/reclone/rsz/rsz_document.hpp)
- **update** [`include/reclone/rsz/rsz_header.hpp`](../../include/reclone/rsz/rsz_header.hpp)
- **update** [`include/reclone/rsz/rsz_instance_info.hpp`](../../include/reclone/rsz/rsz_instance_info.hpp)
- **update** [`include/reclone/rsz/rsz_writer.hpp`](../../include/reclone/rsz/rsz_writer.hpp)
- **update** [`src/CMakeLists.txt`](../../src/CMakeLists.txt)
- **add** [`src/rsz/rsz_writer.cpp`](../../src/rsz/rsz_writer.cpp)
- **update** [`tests/CMakeLists.txt`](../../tests/CMakeLists.txt)
- **add** [`tests/rsz/rsz_preservation_tests.cpp`](../../tests/rsz/rsz_preservation_tests.cpp)

### 2. Prepare one reversible RE3 rank scalar edit from a validated observation

Reassemble the unchanged USER envelope first. Check selector, name, kind and original bits before touching a copy. Reopen, check the full trace and apply an inverse against the new layout to prove whole-file restoration.

- **add** [`include/reclone/user/re3_rank_export.hpp`](../../include/reclone/user/re3_rank_export.hpp)
- **update** [`src/CMakeLists.txt`](../../src/CMakeLists.txt)
- **add** [`src/user/re3_rank_export.cpp`](../../src/user/re3_rank_export.cpp)
- **update** [`tests/user/re3_rank_field_tests.cpp`](../../tests/user/re3_rank_field_tests.cpp)

### 3. Stage verified USER exports and return digest-bound undo arguments

Share the original schema pin and bounded input reader with structural inspection. Authenticate each request, publish only verified new files and refuse replacements even if a destination appears during staging. Exercise cleanup and concurrent destination creation on both native platforms.

- **update** [`apps/cli/CMakeLists.txt`](../../apps/cli/CMakeLists.txt)
- **update** [`apps/cli/main.cpp`](../../apps/cli/main.cpp)
- **add** [`apps/cli/staged_output.cpp`](../../apps/cli/staged_output.cpp)
- **add** [`apps/cli/staged_output.hpp`](../../apps/cli/staged_output.hpp)
- **add** [`apps/cli/user_export.cpp`](../../apps/cli/user_export.cpp)
- **update** [`apps/cli/user_inspector.cpp`](../../apps/cli/user_inspector.cpp)
- **update** [`apps/cli/user_inspector.hpp`](../../apps/cli/user_inspector.hpp)
- **add** [`apps/cli/user_io.cpp`](../../apps/cli/user_io.cpp)
- **add** [`apps/cli/user_io.hpp`](../../apps/cli/user_io.hpp)
- **update** [`tests/CMakeLists.txt`](../../tests/CMakeLists.txt)
- **add** [`tests/cli/staged_output_tests.cpp`](../../tests/cli/staged_output_tests.cpp)

### 4. Check exported files and recovery with a separate Python byte oracle

Compare every synthetic output to direct struct packing. Check signed zero, nonzero gaps, NaN preservation, stale undo requests, scalar boundaries, failed writes and protected inputs in the multi-game workflow.

- **update** [`.github/workflows/multi-schema-validation.yml`](../../.github/workflows/multi-schema-validation.yml)
- **add** [`tests/cli/rank_export_tests.py`](../../tests/cli/rank_export_tests.py)

### 5. Document offline rank export, independent verification and exact undo

Add a runnable synthetic example and the GitHub file guide. Clarify publication requirements, describe the private evidence and keep variable-size rebuilding and gameplay claims outside this scope.

- **update** [`README.md`](../../README.md)
- **update** [`docs/architecture/ENGINE_ARCHITECTURE.md`](../../docs/architecture/ENGINE_ARCHITECTURE.md)
- **update** [`docs/development/DEVELOPMENT_ROADMAP.md`](../../docs/development/DEVELOPMENT_ROADMAP.md)
- **add** [`docs/development/PHASE_2C.md`](../../docs/development/PHASE_2C.md)
- **update** [`docs/research/RSZ_BINARY_FORMAT.md`](../../docs/research/RSZ_BINARY_FORMAT.md)
