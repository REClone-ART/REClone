# Phase 2B.5 · Local RSZ metadata

**The original JSON is the loader input.** Keep the files on disk. A small manifest in Git identifies each snapshot by producer, revision, path and hashes. No dump download occurs during a build or a local import. The existing [RE3 reader](PHASE_2B.md) still checks the exact non-RT REasy digest before observing game-rank fields. Phase 2C byte preservation and editing remain separate work.

## Review on GitHub

Open the pull request's **Checks** tab. Look for both Linux and Windows builds, RSZ Schema Validation and Multi-Game RSZ Schema Validation. Open the multi-game run summary for the three rows below. The `reasy-metadata-validation` artifact includes the catalog and both REasy loader reports. Open a row in `loader-validation.json` for hashes, exact unknown tokens, strict mode and parent counts. GitHub runs this workflow without a game installation or local IDE.

| Inputs | Loaded | Strict runs | Classes | Fields | Unknown field occurrences |
| --- | ---: | ---: | ---: | ---: | ---: |
| RE_RSZ | 8/8 | 8 | 692,218 | 401,252 | 0 |
| REasy baseline | 8/8 | 1 | 713,649 | 414,045 | 132 |
| REasy research | 14/14 | 1 | 2,331,465 | 1,604,455 | 422 |

The 22 REasy snapshots total 3,045,114 class and 2,018,500 field occurrences. The 554 unknowns retain their original spellings. The 58,565 opaque `Data` fields form a separate category. DMC5 and RE7 legacy passed strict token inspection. For the other 20 dumps the validator compares each exact unknown-token histogram with its baseline. These tests establish reproducible metadata loading. Binary layout, game builds and runtime behavior require separate evidence.

## Import a local folder

Run from the repository root in PowerShell with Python 3. No compiler is needed for discovery. Use the extracted full JSON files. The first command only prints a report. The second requires all 22 REasy digests before installing any files.

```powershell
$folder = Join-Path $HOME 'Desktop\RE RSZ FILES JSON CHAT GPTS'
python tools/rsz/metadata_catalog.py "$folder"
python tools/rsz/metadata_catalog.py "$folder" --require reasy --install validation
```

The scan includes nested `.json` and `.txt` files up to 128 MiB each. Renamed files work. Reformatting, chat truncation or changed line endings change the digest. The report lists duplicate paths, unrecognized files and missing required pins. Treat local reports as private because they contain paths. To import a subset, omit `--require reasy`. Supply additional folders and use `--require all` for all 30 pins. An existing mismatched destination stops the import. Use a new empty cache for another revision.

| Source | Destination under the chosen cache |
| --- | --- |
| RE_RSZ | `schemas/` |
| REasy baseline | `reasy/schemas/` |
| REasy research | `reasy/research/schemas/` |

The repository ignores `validation/`. Only verified files are copied. Source filenames alone cannot select a producer. For example, both baseline catalogs contain `rszre3.json` with different bytes.

### Optional network acquisition

If the local input set is incomplete, these commands retrieve the pinned public versions. Each downloader checks cached files first and may replace a mismatched cache entry. Keep originals outside the cache. To stay offline, use only the importer and the validation commands.

```bash
python3 tools/rsz/download_schemas.py
python3 tools/rsz/download_schemas.py --manifest tools/rsz/reasy_manifest.json
python3 tools/rsz/download_schemas.py --manifest tools/rsz/reasy_research_manifest.json
```

## Validate without an IDE

Use the [build prerequisites](PHASE_2A.md#build-and-validate-without-an-ide) on Linux or WSL. The first configure may fetch the JSON dependency. For a fully offline build, point CMake's `FETCHCONTENT_SOURCE_DIR_NLOHMANN_JSON` at a local dependency source tree.

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DRECLONE_BUILD_TESTS=ON
cmake --build build --parallel 3
ctest --test-dir build --output-on-failure
python3 -m unittest discover -s tests/tools
```

With a built CLI and the local cache, all commands below work offline. Run the research validator alone to check just the 14 new inputs.

```bash
cli=./build/apps/cli/reclone
python3 tools/rsz/metadata_catalog.py --require all validation/schemas validation/reasy/schemas validation/reasy/research/schemas
python3 tools/rsz/validate_schema_loader.py --cli "$cli" --require-complete-recognition
python3 tools/rsz/validate_schema_loader.py --cli "$cli" --manifest tools/rsz/reasy_manifest.json
python3 tools/rsz/validate_schema_loader.py --cli "$cli" --manifest tools/rsz/reasy_research_manifest.json
python3 tools/rsz/compare_parent_links.py
python3 tests/cli/user_inspector_tests.py --cli "$cli" --catalog validation
python3 tests/cli/rank_field_tests.py --cli "$cli" --schema validation/reasy/schemas/rszre3.json
"$cli" schema inspect validation/reasy/research/schemas/rszreresistance.json --format reasy --research
```

Local checks ran 10 CTest entries, 131 Python tool tests and the eight USER and four rank integration tests using synthetic binaries. A separate core-only build passed eight CTest entries. A Linux AddressSanitizer and UndefinedBehaviorSanitizer build passed all 10 CTest entries.

## Individual REasy results

Counts apply to full dumps at [51336e7](https://github.com/seifhassine/REasy/tree/51336e71740970d350af1a2827ce82d8bdfaf2da/resources/data/dumps). Each class is stored once by ID. The loader keeps the field order supplied by the dump and never appends inherited fields.

| File | Group | Classes | Fields | Unknown | Declared parents |
| --- | --- | ---: | ---: | ---: | ---: |
| `rszre2.json` | Baseline | 56,763 | 37,863 | 6 | 38,491 |
| `rszre2rt.json` | Baseline | 80,239 | 46,612 | 1 | 42,434 |
| `rszre3.json` | Baseline | 81,952 | 48,304 | 14 | 44,262 |
| `rszre3rt.json` | Baseline | 88,437 | 52,833 | 8 | 47,092 |
| `rszre7.json` | Baseline | 48,451 | 40,778 | 0 | 34,975 |
| `rszre7rt.json` | Baseline | 79,447 | 48,471 | 19 | 43,286 |
| `rszre8.json` | Baseline | 114,898 | 51,684 | 12 | 71,907 |
| `rszre4.json` | Baseline | 163,462 | 87,500 | 72 | 86,588 |
| `rszdd2.json` | Research | 202,029 | 125,376 | 24 | 108,788 |
| `rszdmc5.json` | Research | 62,970 | 67,331 | 0 | 44,125 |
| `rszdrdr.json` | Research | 90,048 | 71,621 | 1 | 50,429 |
| `rszkunitsugami.json` | Research | 103,980 | 51,470 | 9 | 59,220 |
| `rszmhrise.json` | Research | 250,717 | 177,030 | 8 | 126,777 |
| `rszmhst3.json` | Research | 159,265 | 55,456 | 18 | 89,803 |
| `rszmhwa.json` | Research | 293,637 | 334,674 | 2 | 201,494 |
| `rszmhwilds.json` | Research | 323,072 | 281,249 | 3 | 194,337 |
| `rszo2.json` | Research | 58,369 | 43,086 | 22 | 32,075 |
| `rszoniwots.json` | Research | 174,401 | 126,467 | 3 | 96,876 |
| `rszpragmata.json` | Research | 120,192 | 64,395 | 7 | 68,460 |
| `rszre9.json` | Research | 179,236 | 76,648 | 16 | 98,760 |
| `rszreresistance.json` | Research | 97,592 | 48,896 | 9 | 55,217 |
| `rszsf6.json` | Research | 215,957 | 80,756 | 300 | 118,844 |

**Resistance** includes a producer warning about arrays. Its 5,312 shared class names leave 22,807 direct parent links ambiguous. Name lookup returns no unique class for those names. **RE9** has one missing parent for class ID `d2779db7`. Of 1,754,240 declared links, 1,731,432 have unique local targets. No registry supplies a fallback for another. See the [loading contract](../research/METADATA_VALIDATION.md#loading-contract).

## Review a candidate correction

Use `python3 tools/rsz/metadata_catalog.py validation/reasy/schemas --corrections proposals.json` for a separate, local JSON file. The file has a `sha256` for one discovered snapshot and a nonempty `candidates` array. Each entry supplies the exact class key `type_id`, original `crc`, zero-based `field_index`, the complete unchanged field object as `expected_field`, a different `candidate_type` and a nonempty `evidence` string. See the [synthetic example](../../tests/tools/test_metadata_catalog.py).

The checker rejects stale or duplicate targets and returns matching proposals under `review_only`. It checks that an evidence reference exists. A human must still verify the evidence. Proposals cannot change a registry, field layout, original file or any strict-mode result. The existing RE2 legacy profile remains separately selected.

## Commit guide

Base [bb1ed79](https://github.com/REClone-ART/REClone/tree/bb1ed7954a548e2af1ab79d84ec12dec0b495b14) includes Phase 2B. The review branch is `phase2b5/metadata-catalog`. Each path below opens the complete file at this guide's revision. Choose **Raw** on GitHub to copy the file.

### 1. Preserve ambiguous REasy classes by ID in opt-in research mode

Keep the legacy header comment separate from producer flags. Distinguish shared parent names from missing declarations and stop ancestry walks at unresolved edges. Cover strict mode, cycles and ID collisions.

- **update** [`apps/cli/main.cpp`](../../apps/cli/main.cpp)
- **update** [`include/reclone/rsz/schema/schema_loader.hpp`](../../include/reclone/rsz/schema/schema_loader.hpp)
- **update** [`include/reclone/rsz/schema/schema_registry.hpp`](../../include/reclone/rsz/schema/schema_registry.hpp)
- **update** [`src/rsz/schema/schema_loader.cpp`](../../src/rsz/schema/schema_loader.cpp)
- **update** [`src/rsz/schema/schema_registry.cpp`](../../src/rsz/schema/schema_registry.cpp)
- **update** [`tests/rsz/schema_source_tests.cpp`](../../tests/rsz/schema_source_tests.cpp)

### 2. Pin and verify the remaining fourteen full REasy dumps

Separate research inputs and reports from the two baseline manifests. Verify the MHWA Git LFS pointer and object, run the native loader against each pin and check exact unknown spellings and parent counts.

- **update** [`tests/cli/schema_inspector_tests.cmake`](../../tests/cli/schema_inspector_tests.cmake)
- **add** [`tests/tools/test_reasy_research.py`](../../tests/tools/test_reasy_research.py)
- **update** [`tools/rsz/compare_schemas.py`](../../tools/rsz/compare_schemas.py)
- **update** [`tools/rsz/download_schemas.py`](../../tools/rsz/download_schemas.py)
- **add** [`tools/rsz/reasy_research_manifest.json`](../../tools/rsz/reasy_research_manifest.json)
- **update** [`tools/rsz/schema_document.py`](../../tools/rsz/schema_document.py)
- **update** [`tools/rsz/validate_schema_loader.py`](../../tools/rsz/validate_schema_loader.py)

### 3. Discover and import pinned local schemas without network access

Match original files by digest across both producers. Keep conflicting cache entries intact and verify optional correction proposals against exact fields for review only.

- **add** [`tests/tools/test_metadata_catalog.py`](../../tests/tools/test_metadata_catalog.py)
- **add** [`tools/rsz/metadata_catalog.py`](../../tools/rsz/metadata_catalog.py)

### 4. Exercise all thirty metadata inputs in the multi-game workflow

Retain the strict and RE3 regression steps. Validate the research manifest and offline inventory, then publish aggregate counts and JSON reports without schema data.

- **update** [`.github/workflows/multi-schema-validation.yml`](../../.github/workflows/multi-schema-validation.yml)

### 5. Document the Phase 2B.5 local workflow and per-dump validation results

Link the complete files, describe offline setup and record the remaining metadata uncertainties and read-only boundaries.

- **update** [`README.md`](../../README.md)
- **update** [`docs/development/DEVELOPMENT_ROADMAP.md`](../../docs/development/DEVELOPMENT_ROADMAP.md)
- **add** [`docs/development/PHASE_2B5.md`](../../docs/development/PHASE_2B5.md)
- **update** [`docs/research/METADATA_VALIDATION.md`](../../docs/research/METADATA_VALIDATION.md)
