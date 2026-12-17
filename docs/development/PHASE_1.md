# Phase 1 review and validation

The starting point is [ba834b5](https://github.com/REClone-ART/REClone/tree/ba834b517356606925afd7f556481b872b47e122). The branch is `phase1/verified-baseline`. The scope ends at read-only metadata, regression tests and the plan for future binary work.

**Start in GitHub.** Open the pull request's **Files changed** view to compare changes, or follow the paths below to read complete files. For Markdown, use **Code** to see source. Use **Raw** to copy any complete file. The commits are already prepared. No manual copying or desktop IDE is required to review them.

## Commit sequence

The headings and paragraphs below are the commit titles and descriptions. Each path is relative to the repository root. Files marked **add** are new. Files marked **update** replace their counterpart at the starting revision. When manually transferring a step, keep all paths in that step together.

### 1. Audit the starting tree and lock down structural reader boundaries

Record the 44-file audit and earlier coverage at ba834b5. Exercise wide big-endian reads, unaligned table placement, gap preservation, truncated sections and empty payloads using synthetic data.

- **add** [`docs/development/PHASE_1_AUDIT.md`](../../docs/development/PHASE_1_AUDIT.md)
- **update** [`tests/core/binary_reader_tests.cpp`](../../tests/core/binary_reader_tests.cpp)
- **update** [`tests/rsz/rsz_reader_tests.cpp`](../../tests/rsz/rsz_reader_tests.cpp)

### 2. Load REasy metadata explicitly and validate declared inheritance

Separate JSON grammar from interpretation policy. Keep producer flags and exact parent names, resolve after registration, diagnose missing edges and reject cycles. Exercise both formats, long chains, strict mode and source isolation through the library and CLI.

- **update** [`apps/cli/main.cpp`](../../apps/cli/main.cpp)
- **update** [`include/reclone/rsz/schema/schema_loader.hpp`](../../include/reclone/rsz/schema/schema_loader.hpp)
- **update** [`include/reclone/rsz/schema/schema_registry.hpp`](../../include/reclone/rsz/schema/schema_registry.hpp)
- **update** [`src/CMakeLists.txt`](../../src/CMakeLists.txt)
- **update** [`src/rsz/schema/schema_loader.cpp`](../../src/rsz/schema/schema_loader.cpp)
- **add** [`src/rsz/schema/schema_registry.cpp`](../../src/rsz/schema/schema_registry.cpp)
- **update** [`tests/CMakeLists.txt`](../../tests/CMakeLists.txt)
- **update** [`tests/cli/schema_inspector_tests.cmake`](../../tests/cli/schema_inspector_tests.cmake)
- **add** [`tests/rsz/schema_source_tests.cpp`](../../tests/rsz/schema_source_tests.cpp)

### 3. Pin eight REasy dumps and verify metadata sources independently

Keep the RE_RSZ manifest intact. Verify REasy Git blobs and SHA-256, isolate default caches, check parent and unknown-token counts, and compare both endpoints without merging registries. Exclude producer metadata from class audits and add offline Python tests.

- **add** [`tests/tools/test_metadata_sources.py`](../../tests/tools/test_metadata_sources.py)
- **update** [`tools/rsz/audit_schema_types.py`](../../tools/rsz/audit_schema_types.py)
- **add** [`tools/rsz/compare_parent_links.py`](../../tools/rsz/compare_parent_links.py)
- **update** [`tools/rsz/compare_schemas.py`](../../tools/rsz/compare_schemas.py)
- **update** [`tools/rsz/download_schemas.py`](../../tools/rsz/download_schemas.py)
- **add** [`tools/rsz/reasy_manifest.json`](../../tools/rsz/reasy_manifest.json)
- **add** [`tools/rsz/schema_document.py`](../../tools/rsz/schema_document.py)
- **update** [`tools/rsz/validate_schema_loader.py`](../../tools/rsz/validate_schema_loader.py)

### 4. Run the REasy regression checks in multi-game CI

Verify the second catalog after the strict RE_RSZ gate, compare declared parent endpoints and upload only the four JSON reports for REasy.

- **update** [`.github/workflows/multi-schema-validation.yml`](../../.github/workflows/multi-schema-validation.yml)

### 5. Document the Phase 1 evidence, architecture and development roadmap

Separate repeatable project checks from historical experiments and open questions. Link every changed file, define component boundaries and record the next read-only milestone with browser and terminal validation instructions.

- **update** [`README.md`](../../README.md)
- **add** [`docs/architecture/ENGINE_ARCHITECTURE.md`](../../docs/architecture/ENGINE_ARCHITECTURE.md)
- **add** [`docs/development/DEVELOPMENT_ROADMAP.md`](../../docs/development/DEVELOPMENT_ROADMAP.md)
- **add** [`docs/development/PHASE_1.md`](../../docs/development/PHASE_1.md)
- **add** [`docs/research/METADATA_VALIDATION.md`](../../docs/research/METADATA_VALIDATION.md)
- **add** [`docs/research/RE_ENGINE_RESEARCH.md`](../../docs/research/RE_ENGINE_RESEARCH.md)
- **add** [`docs/research/RSZ_BINARY_FORMAT.md`](../../docs/research/RSZ_BINARY_FORMAT.md)

## Validation

### In the browser

Open the pull request's **Checks** tab. Verify the Linux and Windows jobs under **C++ CI**, the original **RSZ Schema Validation** job and the **Multi-Game RSZ Schema Validation** job. Open the corresponding run in **Actions** to download the Python regression report, original metadata reports and `reasy-metadata-validation`. The latter contains JSON reports only. Look for zero failed schemas in both loader summaries. The REasy results must still flag unknown tokens.

### Local tests without Visual Studio

Use a Linux terminal or Ubuntu under WSL. Install Git, a C++20 compiler, CMake 3.20 or newer, Make and Python 3. The tested Linux versions were GCC 14.2, CMake 3.31.10 and Python 3.12. CMake can fetch its hash-pinned nlohmann/json 3.12.0 dependency on first configure. With an existing 3.12.0 source tree, pass `-DFETCHCONTENT_SOURCE_DIR_NLOHMANN_JSON=/absolute/path/to/json` instead. Tests require no game installation or schema downloads.

From a new working directory while the review branch is available, run the following. If the branch is already checked out, start at the first CMake command in the repository root.

```bash
git clone --branch phase1/verified-baseline https://github.com/REClone-ART/REClone.git
cd REClone
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DRECLONE_BUILD_TESTS=ON
cmake --build build --parallel 3
ctest --test-dir build --output-on-failure
python3 -m unittest discover -s tests/tools -p "test_*.py" -v
```

Expect **7/7** CTest entries and **119** Python tests on the completed branch. Step 1 alone has 6 entries and 109 Python tests. Step 2 adds the seventh native entry. Step 3 adds ten Python tests. For a core-only build configure a separate `build-core` directory with `-DRECLONE_BUILD_CLI=OFF -DRECLONE_BUILD_TESTS=ON`. Its six CTest entries exclude CLI integration.

### Reproduce the pinned metadata results

These commands read public metadata and write only under the ignored `validation/` directory. Keep that directory private and free of concurrent writers. Each cache is reverified before use. The CLI invoked directly can inspect any path and cannot authenticate it.

```bash
python3 tools/rsz/download_schemas.py
python3 tools/rsz/compare_schemas.py
python3 tools/rsz/validate_schema_loader.py --cli build/apps/cli/reclone --require-complete-recognition

python3 tools/rsz/download_schemas.py --manifest tools/rsz/reasy_manifest.json
python3 tools/rsz/compare_schemas.py --manifest tools/rsz/reasy_manifest.json
python3 tools/rsz/validate_schema_loader.py --cli build/apps/cli/reclone --manifest tools/rsz/reasy_manifest.json
python3 tools/rsz/compare_parent_links.py
```

| Check | Expected observation |
| --- | --- |
| RE_RSZ | Eight strict passes, 28 pairs, 0 unknown tokens |
| REasy | One pass with no unknown tokens, seven loads with known unknowns, 0 failures, 28 pairs |
| Parent comparison | 409,035 declared REasy links, 0 missing local targets, 386,729 matching endpoint pairs, 22,306 differences |
| Exact unknown histogram | 118 RawBytes, 6 Bits, 3 MlShape, 3 Uint4 and 2 leading-space Quaternion occurrences |

Inspect `validation/loader/loader-validation.json` and `validation/reasy/loader/loader-validation.json`. See the [per-variant evidence](../research/METADATA_VALIDATION.md). To check only RE3 after downloading, run the following.

```bash
build/apps/cli/reclone schema inspect validation/reasy/schemas/rszre3.json --format reasy --resolution-details
python3 tools/rsz/audit_schema_types.py validation/reasy/schemas/rszre3.json validation/reasy/re3.csv --format reasy
```

Both commands should count 81,952 classes and 48,304 fields. The CLI should show 44,262 parent links, no missing parents and 14 unknown field occurrences. As negative controls, repeat the CLI command with `--strict` (expect exit 1), then with `--profile re2-legacy-re-rsz-56f45a8` (expect exit 2). Stop on unexpected differences. Compare revision, input hash, format and profile before considering a change to any expectation.

## Decision after review

The project can proceed to designing a bounded, read-only USER.2 inspection test. The next [roadmap gate](DEVELOPMENT_ROADMAP.md#first-task-after-phase-1) defines its acceptance criteria. No production field decoder, writer, editor, game assets or runtime compatibility claims are included in Phase 1.
