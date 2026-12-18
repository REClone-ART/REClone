# Inspect RE3 USER.2 and RSZ v16

Use this command on one extracted, standalone file. It opens the input for reading and prints a report. It does not open a PAK, follow dependencies, decode field values or save changes.

```bash
./build/apps/cli/reclone user inspect /path/to/gamerankparameterdata.user.2 --profile re3-legacy
```

The explicit profile selects the **RE3 non-RT USER.2 envelope**. The inspector reads the inner RSZ version from the bytes and requires **v16**. The outer header does not prove a specific game, suffix or build. The default metadata result is `unchecked` even if the filename looks familiar. Add `--json` for a machine-readable trace on standard output.

## Build and validate without an IDE

From GitHub, the pull request's **Checks** tab shows both native platforms and the two metadata workflows. The multi-game job includes the catalog tests below. The [commit guide](#commit-guide) links the complete files. Use **Raw** on GitHub to copy each file if needed.

For a local build use Linux or an Ubuntu terminal under WSL. The prerequisites are Git, a C++20 compiler, Make, CMake 3.20 or newer, Python 3 and the OpenSSL development package (`libssl-dev` on Ubuntu). Windows builds use the system CNG library for SHA-256. Core-only builds require neither crypto dependency. The first CMake configure may download the existing hash-pinned JSON library.

From the review branch's repository root, run the following.

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DRECLONE_BUILD_TESTS=ON
cmake --build build --parallel 3
ctest --test-dir build --output-on-failure
python3 -m unittest discover -s tests/tools
```

At the original USER inspection revision with the CLI and Python interpreter available, expect **9 CTest entries** and **119 Python tool tests**. The USER CLI tests generate their own binary inputs. The catalog case runs separately with verified files. A separate build with `-DRECLONE_BUILD_CLI=OFF` has seven CTest entries at that revision. See [The rank reader](RE3_RANK_FIELDS.md) for updated counts and opt-in field inspection. For native Windows with a single-configuration generator use `build/apps/cli/reclone.exe`. From WSL, drive D ordinarily appears under `/mnt/d/`.

### Compare the four RE3 snapshots

The basic inspector works offline without metadata. For an evidence check, download both RE3 variants from each of the [original manifests](../research/METADATA_VALIDATION.md). The downloader verifies the original bytes and reuses matching local cache entries.

```bash
python3 tools/rsz/download_schemas.py --schema re3-legacy --schema re3-rt
python3 tools/rsz/download_schemas.py --manifest tools/rsz/reasy_manifest.json --schema re3-legacy --schema re3-rt
python3 tests/cli/user_inspector_tests.py --cli build/apps/cli/reclone --catalog validation
```

All eight CLI checks should pass. The catalog case covers non-RT, RT-only, ambiguous, empty, mixed-revision and split-producer controls. The latter is constructed so that combining rows across sources would produce a false match.

To inspect a local sample, set `sample` to its path. Keep game resources outside the checkout. The second command independently compares the input digest, offsets, counts, object indices and every instance record with Python's `struct` module. It also checks that the original bytes remain unchanged.

```bash
sample="/path/to/gamerankparameterdata.user.2"
./build/apps/cli/reclone user inspect "$sample" --profile re3-legacy --catalog validation --json
python3 tests/cli/user_inspector_tests.py --cli build/apps/cli/reclone --catalog validation --sample "$sample"
```

Omit `--catalog validation` from both commands to verify structure alone. The tests use no private sample in CI. The optional local check reads a supplied file and writes no artifact.

## Interpret the report

JSON report version 1 uses integer byte offsets. Type IDs and CRCs use fixed-width hexadecimal strings. The input's SHA-256 covers the entire original standalone file. The report excludes the local file path and contains no payload bytes.

| Key | Meaning |
| --- | --- |
| `profile`, `user.selected_version` | The requested interpretation. No game-build detection |
| `user.resources`, `user.userdata` | Count and original absolute table offset. An empty table can still have a pointer |
| `rsz.file_offset`, `rsz.size` | The interval begins at the declared pointer and ends at the supplied EOF. Trailing bytes remain opaque |
| `rsz.sections` | Object, instance, UserData and payload locations. Each absolute file position equals the RSZ base plus the relative position. A zero inner UserData pointer appears as JSON null |
| `rsz.objects`, `rsz.instances` | Original root order and every table slot, including slot 0 when present. An instance offset locates its type and CRC record, never a decoded field |
| `rsz.payload_size`, `rsz.fields_decoded` | Bytes from the declared data offset to EOF. Fields remain undecoded even for a complete metadata match |
| `catalog.snapshots` | Per-source revision, verified digest, match and conflict counts, and the first conflicting instance if present |

### Exit codes

| Code | Meaning |
| ---: | --- |
| 0 | Structural success without catalog checking (`unchecked`), or a non-RT candidate with no RT candidate (`non-rt-candidate`) |
| 1 | File access, input bounds, unsupported layout, hash, schema or other inspection error. Diagnostics go to standard error |
| 2 | Invalid command or missing or conflicting options |
| 3 | Structure was readable and a report was emitted, but the catalog did not uniquely support the selected variant |

CMake derives four identities from the existing manifests. Reconfigure and rebuild when the pins change. The CLI hashes the same bytes it loads, processes one snapshot at a time and requires **all** non-null ID/CRC pairs to match within a single snapshot. At least one complete non-RT match is needed for a positive catalog result. Neither RT snapshot may also match. Examine the individual sources for disagreements.

`ambiguous` means both variants have a full candidate. `rt-only` means only an RT candidate matched. `unmatched-or-mixed` means no individual snapshot explains every row. `no-evidence` means there are no non-null instances. Missing or altered catalog files are errors. No result authorizes automatic schema patching, field decoding or writing.

## Evidence and supported subset

The [REasy header and table structures](https://github.com/seifhassine/REasy/blob/51336e71740970d350af1a2827ce82d8bdfaf2da/file_handlers/rsz/rsz_file.py#L348-L485), [REE-Lib USER reader](https://github.com/kagenocookie/RE-Engine-Lib/blob/b207aebb3fd29b5c39096ca69ff5691bc8bdd2f9/REE-Lib/RszFile/UserFile.cs) and [REE-Lib record models](https://github.com/kagenocookie/RE-Engine-Lib/blob/b207aebb3fd29b5c39096ca69ff5691bc8bdd2f9/REE-Lib/RszFile/RszModels.cs) provide the comparison points. See the [earlier field and container study](../research/RSZ_BINARY_FORMAT.md) for the limits of that evidence.

- The reader supports a 48-byte little-endian prefix. The shared first 40 bytes contain `USR\0`, three 32-bit words and three 64-bit pointers at `0x10`, `0x18` and `0x20`. REasy reads another eight bytes. REE-Lib writes a 40-byte structure then aligns. Preserve the final word without assigning semantics. Inputs with a nonzero info count are outside this subset.
- Outer resource and UserData records occupy 8 and 16 bytes respectively in this layout. Capacity and order must fit before the declared RSZ base. A zero table pointer is allowed only with zero rows. The resource record is two 32-bit words in REasy and a 64-bit offset in REE-Lib. The accepted subset requires a zero upper word. No guess is made for conflicting forms.
- A nonzero path pointer must start in the relevant string region and have a two-byte terminator before the section limit, on the same code-unit boundary. Outer path pointers are file-relative. Inner v16 UserData pointers are RSZ-relative. The check covers storage, without resolving names or targets. Inner UserData instance indices must refer to non-null slots.
- The accepted nonempty instance table starts with a zero ID and CRC. Later slots require nonzero type IDs and roots require nonzero in-range indices. These are restrictions of this inspector. Other layouts need their own evidence. The reader never scans for replacement signatures or rounds a declared table offset.
- Operational limits are 64 MiB per USER file, 65,536 records per table and 128 MiB per catalog file. These are application budgets. The reader retains the prefix and raw RSZ block in owned storage, plus the structural reader's payload and record copies. Memory use can exceed input size.

### Observed local results

The private RE3 sample measured 3,364 bytes. The native CLI and independent byte checks agreed on the following observations. These values are regression evidence for that one file. The implementation uses no fixed sample offsets or game-specific class constants.

| Observation | Result |
| --- | --- |
| RSZ base and extent | File `0x30` through `0xD24` exclusive, 3,316 bytes |
| Instance table | RSZ `+0x34`, file `0x64`, 86 slots including null |
| Root | Object index 85, type `0xea1ef438`, CRC `0x2e1d92af` |
| Payload | RSZ `+0x2F0`, file `0x320`, 2,564 opaque bytes |
| Candidate evidence | Both non-RT snapshots matched all 85 non-null occurrences. Each RT snapshot found those IDs with 85 CRC differences |

The local structural sweep rejected the 800 proper prefixes ending before the declared payload start. All remaining 2,564 shorter prefixes still had intact tables and passed. This differs from the earlier fixture-specific field walker, which could test the expected field stream. The source file was unchanged.

An independent check also compared 196 generated or rebuilt file occurrences across the earlier 44 original controls, 88 tool rebuilds and 64 path-length controls. The latter included 32 deliberate mismatches between an outer resource path and a serialized field. Both sets were structurally readable. Recognizing those semantic conflicts requires later field and dependency work.

## Commit guide

The branch starts from [973651f](https://github.com/REClone-ART/REClone/tree/973651fbb5dc82daacbc0a4cd3be87aa948d06d3). Each heading and paragraph gives the commit title and description. Each path links to the full file in the current revision. On GitHub, use **Files changed** for diffs or **Raw** on a linked file for copyable contents.

### 1. Bound the RE3 USER.2 envelope and reuse the RSZ v16 reader

Read the selected standalone layout without scanning or changing offsets. Validate table capacity, path spans, null records and external indices before returning owned bytes. Add allocation limits and synthetic boundary tests.

- **update** [`include/reclone/rsz/rsz_reader.hpp`](../../include/reclone/rsz/rsz_reader.hpp)
- **add** [`include/reclone/user/re3_user_reader.hpp`](../../include/reclone/user/re3_user_reader.hpp)
- **update** [`src/CMakeLists.txt`](../../src/CMakeLists.txt)
- **update** [`src/rsz/rsz_reader.cpp`](../../src/rsz/rsz_reader.cpp)
- **add** [`src/user/re3_user_reader.cpp`](../../src/user/re3_user_reader.cpp)
- **update** [`tests/CMakeLists.txt`](../../tests/CMakeLists.txt)
- **add** [`tests/user/re3_user_reader_tests.cpp`](../../tests/user/re3_user_reader_tests.cpp)

### 2. Expose read-only USER inspection and verified RE3 catalog comparison

Require an explicit profile and report the input digest, section origins, roots, type IDs and CRCs in text or JSON. Derive four SHA-256 pins from the existing manifests and compare complete snapshots independently. Keep ambiguous and mixed inputs distinct.

- **update** [`apps/cli/CMakeLists.txt`](../../apps/cli/CMakeLists.txt)
- **update** [`apps/cli/main.cpp`](../../apps/cli/main.cpp)
- **add** [`apps/cli/re3_pins.cmake`](../../apps/cli/re3_pins.cmake)
- **add** [`apps/cli/sha256.cpp`](../../apps/cli/sha256.cpp)
- **add** [`apps/cli/sha256.hpp`](../../apps/cli/sha256.hpp)
- **add** [`apps/cli/user_inspector.cpp`](../../apps/cli/user_inspector.cpp)
- **add** [`apps/cli/user_inspector.hpp`](../../apps/cli/user_inspector.hpp)

### 3. Verify USER traces and exercise competing metadata in CI

Generate synthetic controls independently with Python struct. Check JSON ranges, every table record, digest stability and error exits. Run catalog cases in the multi-game workflow and allow a local read-only sample check.

- **update** [`.github/workflows/multi-schema-validation.yml`](../../.github/workflows/multi-schema-validation.yml)
- **update** [`tests/CMakeLists.txt`](../../tests/CMakeLists.txt)
- **add** [`tests/cli/user_inspector_tests.py`](../../tests/cli/user_inspector_tests.py)

### 4. Document the USER inspector, evidence and validation workflow

Explain the supported USER subset, offset origins, metadata outcomes and limits. Record the private structural comparison without distributing input bytes and link every changed file with its validation instructions.

- **update** [`README.md`](../../README.md)
- **update** [`docs/architecture/ENGINE_ARCHITECTURE.md`](../../docs/architecture/ENGINE_ARCHITECTURE.md)
- **update** [`docs/development/DEVELOPMENT_ROADMAP.md`](../../docs/development/DEVELOPMENT_ROADMAP.md)
- **add** [`docs/development/RE3_USER.md`](../../docs/development/RE3_USER.md)
- **update** [`docs/research/RSZ_BINARY_FORMAT.md`](../../docs/research/RSZ_BINARY_FORMAT.md)

## Next gate

The rank reader starts by specifying an independent field trace for a generated control before adding the first decoding rule. The trace must retain absolute and relative ranges, alignment origin, gap bytes, raw bits, array counts and field identity. Include a same-width label swap that still reaches the final cursor. The [development roadmap](DEVELOPMENT_ROADMAP.md) keeps editing, rebuilding, deployment and game behavior under separate gates.
