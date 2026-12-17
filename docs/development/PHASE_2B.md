# Phase 2B · Read RE3 game-rank fields

REClone can now show where a game-rank value came from in a standalone **RE3 non-RT USER.2 with RSZ v16**. Run the inspector on a local file and compare the reported offsets with a hex viewer. The original file stays untouched. The [structural inspector](PHASE_2A.md) remains the default.

## Run without an IDE

From the repository root in Linux or Ubuntu under WSL, use a C++20 compiler, CMake 3.20+, Make, Python 3 and the OpenSSL development package. See the [build notes](PHASE_2A.md#build-and-validate-without-an-ide) for Windows and dependencies. GitHub also runs the synthetic checks without a game installation.

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DRECLONE_BUILD_TESTS=ON
cmake --build build --parallel 3
ctest --test-dir build --output-on-failure
python3 -m unittest discover -s tests/tools
python3 tools/rsz/download_schemas.py --manifest tools/rsz/reasy_manifest.json --schema re3-legacy
cli=./build/apps/cli/reclone
schema=validation/reasy/schemas/rszre3.json
python3 tests/cli/rank_field_tests.py --cli "$cli" --schema "$schema"
```

Expect 10 CTest entries with Python and the CLI, 119 Python tool tests and four rank integration tests. Only the last suite here needs the downloaded schema. A separate core-only build with `-DRECLONE_BUILD_CLI=OFF` has eight CTest entries.

Set `sample` to the extracted file's full path. In WSL a Windows D drive usually appears under `/mnt/d/`. To locate a file below the extracted directory, run `find /mnt/d/RETOOL/re_chunk_000/natives/stm -iname gamerankparameterdata.user.2`. Choose the intended file if there are several matches.

```bash
sample="/path/to/gamerankparameterdata.user.2"
"$cli" user inspect "$sample" --profile re3-legacy --rank-fields "$schema"
"$cli" user inspect "$sample" --profile re3-legacy --rank-fields "$schema" --json
```

Keep the sample and its reports private. JSON includes individual values, the input digest and the complete payload through the original bits and gaps. To compare both producers and variants, download the [four RE3 snapshots](PHASE_2A.md#compare-the-four-re3-snapshots) and add `--catalog validation`. A catalog comparison alone leaves fields opaque.

## Reading the result

On the [studied sample](../research/RSZ_BINARY_FORMAT.md#study-of-one-re3-user-resource) the text view includes the following observation.

```text
0x7d8  #85.RankLimit  S32 = 20  0x00000014
```

Instance 85 is the root. The signed value 20 occupies four bytes at absolute offset `0x7D8`. The next array has its own count. The inspector derives every position by walking the data, so offsets and counts may differ on another input.

The report retains the version 1 structural keys and sets `scope` to `re3-rank-fields` and `rsz.fields_decoded` to true on success. Each `trace.rows` entry identifies one count, scalar, reference or array element.

| Key | How to interpret it |
| --- | --- |
| `instance`, `ordinal`, `name` | Look up type ID and CRC at `rsz.instances[instance]`. Field ordinal is zero-based in the pinned class |
| `kind`, `element` | A `count` row precedes each array, including empty arrays. An element has a zero-based index. Other rows have a null index |
| `file_offset`, `rsz_offset`, `payload_offset` | Three starts for the same span, measured from file, RSZ signature and payload respectively. Add `size` to obtain the exclusive end |
| `alignment`, `gap_before` | Align relative to payload byte zero. The hex string lists skipped bytes in file order immediately before the span |
| `bits`, `value` | Hexadecimal bit pattern and interpreted value. Read little-endian bytes. Negative zero and NaN payloads remain identifiable by bits. Non-finite JSON values use strings `NaN`, `+Infinity` and `-Infinity` |
| `target_type` | For `Object` the value indexes the instance table. The target's exact class name must match the declared type |

`trace.field_count` counts each declared field once per instance. Arrays contribute a count and zero or more element rows. `trace.references` includes repeated targets. `trace.revision` and `trace.sha256` identify the field schema. `catalog.status` describes only the optional four-snapshot comparison.

| Exit | Result with `--rank-fields` |
| ---: | --- |
| 0 | All field and reference checks passed. The catalog is `unchecked` when omitted or `non-rt-candidate` when supplied |
| 1 | File, schema, bounds, layout or reference error. See standard error. No partial field trace is emitted |
| 2 | Invalid command or options |
| 3 | The requested catalog comparison failed to select the non-RT variant uniquely. Only the structural report is emitted |

## Scope and trust boundary

1. The CLI hashes the same bytes it loads from the [full REasy snapshot](https://github.com/seifhassine/REasy/tree/51336e71740970d350af1a2827ce82d8bdfaf2da/resources/data/dumps). Both the compiled manifest pin and the validated field-layout digest must agree. Changing the pin requires new evidence. Same-width label swaps survive CRC and cursor checks. The non-RT RE_RSZ snapshot also lacks some reference target names.
2. Library callers must supply a successful `Re3UserReader` document and an independently authenticated registry to `user::observe_rank_fields`. The core checks the six supported ID/CRC and field-count combinations, one `offline.GameRankParameterData` root, empty resource and UserData tables and a four-byte-aligned absolute payload origin. It cannot authenticate an arbitrary in-memory registry.
3. Walk instances in table order and fields in declaration order. The supported descriptors are non-native one-byte `Bool` (0 or 1), four-byte `S32`, `F32` and `Object`, and arrays of `F32` or `Object`. Four-byte counts must fit both the remaining data and the 32,768-row output limit. The limit controls report size. Unknown extents, unsupported descriptors and unexplained tail bytes stop inspection.
4. After the last byte, resolve references in a second pass. Only root-to-child references are accepted. Null, self, out-of-range, unrelated and unreferenced child cases fail. Aliases are preserved. A same-class swap can still change gameplay meaning undetectably. These restrictions apply to this subset only.

## Evidence and limits

The first commit defines a hand-built synthetic file and its expected trace independently of the parser. Its RSZ base is 58 and the relative data offset is 86. The 37 rows include aliases, empty arrays and a nonzero three-byte gap. CI also checks same-width label swaps, a wrong target, single-value changes and non-finite float bits. Offline native tests cover every shorter prefix of a 128-byte synthetic payload, invalid descriptors, bad counts, graph errors, output limits and extra bytes.

Local checks on one private 3,364-byte resource and separate generated controls yielded the following results. No game resource, dump or private trace is required for CI.

| Check | Observation |
| --- | --- |
| Field identity and values | 322 field occurrences. All 641 rows agreed with the earlier reference trace, direct byte reads and values from previously captured REasy and REE-Lib exports at serialized precision |
| Payload accounting | 354 F32, 129 S32, 57 Bool, 84 references and 17 counts span 2,393 bytes. Another 171 gap bytes account for the entire 2,564-byte stream |
| Rejection | All 3,364 proper file prefixes and 243 individual changes to counts, Bool bytes, reference indices or CRCs were rejected by structural or field checks |
| Isolation | For each of 540 in-memory single-scalar changes only the intended value changed. Positions, identities and all other bit patterns stayed stable |
| Relocation | 24 generated controls varied the number of point instances and first-array length. The reader located the following array correctly each time |

The two external tools share related metadata. Their agreement supports this byte interpretation. The exact game patch, in-game behavior, RT variants and other USER classes remain unverified. Phase 2B exposes no writer or editor. [Phase 2C](DEVELOPMENT_ROADMAP.md) begins with a separate byte-preservation check before targeted edits.

## Commit guide

Base [8c235e6](https://github.com/REClone-ART/REClone/tree/8c235e6967b80168466f8ed824fe1581ab4cf9ee) includes Phase 2A. The review branch is `phase2b/re3-rank-fields`. Each link opens the complete file at the revision of this guide. Use **Raw** on GitHub to copy it. A file changed in two commits appears twice.

### 1. Specify an independent RE3 rank field trace before decoding

Construct a synthetic USER with a shifted RSZ base, unequal field values, empty arrays, repeated targets and nonzero padding. Require exact ordinals, spans, bits and rejection of changed labels.

- **add** [`tests/cli/rank_field_tests.py`](../../tests/cli/rank_field_tests.py)

### 2. Observe the bounded RE3 game-rank field stream without writes

Require an explicit, digest-verified REasy snapshot. Record scalar bits, array counts, offsets and gaps, then check every typed reference and require exact payload consumption before reporting any fields. Preserve structural mode by default.

- **update** [`apps/cli/main.cpp`](../../apps/cli/main.cpp)
- **update** [`apps/cli/user_inspector.cpp`](../../apps/cli/user_inspector.cpp)
- **add** [`include/reclone/user/re3_rank_fields.hpp`](../../include/reclone/user/re3_rank_fields.hpp)
- **update** [`src/CMakeLists.txt`](../../src/CMakeLists.txt)
- **add** [`src/user/re3_rank_fields.cpp`](../../src/user/re3_rank_fields.cpp)

### 3. Exercise malformed rank streams and verify the pinned CLI trace in CI

Cover payload truncation, descriptor and graph restrictions, array budgets and unconsumed bytes offline. Run the independent trace and isolated value changes against the verified REasy schema in the multi-game workflow.

- **update** [`.github/workflows/multi-schema-validation.yml`](../../.github/workflows/multi-schema-validation.yml)
- **update** [`tests/CMakeLists.txt`](../../tests/CMakeLists.txt)
- **update** [`tests/cli/rank_field_tests.py`](../../tests/cli/rank_field_tests.py)
- **add** [`tests/user/re3_rank_field_tests.cpp`](../../tests/user/re3_rank_field_tests.cpp)

### 4. Document the verified rank subset and its read-only boundaries

Explain the command-line workflow, schema identity, field locations and private verification results. Link every changed file and keep serialization and game-build compatibility behind separate tests.

- **update** [`README.md`](../../README.md)
- **update** [`docs/architecture/ENGINE_ARCHITECTURE.md`](../../docs/architecture/ENGINE_ARCHITECTURE.md)
- **update** [`docs/development/DEVELOPMENT_ROADMAP.md`](../../docs/development/DEVELOPMENT_ROADMAP.md)
- **update** [`docs/development/PHASE_2A.md`](../../docs/development/PHASE_2A.md)
- **add** [`docs/development/PHASE_2B.md`](../../docs/development/PHASE_2B.md)
- **update** [`docs/research/RSZ_BINARY_FORMAT.md`](../../docs/research/RSZ_BINARY_FORMAT.md)
