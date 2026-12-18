# REClone baseline audit

The reference is [ba834b517356606925afd7f556481b872b47e122](https://github.com/REClone-ART/REClone/tree/ba834b517356606925afd7f556481b872b47e122).
The inventory below matches all 44 paths and Git blob IDs in that tree. It describes the **starting revision**. Use
`git ls-tree -r ba834b5` to check identities. The development branch keeps the original eight RE_RSZ inputs as controls.

## Reproduced before changes

On Linux with GCC 14.2, CMake 3.31.10, C++20 and nlohmann/json 3.12.0, a Release build with the CLI and tests enabled passed 6/6 CTest entries. Python discovery passed 109 tests (36 downloader, 34 comparison, 39 native validation). The original eight pins had 692,218 class occurrences and 401,252 field occurrences. All 28 schema pairs were compared. These are counts across snapshots, including repeated definitions.

Earlier instrumentation of this same tree measured 938/1,150 native line records with GCC coverage in Debug, excluding dependencies and tests. The Python unit suite covered 588/647 statements and 170/202 branches. The standalone audit command ran separately. These are historical measurements, including C++ template records. Dashes below indicate no separate measurement. The totals cover neither Windows behavior nor game compatibility.

## Findings in priority order

1. **Block writes.** The library exposes a writer declaration without a definition. Linking a call to `RszWriter{}.write({})` fails. No client should call it. Raw preservation is optional and structural success can occur on a prefix. On seven research files every prefix ending at the declared payload start passed the structural reader. A future field validator must check the complete requested value spans and report all unconsumed regions. Keep ambiguous files read-only.
2. **Separate source identity from interpretation.** The original class parser ignored explicit parents. The original CLI rejected the REasy root metadata key, while the independent Python audit counted that key as a class in 15 of 22 full snapshots. RE7 demonstrates that a header may be absent. Preserve the producer's input, require an explicit format where needed and check hashes outside the parser. Never import RE2 correction rules into REasy. Apply no fallback between revisions.
3. **Protect boundaries.** The original C++ registry detects duplicate IDs and names. Keep duplicate JSON detection before DOM construction. Keep field order, unknown tokens, native flags and explicit ancestry. An exact class CRC is insufficient evidence for field identity. Defer ambiguous widths, shifts and graph rewrites until independent evidence exists.
4. **Control resource use before wider exposure.** A chunked file read still accumulates the whole input, and JSON loading adds a second representation. The RSZ document can own both the raw block and copies of payload and records. Introduce explicit byte, count, nesting and allocation budgets before processing untrusted asset collections. A future bounded subreader must retain its backing storage and offset origin.
5. **Replace fragile reporting contracts incrementally.** Python parses English CLI labels. Quoted strings may contain control characters. Keep validation on verified inputs, reject missing or duplicate counts and plan a versioned machine-readable report. The verifier and inspector reopen the same path separately, so use a trusted cache without concurrent writers.
6. **Keep the build honest.** Editor and runtime toggles currently add no corresponding targets. CI runs native tests on Linux and Windows. Python discovery and the eight-pin checks have separate workflow triggers. A local Release run alone cannot establish CI success. The research downloader handles ordinary blobs, and LFS inputs need pointer and object verification separately.

## Per-file review at the starting revision

Coverage is covered / instrumented, measured as C++ line records or Python statements. Test entries below name the behavior exercised. The final column records a limit or a follow-up at the time of the audit.

| File | Git blob prefix | Coverage | Observation | Boundary or missing check |
| --- | --- | ---: | --- | --- |
| `.github/workflows/ci.yml` | `97ddb9512e` | — | Linux and Windows jobs configured. Local measurements use Linux. | This workflow runs the native tests. Python tests run separately. |
| `.github/workflows/multi-schema-validation.yml` | `6952755285` | — | Verifies eight pin identities, pairwise results and loader behavior. | Requires eight variants explicitly. Expand that check alongside any future manifest change. |
| `.github/workflows/schema-validation.yml` | `5a33ee9122` | — | Checks the RE2 pin and invokes the metadata audit. | The single pin does not contain a REasy metadata root. |
| `.gitignore` | `db83a9d841` | — | The validation cache is excluded as intended. | A fresh checkout requires separate schema acquisition. |
| `CMakeLists.txt` | `63d249308b` | — | C++20 and the pinned JSON dependency configured successfully. | Tests default off. Editor and runtime flags provide no build targets yet. |
| `LICENSE` | `8a7956ba7a` | — | REClone has an MIT license. | Upstream metadata and sample rights must be evaluated separately. |
| `README.md` | `5e06f5a46a` | — | Pinned totals and reported test counts reproduced. | Binary reading is partial. Writing and game acceptance are outstanding. |
| `apps/cli/CMakeLists.txt` | `cd49f05d23` | — | The reclone CLI target links and runs. | No binary editing CLI target. |
| `apps/cli/main.cpp` | `d878aac565` | 270/422 | Profile, schema inspection and error paths exercised. | The largest unexecuted section formats diagnostic type names. |
| `docs/research/rsz-extended-field-types.md` | `df0c2502da` | — | Enum, Area and Cone are covered by recognition tests. | Their actual layouts need independent examples. |
| `docs/research/rsz-re2-legacy-type-audit.md` | `29af85ba00` | — | RE2 candidate rules refer to the correct pinned revision. | 598 candidates and 24 unresolved entries require further validation. |
| `include/reclone/core/binary_reader.hpp` | `670064875b` | — | Header compiles alone. Integer, string and alignment primitives are exercised. | The caller owns the input buffer lifetime. |
| `include/reclone/rsz/rsz_document.hpp` | `c569151e9e` | — | Raw section and data copies match the tested inputs. | No decoded field or dependency graph. |
| `include/reclone/rsz/rsz_header.hpp` | `4fbb22fa44` | — | Version and section offsets retained for v8 and v16. | The legacy layout tag has no v3 reader. |
| `include/reclone/rsz/rsz_instance_info.hpp` | `c3cc8df27f` | — | Type ID and CRC extracted from standard records. | The earlier external UserData sample set had 12 instances without populated associations. |
| `include/reclone/rsz/rsz_reader.hpp` | `b2d94be28b` | 3/3 | Success and error states exercised by structural tests. | A successful result cannot certify a complete field stream. |
| `include/reclone/rsz/rsz_writer.hpp` | `b0332cd166` | — | Declaration compiles in isolation. | A direct call fails at link time. Implementation is planned. |
| `include/reclone/rsz/schema/class_definition.hpp` | `b0181ec098` | — | ID, name, CRC and field vector retained. | parent_name exists but the current loader leaves it empty. |
| `include/reclone/rsz/schema/field_definition.hpp` | `8eacaced4a` | — | Size, alignment, array, native and source tokens preserved. | Type recognition gives no guarantee of byte width. |
| `include/reclone/rsz/schema/field_type_resolution.hpp` | `3f471ded49` | 12/12 | Reported type and candidate interpretation are separate. | A candidate still needs a binary example. |
| `include/reclone/rsz/schema/field_type_resolver.hpp` | `2a9ac2edf5` | 5/5 | The profile is explicitly selected. | Unrecognized spellings must remain distinguishable. |
| `include/reclone/rsz/schema/schema_loader.hpp` | `474e48a470` | 14/14 | Permissive loading can record unknown tokens in diagnostics. | Strict mode stops at the first unsupported token. |
| `include/reclone/rsz/schema/schema_profile.hpp` | `ff8b759b9e` | 8/8 | Generic and RE2 legacy profiles are present. | Selecting a profile does not authenticate a file. |
| `include/reclone/rsz/schema/schema_registry.hpp` | `b005613ee8` | 50/54 | Numeric and named lookups, collision checks and CRC equality. | Exception rollback on lines 81–85 lacks direct coverage. |
| `src/CMakeLists.txt` | `1f94c77895` | — | Four production translation units in the core library. | Writer implementation absent. |
| `src/core/binary_reader.cpp` | `0f19ea9d39` | 121/125 | Bounds checks and alignment tests pass. | Big-endian 32-bit and 64-bit branches need direct tests. |
| `src/rsz/rsz_reader.cpp` | `57c6de65bd` | 127/140 | All 1,408 shortened inputs ending before the declared payload were rejected. | All seven inputs ending at the payload start still passed structural reading. |
| `src/rsz/schema/field_type_resolver.cpp` | `d23da330c0` | 48/48 | All instrumented lines ran. Existing RE2 candidate rules are profile-specific. | The 11 additional spellings remain unknown in the loader. |
| `src/rsz/schema/schema_loader.cpp` | `4fd62a43f5` | 280/319 | Strict loading passes for all eight pins. | REasy metadata keys and unrecognized type tokens need source-specific handling. |
| `tests/CMakeLists.txt` | `8b6e3886bc` | — | Six CTest entries ran with CLI and tests enabled. | CLI tests depend on CLI being enabled. |
| `tests/cli/schema_inspector_tests.cmake` | `96ca50df88` | — | Schema profiles, reports and option handling. | Cover more diagnostic field labels. |
| `tests/core/binary_reader_tests.cpp` | `194fca249b` | — | Primitive reads, position and bounds checks. | Broaden big-endian reads. |
| `tests/rsz/field_type_resolver_tests.cpp` | `bd1688f75c` | — | Candidate rule and generic token tests. | Add the 11 REasy spellings as preservation cases. |
| `tests/rsz/rsz_reader_tests.cpp` | `b341e810c2` | — | Constructed v8 and v16 section checks. | Add nonempty records with known paths and instance associations. |
| `tests/rsz/schema_loader_tests.cpp` | `eda8489c18` | — | Strict, permissive, invalid input and metadata cases. | Add source-specific metadata and parent retention tests. |
| `tests/rsz/schema_registry_tests.cpp` | `2c7671172d` | — | Collisions, unnamed classes and lookup checks. | Exercise rollback on interrupted secondary insertion. |
| `tests/tools/test_compare_schemas.py` | `4b2ac0a769` | — | Cross-schema counts and comparisons. | Exercise full and stripped representations separately. |
| `tests/tools/test_download_schemas.py` | `4ed5db3095` | — | Manifest, cache and digest validation. | Include a Git LFS pointer versus object case when supported. |
| `tests/tools/test_validate_schema_loader.py` | `ff5ef9815d` | — | Loader status, counts and provenance checks. | Add a structured output contract if the CLI gains JSON reporting. |
| `tools/rsz/audit_schema_types.py` | `87d0c3cd9e` | 0/39 | Separate experiment ran all 22 REasy full dumps. | Counts the metadata root as one class in 15 files. The unit suite misses this script. |
| `tools/rsz/compare_schemas.py` | `817a19c84c` | 227/232 | Compares all 28 pairs of the eight verified pins. | Metadata comparisons cannot certify binary equivalence. |
| `tools/rsz/download_schemas.py` | `18e17e7427` | 175/185 | All eight downloads match the pinned Git object IDs and SHA-256 values. | New source formats and Git LFS need separate verification. |
| `tools/rsz/schema_manifest.json` | `d4cbdf8fd3` | — | Eight snapshots independently rehashed. | One producer and one revision. REasy sources require separate entries. |
| `tools/rsz/validate_schema_loader.py` | `36f7667615` | 186/191 | Checks file provenance and baseline statistics before reporting success. | Statistics depend on the wording of CLI output. |

## Initial regression additions

The binary primitive suite now exercises big-endian 32- and 64-bit values. The structural suite uses synthetic inputs with a one-root table at RSZ+0x34, nonzero gaps, both UserData row widths, a one-byte overlap, every prefix before the data section and a deliberately empty payload. The tests enforce current reader behavior without assigning meanings to unknown payload bytes.

To repeat coverage on a clean checkout, configure a separate Debug build with `-DCMAKE_CXX_FLAGS="--coverage -O0 -g"`, enable tests, build and run CTest. Run `gcovr -r . --filter '^(src|include|apps)/' build-coverage` with that build directory. For Python use `coverage run --branch --source=tools/rsz -m unittest discover -s tests/tools` followed by `coverage report`. Source edits and compiler versions can change the denominators.
