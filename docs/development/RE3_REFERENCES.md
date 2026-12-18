# RE3 non-RT reference data

**The resource resolver has 81 built-in version hints.** For example, a USER table entry for `run.mot` now looks for `run.mot.78`. An explicit `run.mot.79` stays unchanged. Physical file lookup still requires an exact key. The resolver never invents a platform, locale, streaming sibling or RT variant. Recognizing a file name does not decode its contents.

REClone can also read the five reference files locally. The [manifest](../../resources/ree-lib/manifest.json) stores their byte sizes, SHA-256 digests and the compact extension map. The map comes from `re3/file_extensions.json` in [REE-Lib-Resources at 3f14ace](https://github.com/kagenocookie/REE-Lib-Resources/tree/3f14ace91dff014b3767f124e5c67212e35c02e1/re3). The per-game and global version numbers agree. Descriptive fields differ, so lookup returns the per-game records. See the [upstream MIT license](../../resources/ree-lib/LICENSE), copyright 2025 shadowcookie, and [upstream credits](https://github.com/kagenocookie/REE-Lib-Resources/blob/3f14ace91dff014b3767f124e5c67212e35c02e1/README.md#credits).

### What happens to platform and language endings

The resolver recognizes 22 additional explicit suffixes, including `mov.1.stm` and `bnk.2.stm.en`. These only describe existing names. A logical reference like `sound.bnk` still yields `sound.bnk.2`. A mount containing only `sound.bnk.2.stm.de` will require that exact path. Choosing a language automatically would risk selecting the wrong resource.

In the [pinned REasy RE3 file list](https://github.com/seifhassine/REasy/blob/51336e71740970d350af1a2827ce82d8bdfaf2da/resources/data/lists/RE3_STM.list), 37,024 names end at the version and 3,361 have one of the explicit endings. The remaining `wwisefreearealist.wfa.2` has no entry in the REE-Lib map and stays unclassified. All 81 extension/version pairs occur in the list. BNK, MOV and PCK occur only with extra endings. This measures file names, independently of whether a particular mount contains the files.

## Import a GitHub ZIP on Windows

Run these commands from the REClone repository in PowerShell. Adjust the archive path to match the download. The [pinned ZIP](https://github.com/kagenocookie/REE-Lib-Resources/archive/3f14ace91dff014b3767f124e5c67212e35c02e1.zip) is an alternative if the upstream branch changes. Import needs Python 3 only.

```powershell
$zip = Join-Path $HOME 'Downloads\REE-Lib-Resources-master-1.zip'
python tools/rsz/ree_resources.py --archive "$zip"
python tools/rsz/ree_resources.py
```

The first command reads five specific members from the archive and checks each digest and the entire version map before writing. It creates `validation/ree-lib/re3/` and copies the license into `validation/ree-lib/`. The second command rechecks the local data offline. Both commands accept `--root <folder>` to change the cache location. Use a new folder for the first import. A complete matching cache can be reused. An incomplete or modified cache fails without replacing files. An existing extracted upstream folder containing `re3/` can also be checked directly with `--root` and no `--archive`.

No scripts from the archive run. Import follows no external URLs. The ignored `validation/` folder keeps the five inputs out of Git. The C++ build needs only the committed map and ordinary [build prerequisites](../../README.md#requirements).

## Inspect the data with REClone

For a Windows multi-configuration build from a developer shell, use the commands below. With a single-configuration generator the executable is usually `build/apps/cli/reclone.exe`. On Linux use `./build/apps/cli/reclone`.

```powershell
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DRECLONE_BUILD_TESTS=ON
cmake --build build --config Release --parallel 3
ctest --test-dir build -C Release --output-on-failure
$cli = '.\build\apps\cli\Release\reclone.exe'
& $cli reference inspect validation/ree-lib --profile re3-legacy
& $cli reference inspect validation/ree-lib --profile re3-legacy --lookup via.Transform
python tests/cli/reference_tests.py --cli "$cli" --root validation/ree-lib
```

The CLI verifies every input against its compiled pins before it prints a report. Use an exact, case-sensitive key. All matching categories are returned. Exit 0 means success, 1 indicates a read or verification error, 2 indicates incorrect usage and 3 means no lookup match.

| File | What REClone reads | Try with `--lookup` |
| --- | --- | --- |
| `file_extensions.json` | 81 file versions and their descriptive records | `mot` |
| `il2cpp_cache.json` | Cache version 2, 3,069 enums and 1,577 subclass lists. Lists can include the class itself | `JsonParser.Phase` |
| `efx_structs.json` | 146 effect attributes, 33 structures and 12 enums | `FixRandomGenerator` |
| `pfb_ref_props.json` | Six property IDs across five classes. Four are automatically detected. Two have no detection flag | `offline.FlashLight` |
| `rsz_patch.json` | 1,124 proposed field changes in 222 classes, retained in source order | `via.Transform` |

## Compare proposed field changes

The ZIP's RE3 index refers to an external REasy schema and an external file list. Neither is included. For this optional comparison install the two non-RT RE3 inputs from the [metadata catalog](METADATA_CATALOG.md) under `validation/schemas/rszre3.json` and `validation/reasy/schemas/rszre3.json`. The tool verifies them independently and leaves both unchanged.

```powershell
python tools/rsz/ree_resources.py --catalog validation
python tools/rsz/ree_resources.py --catalog validation --details > validation/ree-patch-details.json
```

| Exact label match within one class | RE_RSZ | REasy |
| --- | ---: | ---: |
| Original name occurs once | 997 | 157 |
| Original name occurs multiple times | 10 | 2 |
| Only the proposed replacement name occurs | 6 | 22 |
| Neither name occurs | 111 | 943 |
| Total suggestions | 1,124 | 1,124 |

For example, the pinned REasy class `via.motion.MotionJackFsm2` has `UserVariables` at zero-based positions 2 and 14. The detailed report includes both positions and keeps the proposed replacement separate. Even a unique label cannot establish the expected byte offset, alignment, type or target. Zero patches are applied. The comparison never merges subclass lists into the RSZ registry or treats prefab IDs as confirmed links.

## What remains

The upstream RE3 index gives paths to `escape/collision/ropewaycollisiondefinition.cdef.3` and `objectroot/dynamics/ropewaydynamicsdefinition.def.5`. The archive supplies neither binary. The resolver can propose those suffixes. It cannot generate the missing data or run physics. [Scene field decoding](DEVELOPMENT_ROADMAP.md) still needs field boundaries and reference semantics verified against actual bytes before scene reconstruction. Rendering, simulation and an independent runtime remain later milestones.

## Review on GitHub

Open **Checks** on the pull request. Linux and Windows compile the version table and check all 81 base suffixes and 22 explicit endings without a local cache. The multi-game job retrieves the five files from the exact upstream revision, exercises the native lookups and checks both columns of the comparison. The `reasy-metadata-validation` artifact includes `ree-references.json` with counts and digests. Source JSON files and private inputs stay out of the report artifact.

## Commit guide

Base [8c19cac](https://github.com/REClone-ART/REClone/tree/8c19cac1e6b0df5a5f7898a073ebc0d2a2247d08) includes scene inspection. Branch `resources/re3-reference-data`. Each file link below opens the complete file at this guide's revision. Choose **Raw** to copy it.

### 1. Use all 81 pinned RE3 non-RT file versions in resource lookups

Generate the candidate table at configure time from an attributed, compact reference manifest. Preserve explicit physical names, unresolved suffixes and the logical path limit. Test new USER dependency leaves and keep RT and locale selection out of the resolver.

- **add** [`resources/ree-lib/LICENSE`](../../resources/ree-lib/LICENSE)
- **add** [`resources/ree-lib/manifest.json`](../../resources/ree-lib/manifest.json)
- **update** [`src/CMakeLists.txt`](../../src/CMakeLists.txt)
- **add** [`src/re3_versions.cmake`](../../src/re3_versions.cmake)
- **update** [`src/resource/path.cpp`](../../src/resource/path.cpp)
- **update** [`tests/cli/resource_tests.py`](../../tests/cli/resource_tests.py)
- **update** [`tests/resource/catalog_tests.cpp`](../../tests/resource/catalog_tests.cpp)

### 2. Import five verified RE3 references offline and audit patch names

Read a fixed allowlist from the ZIP, verify each member and reuse only a matching local folder. Compare original and suggested labels against both pinned RE3 schemas without mutating either one. Preserve all matching field ordinals and report ambiguous identities.

- **add** [`tests/tools/test_ree_resources.py`](../../tests/tools/test_ree_resources.py)
- **add** [`tools/rsz/ree_resources.py`](../../tools/rsz/ree_resources.py)

### 3. Inspect verified RE3 reference metadata in the native CLI

Check all five files against the compiled pins before returning counts or a case-sensitive lookup. Keep enum values, subclass lists, effect descriptions, prefab detection flags and proposed field changes separate. Exercise all 81 physical suffixes without a download.

- **update** [`apps/cli/CMakeLists.txt`](../../apps/cli/CMakeLists.txt)
- **update** [`apps/cli/main.cpp`](../../apps/cli/main.cpp)
- **update** [`apps/cli/re3_pins.cmake`](../../apps/cli/re3_pins.cmake)
- **add** [`apps/cli/reference_command.cpp`](../../apps/cli/reference_command.cpp)
- **add** [`apps/cli/reference_command.hpp`](../../apps/cli/reference_command.hpp)
- **update** [`tests/CMakeLists.txt`](../../tests/CMakeLists.txt)
- **add** [`tests/cli/reference_tests.py`](../../tests/cli/reference_tests.py)

### 4. Check reference data alongside the two independent RE3 schema catalogs

Fetch just the five upstream files from the recorded commit for the multi-game check. Verify the native lookup and field name baselines. Publish only the summary alongside the existing reports.

- **update** [`.github/workflows/multi-schema-validation.yml`](../../.github/workflows/multi-schema-validation.yml)

### 5. Document offline RE3 reference setup, evidence and runtime limits

Show how to import the ZIP, inspect the five reference categories and audit patch labels. Explain what the resolver uses today and which field and scene checks still require binary evidence.

- **update** [`README.md`](../../README.md)
- **update** [`docs/development/DEVELOPMENT_ROADMAP.md`](../../docs/development/DEVELOPMENT_ROADMAP.md)
- **update** [`docs/development/RESOURCE_MOUNTS.md`](../../docs/development/RESOURCE_MOUNTS.md)
- **add** [`docs/development/RE3_REFERENCES.md`](../../docs/development/RE3_REFERENCES.md)

### 6. Recognize explicit STM and language suffixes in existing RE3 names

Cross-check qualified names against the REasy file list and the pinned extension metadata. Keep physical classification separate from the generation of dependency candidates.

- **update** [`README.md`](../../README.md)
- **update** [`docs/development/RE3_REFERENCES.md`](../../docs/development/RE3_REFERENCES.md)
- **update** [`resources/ree-lib/manifest.json`](../../resources/ree-lib/manifest.json)
- **update** [`src/re3_versions.cmake`](../../src/re3_versions.cmake)
- **update** [`src/resource/path.cpp`](../../src/resource/path.cpp)
- **update** [`tests/cli/reference_tests.py`](../../tests/cli/reference_tests.py)
- **update** [`tests/resource/catalog_tests.cpp`](../../tests/resource/catalog_tests.cpp)
- **update** [`tests/tools/test_ree_resources.py`](../../tests/tools/test_ree_resources.py)
- **update** [`tools/rsz/ree_resources.py`](../../tools/rsz/ree_resources.py)
