# Phase 3.5 and 4A · Inspect RE3 scenes

**Open an RE3 non-RT SCN.20 and inspect its tables without changing the file.** The inspector reports the original SHA-256, game objects, components, folders, resource paths, prefab references, UserData, object slots, instance IDs and CRCs. The RSZ field payload stays opaque. No scene save command is provided.

This branch reconstructs the earlier unpublished work from Phase 3 and the reported observations. See [the evidence notes](../research/RE3_SCENE_EVIDENCE.md) for what was independently reproduced, the private sample results that remain unverified here and the evidence needed next.

## Review on GitHub

Open **Checks** on the pull request. The Linux and Windows jobs build and test generated data. The RE2 workflow tests the existing schema profile. The multi-game workflow also downloads pinned public metadata, checks the 30 inputs and compares synthetic scenes with both RE3 variants from both producers. No game installation, Visual Studio project or private scene upload is needed.

## Build and run without an IDE

From the repository root under Ubuntu or WSL, use the [build prerequisites](../../README.md#requirements). A C++20 compiler, CMake 3.20+, a build tool, OpenSSL development files and Python 3 are sufficient with network access for missing source dependencies. The [Phase 3 guide](PHASE_3.md#read-limits-and-supported-layouts) covers offline codec configuration.

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DRECLONE_BUILD_TESTS=ON
cmake --build build --parallel 3
ctest --test-dir build --output-on-failure
python3 -m unittest discover -s tests/tools
cli=./build/apps/cli/reclone
```

The following example generates a small scene in the ignored validation directory. It contains synthetic relationships and an opaque three-byte payload. It tests table reading without any metadata download.

```bash
mkdir -p validation
demo=$(mktemp -d validation/scene-demo.XXXXXX)
python3 - "$demo" <<'PY'
import runpy, sys
from pathlib import Path
data = runpy.run_path("tests/cli/scene_inspector_tests.py")["scene"]()
Path(sys.argv[1], "sample.scn.20").write_bytes(data)
PY
"$cli" scene inspect "$demo/sample.scn.20" --profile re3-legacy --json
"$cli" resource inspect sample.scn.20 --profile re3-legacy --stm "$demo" --scene
```

Expect three game objects, two components, one folder and 21 resource rows. The RSZ base is 2,430 (`0x97e`). The mounted command includes the same report under `inspection`. The explicit `--scene` flag works with `resource inspect` for `.scn.20` paths in [loose files and supported PAK mounts](PHASE_3.md#inspect-a-pak-or-an-overlay). Omit the flag for the original byte-level inspection.

### Private collection on Windows

Set `$cli` to the local executable. Point `$scenes` to a directory containing extracted files. This example assumes the same drive layout as the original study. The scanner walks subdirectories and reads only regular `.scn.20` files. Redirect the report outside the scanned tree. Keep paths and reports private.

```powershell
$cli = '.\build\apps\cli\reclone.exe'
$scenes = 'D:\RETOOL\re_chunk_000\natives\stm\escape\scene\location\clocktower'
& $cli scene inspect "$scenes\location_clocktower.scn.20" --profile re3-legacy
New-Item -ItemType Directory -Force validation | Out-Null
python tools/rsz/validate_re3_scenes.py "$scenes" --cli "$cli" > validation/scene-audit.json
```

For optional type checks use the [offline importer](PHASE_2B5.md#import-a-local-folder). The folder audit with `--catalog validation` requires the REasy and RE_RSZ non-RT RE3 pins. It loads each once. Every non-null instance must match both by ID and CRC. A failed parse, changed file, mismatched instance or empty input set makes the run fail. Check `scene_count`, `failed`, `checked_sources` and each file entry before interpreting totals. Counts cover every structurally successful file, including those with metadata mismatches.

For the single-file CLI comparison install all four RE3 pins using the [catalog instructions](PHASE_2A.md#compare-the-four-re3-snapshots). The following commands run at the repository root.

```bash
python3 tests/cli/scene_inspector_tests.py --cli "$cli" --catalog validation
"$cli" scene inspect "$demo/sample.scn.20" --profile re3-legacy --catalog validation
python3 tools/rsz/validate_re3_scenes.py "$demo" --cli "$cli" --catalog validation
```

The CLI checks non-RT and RT separately. It supplies `reasy_name` only for an entire matching non-RT REasy inventory when the RT variant is excluded. It never uses the suffix alone to pick a field layout. The selected profile is a request from the caller. It cannot identify a retail patch.

## Reading the JSON

- `game_objects[i].id` and `folders[i].id` are indices into `rsz.object_table`. The integer at that slot is an index into `rsz.instances`. Component slots follow their owner in order. Separate slots can refer to the same instance. Each GUID is a raw 16-byte sequence.
- `parent_id` of -1 indicates a root for game objects and folders. A nonnegative game-object `prefab_id` indexes `prefabs`. A prefab row preserves its own signed parent word separately. The inspector does not instantiate referenced prefabs.
- `file_offsets` and path `file_offset` values are absolute bytes. Add `file_offsets.rsz` to `rsz.relative_offsets` for absolute positions. A null path means an absent pointer. An empty string has a present pointer. No recorded path triggers a filesystem read.
- `bytes_preserved` compares the retained outer prefix and the complete original RSZ span with the input in memory. `rsz.fields_decoded` stays false. Scene rebuilding, field interpretation, editing, rendering and load behavior require separate tests.

| Standalone exit | Meaning |
| ---: | --- |
| 0 | Structural inspection succeeded. A requested comparison selected the non-RT variant |
| 1 | File, schema, budget or structural failure. Standard error contains a JSON diagnostic with a code, section, offset when available and message |
| 2 | Invalid command or options |
| 3 | Requested metadata evidence was insufficient, mixed, ambiguous or RT-only. The structural report is still available |

## Validation and next milestone

The local Release and Debug builds each passed 17 CTest entries. The core-only ASan/UBSan build passed 12. The 132 Python tool tests and 18 existing USER integration tests passed. Six scene CLI tests ran with a verified local catalog. Offline CTest skips the catalog-specific case, which the multi-game workflow runs separately.

The original 48 private files were unavailable during this reconstruction. Use the same CLI on the real collection to measure coverage. [Phase 4A.5](DEVELOPMENT_ROADMAP.md) should first establish field boundaries, reference semantics and preservation on a small known subset before expanding into full graph reconstruction.

## Commit guide

Base [9fbb16f](https://github.com/REClone-ART/REClone/tree/9fbb16f53e99f394bd44ca11d303f0b43fc5f728) includes Phase 3. Branch `phase4a/re3-scene-inspection`. Each link opens the complete file at this guide's revision. Choose **Raw** on GitHub to copy it. Paths that changed in more than one commit appear under each relevant heading.

### 1. Report repeated RSZ field names without collapsing ordinals

Track the first and later occurrences within each class. Retain every original descriptor and expose the positions in the native inspector and Python comparison report.

- **update** [`apps/cli/main.cpp`](../../apps/cli/main.cpp)
- **update** [`include/reclone/rsz/schema/schema_loader.hpp`](../../include/reclone/rsz/schema/schema_loader.hpp)
- **update** [`src/rsz/schema/schema_loader.cpp`](../../src/rsz/schema/schema_loader.cpp)
- **update** [`tests/rsz/schema_source_tests.cpp`](../../tests/rsz/schema_source_tests.cpp)
- **update** [`tests/tools/test_compare_schemas.py`](../../tests/tools/test_compare_schemas.py)
- **update** [`tools/rsz/compare_schemas.py`](../../tools/rsz/compare_schemas.py)

### 2. Add a bounded binary writer and use it for reversible scalar edits

Support both byte orders, typed scalars, fixed strings and explicit gap handling. Restrict each rank edit and its inverse to the previously verified span.

- **add** [`include/reclone/core/binary_writer.hpp`](../../include/reclone/core/binary_writer.hpp)
- **update** [`src/CMakeLists.txt`](../../src/CMakeLists.txt)
- **add** [`src/core/binary_writer.cpp`](../../src/core/binary_writer.cpp)
- **update** [`src/user/re3_rank_export.cpp`](../../src/user/re3_rank_export.cpp)
- **update** [`tests/CMakeLists.txt`](../../tests/CMakeLists.txt)
- **add** [`tests/core/binary_writer_tests.cpp`](../../tests/core/binary_writer_tests.cpp)

### 3. Share RE3 v16 validation and catalog comparison across containers

Read an explicitly bounded RSZ span, check null records, object indices and external UserData, and compare the four authenticated RE3 snapshots without selecting a schema by filename.

- **update** [`apps/cli/user_inspector.cpp`](../../apps/cli/user_inspector.cpp)
- **update** [`apps/cli/user_io.cpp`](../../apps/cli/user_io.cpp)
- **update** [`apps/cli/user_io.hpp`](../../apps/cli/user_io.hpp)
- **add** [`include/reclone/rsz/re3_v16.hpp`](../../include/reclone/rsz/re3_v16.hpp)
- **update** [`include/reclone/user/re3_user_reader.hpp`](../../include/reclone/user/re3_user_reader.hpp)
- **update** [`src/CMakeLists.txt`](../../src/CMakeLists.txt)
- **add** [`src/rsz/re3_v16.cpp`](../../src/rsz/re3_v16.cpp)
- **add** [`src/rsz/utf16_pool.hpp`](../../src/rsz/utf16_pool.hpp)
- **update** [`src/user/re3_user_reader.cpp`](../../src/user/re3_user_reader.cpp)

### 4. Read bounded RE3 SCN.20 tables and validate scene relationships

Keep original bytes, separate object slots from instances, and decode both path origins. Test malformed tables, duplicate roles, truncated storage and deep parent chains.

- **add** [`include/reclone/scene/re3_scene_reader.hpp`](../../include/reclone/scene/re3_scene_reader.hpp)
- **update** [`src/CMakeLists.txt`](../../src/CMakeLists.txt)
- **add** [`src/scene/re3_scene_reader.cpp`](../../src/scene/re3_scene_reader.cpp)
- **update** [`tests/CMakeLists.txt`](../../tests/CMakeLists.txt)
- **add** [`tests/scene/re3_scene_reader_tests.cpp`](../../tests/scene/re3_scene_reader_tests.cpp)

### 5. Inspect standalone and mounted scenes with optional RE3 metadata evidence

Report objects, components, folders, prefab references, paths and opaque payload boundaries as JSON. Exercise independently packed scenes against the four verified RE3 schemas in CI.

- **update** [`.github/workflows/multi-schema-validation.yml`](../../.github/workflows/multi-schema-validation.yml)
- **update** [`apps/cli/CMakeLists.txt`](../../apps/cli/CMakeLists.txt)
- **update** [`apps/cli/main.cpp`](../../apps/cli/main.cpp)
- **update** [`apps/cli/resource_command.cpp`](../../apps/cli/resource_command.cpp)
- **add** [`apps/cli/scene_inspector.cpp`](../../apps/cli/scene_inspector.cpp)
- **add** [`apps/cli/scene_inspector.hpp`](../../apps/cli/scene_inspector.hpp)
- **update** [`apps/cli/user_io.cpp`](../../apps/cli/user_io.cpp)
- **update** [`apps/cli/user_io.hpp`](../../apps/cli/user_io.hpp)
- **update** [`tests/CMakeLists.txt`](../../tests/CMakeLists.txt)
- **add** [`tests/cli/scene_inspector_tests.py`](../../tests/cli/scene_inspector_tests.py)

### 6. Verify private scene folders offline without uploading files

Check scene digests before and after each CLI run, compare header counts independently and optionally check all non-null instances against both non-RT inventories. Include failures in the local report.

- **update** [`tests/cli/scene_inspector_tests.py`](../../tests/cli/scene_inspector_tests.py)
- **add** [`tools/rsz/validate_re3_scenes.py`](../../tools/rsz/validate_re3_scenes.py)

### 7. Record the Phase 3.5 and 4A workflow, format contract and evidence limits

Add the GitHub review guide and local commands, separate historical observations from current tests, and track field decoding and logical graph work independently.

- **update** [`README.md`](../../README.md)
- **update** [`docs/architecture/ENGINE_ARCHITECTURE.md`](../../docs/architecture/ENGINE_ARCHITECTURE.md)
- **update** [`docs/development/DEVELOPMENT_ROADMAP.md`](../../docs/development/DEVELOPMENT_ROADMAP.md)
- **add** [`docs/development/PHASE_4A.md`](../../docs/development/PHASE_4A.md)
- **add** [`docs/research/RE3_SCENE_EVIDENCE.md`](../../docs/research/RE3_SCENE_EVIDENCE.md)
