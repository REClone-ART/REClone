# Resource mounts and archive inspection

Index a local `natives/stm` or `natives/x64` directory or a plain `KPKA` 4.0 archive. Search by virtual path, read a resource directly from its mount, trace declared USER dependencies or extract a single verified copy. All sources are opened read-only. The CLI does not write archives or search game directories.

## Choose the native root

Run `reclone resource profiles` to see the compiled list paths, counts, Git revision and SHA-256 digests. With `--bundled-names`, REClone uses exactly one [Ekey list](../../resources/metadata/ekey.json) for the chosen profile. See the [source notice](../../resources/metadata/path_lists/NOTICE.txt). The older REasy list stays outside the package. An explicit `--names <file>` selects a separate custom list.

| Loose mount | Profiles | Paths in profile order |
| --- | --- | --- |
| `--x64 <dir>` | `re2-legacy`, `re7-legacy` | 43,219 and 60,043 |
| `--stm <dir>` | `re3-legacy`, `re3-rt`, `re3z-rt` | 40,405, 40,475 and 38,942 |
| `--stm <dir>` | `re2-rt`, `re2z-rt`, `re7-rt` | 42,237, 37,609 and 56,792 |

```bash
reclone resource list --profile re7-legacy --x64 /path/to/natives/x64 --limit 5
reclone resource list --profile re3-legacy --pak /path/to/plain-v4.pak --bundled-names
```

These eight bundled profiles support listing, byte inspection and extraction within the archive limits below. A profile identifies a path namespace. It cannot authenticate a game build or add support for another archive layout. Only `re3-legacy` enables suffix hints, USER parsing, dependencies, game-rank inspection and scene decoding. Z lists retain independent identities.

## Optional Steam dictionaries

The [catalog](../../resources/metadata/ekey.json) also defines 17 profiles with 2,148,368 paths. They use the same archive limits as the bundled profiles. The CLI works offline. An optional list is needed only for resolving archive names with `--bundled-names`. The build and tests never fetch these dictionaries.

| Root | Additional profile IDs |
| --- | --- |
| `x64` | `dmc5` |
| `stm` | `re4`, `re7z-rt`, `re8`, `re8z`, `re9`, `reresistance`, `reverse` |
| `stm` | `dd2`, `drdr`, `kunitsugami`, `mhrise`, `mhws`, `o2`, `onimushawots`, `pragmata`, `sf6` |

Use `reresistance` for Ekey's `RER` and `reverse` for Re:Verse (`RERE`). Z releases and Re:Verse have independent dictionaries without an automatic schema association.

From the repository root in PowerShell, select one of these approaches. Point `$cli` to your installed executable. Adjust the example drive and folder to match your local copy.

```powershell
$cli = "./out/reclone/bin/reclone.exe"
# Use your own Ekey Projects directory
python tools/install_path_lists.py --cli $cli --source "D:\REE.PAK.Tool\Projects" --profile re4
# Or fetch the same file at the catalog revision
python tools/install_path_lists.py --cli $cli --download --profile re4
& $cli resource profiles
```

Repeat `--profile` or substitute `--all` for every registered profile. All optional files total 180,414,530 bytes. Use only lists you have permission to use. The installer checks the executable's catalog, file size, Git blob ID and SHA-256. It publishes verified files beside the CLI using a hard link on the same filesystem. It requires a filesystem that supports hard links, such as NTFS. Existing mismatches stop installation without overwriting the file. The CLI verifies the selected dictionary again. After installing to another location, rerun the installer there.

To reproduce the offline hash check, install the optional Python `mmh3` package and run `python tools/verify_path_lists.py --cli $cli` after staging all lists. Limit the check with `--profile re4` for one installed dictionary. The script creates temporary KPKA 4.0 indexes using independently computed UTF-16LE keys. All 2,508,090 names across 25 profiles matched with zero duplicate hashes within each profile. This checks name resolution only. Retail game builds can contain other entries and archive versions.

## Start with an extracted RE3 folder

Use the repository root in an Ubuntu terminal or WSL. The [build instructions](../../README.md#requirements) require no IDE. The CLI writes JSON to standard output. The examples below assume the extracted files are already on a locally accessible drive. Adjust the mount location if necessary.

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DRECLONE_BUILD_TESTS=ON
cmake --build build --parallel 3
ctest --test-dir build --output-on-failure
cli=./build/apps/cli/reclone
stm=/mnt/d/RETOOL/re_chunk_000/natives/stm
rank=escape/userdata/system/gamerankparameterdata.user.2
"$cli" resource list --profile re3-legacy --stm "$stm" --limit 10
"$cli" resource inspect "$rank" --profile re3-legacy --stm "$stm"
"$cli" resource deps "$rank" --profile re3-legacy --stm "$stm"
```

The path above occurs in the community RE3 STM list. Presence on your machine depends on what you extracted. Select the `stm` folder itself. The scanner adds `natives/stm/` once. It walks the directory for each command. A missing target produces a JSON report with exit code 3.

For a native Windows CLI build, PowerShell uses the same arguments. Point `$cli` at the actual executable, including the `Release` directory for a multi-configuration build.

```powershell
$cli = '.\build\apps\cli\reclone.exe'
$stm = 'D:\RETOOL\re_chunk_000\natives\stm'
$rank = 'escape/userdata/system/gamerankparameterdata.user.2'
& $cli resource inspect $rank --profile re3-legacy --stm $stm
```

Listing, SHA-256, structural USER inspection and table dependencies need no RSZ dump. Use a [verified local REasy schema](METADATA_CATALOG.md#import-a-local-folder) for the optional [game-rank fields](RE3_RANK_FIELDS.md). On a supported input, `inspection` contains the same report as `user inspect` on the standalone bytes.

```bash
"$cli" resource inspect "$rank" --profile re3-legacy --stm "$stm" \
  --rank-fields validation/reasy/schemas/rszre3.json
```

## Inspect a PAK or an overlay

Replace the example paths with a compatible local archive and, optionally, a text list of ASCII paths. A list is useful for inventory. An exact path lookup hashes the supplied name directly.

```bash
pak=/path/to/plain-v4.pak
names=/path/to/RE3_STM_Release.list
"$cli" resource list --profile re3-legacy --pak "$pak" --names "$names" --offset 0 --limit 50
"$cli" resource inspect "$rank" --profile re3-legacy --pak "$pak"
"$cli" resource inspect "$rank" --profile re3-legacy --pak "$pak" --stm "$stm" --prefer-last
"$cli" resource extract "$rank" --profile re3-legacy --pak "$pak" --output ./rank-copy.user.2
```

- **List.** The default page contains up to 200 rows. Use `next_offset` with `--offset` to continue. `--limit` accepts 1 through 1,000. IDs are local to the current catalog. Mount order follows the command. Loose rows sort by their original relative spelling. Archive rows retain table order and report the full 64-bit `attributes` word in hex alongside the decoded `codec`. An unknown archive hash is still visible.
- **Names.** Use one full or root-relative path per line. A leading UTF-8 BOM and CRLF are accepted. Duplicate normalized keys are counted. The CLI reports names without indexed matches and retains distinct candidate names. `name_evidence` distinguishes `loose-file`, `list-candidate` and `hash-only`. Hash agreement cannot establish unique original spelling. `profile_suffix` is a path hint and is empty for unknown suffixes.
- **Overlays.** Repeated `--pak` and `--stm` mounts default to ambiguity on a duplicate hit. `--prefer-last` permits selection of one unique entry in the last matching mount. A duplicate in that mount or a known collision between different keys still blocks selection. Inspect `match.candidates` and `match.selected`. The order is an explicit user choice. It does not claim to reproduce game load order.
- **Inspect.** The SHA-256 covers decoded bytes. Only `.user.2` invokes the existing RE3 USER.2 reader and requires inner RSZ v16. A `.user.3` or `.mesh` entry can be read as bytes without receiving a field interpretation. The CLI never chooses a schema from a path alone.
- **Extract.** Choose a new file in a trusted directory outside all mounted loose trees. The source remains mounted read-only. The CLI stages the bytes, compares them with a fresh source read and publishes using a no-replacement hard link as in [The export workflow](RE3_RANK_EXPORT.md#undo-and-failure-handling). The destination filesystem must support hard links. No path inside the archive determines the destination. Use `--expect-sha256 <64-hex-digits>` on inspect or extract for an independent digest check. Without it, `digest_checked` is false. The archive checksum word is reported as opaque metadata.
- **Exit codes.** 0 means success, 1 means a filesystem, format, verification or budget failure, 2 means invalid command arguments, and 3 returns a report with unresolved or ambiguous lookup results. Keep sensitive paths and field reports local.

## Trace dependencies

### Trace USER tables

For USER.2 roots, `resource deps` follows table references. It uses the structural reader first, then walks three tables. Each edge retains its source entry, table, row ordinal, file-relative record and string offsets, original path and target resolution. Repeated occurrences stay separate. Inner UserData also carries its instance index.

| Table | Record stride | String pointer |
| --- | ---: | --- |
| `user.resources` | 8 | At row start relative to file. The validated upper word is zero |
| `user.userdata` | 16 | At row + 8 relative to file |
| `rsz.userdata` | 16 | At row + 8 relative to RSZ. The report converts to file coordinates |

Unversioned table paths receive one candidate from the [81-entry RE3 non-RT profile](RE3_REFERENCES.md). The seven original examples are shown below. Explicit versions are preserved. No locale, RT, DLC or streaming sibling is inferred.

| Extension | USER | PFB | SCN | MESH | TEX | MDF2 | RTEX |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Candidate suffix | 2 | 17 | 20 | 1902042334 | 190820018 | 13 | 4 |

An absent pointer produces `absent`. Non-ASCII UTF-16 paths retain their original code units and stay unresolved. Invalid paths never become filesystem accesses. A selected USER.2 is followed once. `cycle` marks an active ancestor and `shared` marks a previously visited child. Other formats are leaves whose existence is indexed. No mesh, scene or prefab contents are inferred. Empty tables do not establish that the object fields contain no dependencies.

### Resolve RE3 motion banks

Use a virtual path relative to the mounted `natives/stm` directory. Substitute a bank that exists in your installation. A bank may also come from a supported archive.

```sh
reclone resource deps path/to/animation.motbank.3 --profile re3-legacy --stm /path/to/natives/stm
reclone resource deps path/to/animation.motbank.3 --profile re3-legacy --pak base.pak --stm /path/to/overrides --prefer-last
```

[The native loader](../../src/resource/dependencies.cpp) returns a `MotionBankDependencies` object. Bank fields and ordered target matches share row indices. Each selected entry ID owns one parsed MOTLIST.99 directory in `lists`. The CLI reports one summary per distinct entry with motion, tree and empty slot counts. Entry IDs are local to the catalog. Repeated paths retain their individual bank IDs and masks. The first occurrence is `followed` and subsequent references are `shared`.

The first two edges represent optional UVAR.2 and JMAP.11 paths. They are indexed leaves. Null pointers are `absent` and do not count as unresolved. Each MOTLIST row follows in file order. The loader uses the explicit RE3 non-RT profile and never substitutes another version. Non-ASCII names remain visible but the ASCII catalog cannot resolve them. A mismatched target family or suffix yields `unsupported-target`. Unresolved edges produce a partial report and exit code 3. Malformed selected banks or motion lists fail with exit code 1. This operation does not choose a clip, evaluate a pose or modify a file.

| Budget | Limit per motion bank |
|---|---:|
| Bank rows | 4,096 |
| Candidate indices | 65,536 |
| Distinct selected lists | 1,024 |
| Slots across selected lists | 65,535 |
| Decoded bank and list input | 128 MiB total, also subject to the per-entry read limit |

#### Evidence

Four community banks in [EMV-Engine](https://github.com/alphazolam/EMV-Engine/tree/a8a89961fde640d542afc72bd66fd8e12f3b82b3/Enhanced%20Model%20Viewer/natives/stm/escape/character/player) also appear byte-identically in [EMV-Engine-SILVER](https://github.com/SilverEzredes/EMV-Engine-SILVER/tree/bf19509bf3aaaa6b60d26dc255e258b203ad0b96/Enhanced%20Model%20Viewer/natives/stm/escape/character/player). Each path below is relative to that player directory. Count each Git blob once.

| Community bank | Rows | Bank ID range |
|---|---:|---:|
| `pl0000/animation/pl0000body_cutscenes.motbank.3` | 33 | 644–676 |
| `pl0000/animation/pl0000face_cutscenes.motbank.3` | 32 | 710–741 |
| `pl2000/animation/pl2000body_cutscenes.motbank.3` | 89 | 335–423 |
| `pl2000/animation/pl2000face_cutscenes.motbank.3` | 87 | 0–86 |

An independent Python `struct` read of the [bank layout](LEGACY_DIRECTORIES.md#re3-motion-bank-records) matched all 241 ordered paths, IDs, types and masks. The types, masks and optional pointers were zero. All 241 distinct names occur with `.99` in the legacy RE3 dictionary and `.524` in the RT dictionary. A bare name cannot select a build.

With only the four banks mounted, all 241 targets were missing. With generated MOTLIST.99 controls at the same virtual paths in raw-DEFLATE test archives, all 241 resolved and parsed. Input bytes remained unchanged. [Regression tests](../../tests/cli/resource_tests.py) use generated files only, including nonzero optional pointers, duplicate rows, overlay collisions and malformed lists. No community or retail binaries are bundled.

#### Original bank checks

An independent read of 18 distinct original banks agreed with the CLI on all 93 paths, IDs, types, masks and optional pointers. Every bank had a UVAR path and none had a JMAP path. Of these, 17 banks referenced 89 rows in the RE3 legacy list. The four rows of another bank matched only the Resistance list among the five dictionaries checked. That bank shares a filename with a different RE3 bank. Keep their contents and profiles separate.

For the RE3 test, put the original lists at the exact virtual paths requested by each bank when a single distinct payload was available for that filename. The loose files had lost their original directories, so this tests a reconstructed mount. Preserve multiple names for byte-identical data. The installed CLI followed 35 of 89 rows, covering 31 of 71 distinct paths and 207 direct motion slots. Five banks had every list. All 17 correctly reported incomplete graphs with exit code 3 because the referenced UVAR files were absent. This checks directory traversal. It does not establish a binding to the original archive, clip selection or playback.

## Read limits and supported layouts

| Item | Policy |
| --- | --- |
| Mounts | Up to 32 sources, 500,000 total entries and 1,000,000 directory visits. Depth at most 64 below a root. Reject symlinks, Windows reparse points and special files encountered in a tree |
| Paths | Relative ASCII, at most 1,024 bytes including prefix. Fold ASCII case and separators. Reject absolute paths, drive names, dot segments, trailing spaces or dots, and invalid characters. Preserve internal leading spaces |
| Names | Up to 32 MiB, 500,000 lines and 16 distinct candidates per hash |
| PAK | Little-endian `KPKA` 4.0 only, 16-byte header, zero feature flags, 48-byte records. Require disjoint nonempty spans after the table except for the exact shared DEFLATE records below. Reject unsupported attributes, embedded child footer, negative or out-of-range extents and truncation |
| Codecs | `0` stored with equal sizes, `0x1`, `0x801` and `0x1001` raw DEFLATE, `2` one standard Zstandard frame. No fallback guessing. Reject extra compressed bytes or output-length mismatch. Zstandard window capped at 8 MiB |
| Read budget | 64 KiB chunks. Both encoded and decoded sizes must fit `--max-bytes`, default 64 MiB, ceiling 256 MiB. Listing does not decompress or verify all entries |
| Cache | Per-session FIFO, up to 256 resources and 32 MiB by default. Extraction bypasses the cache. Library callers may keep returned immutable byte buffers after eviction |
| USER graph | 32 active levels, 1,024 USER nodes, 16,384 edges, 65,536 candidate indices, 2,097,152 UTF-16 code units and 128 MiB of decoded USER input. The existing per-USER limit is 64 MiB |

Use stationary, trusted local mounts. The catalog retains open archive streams and checks size and modification time before and after reading. Loose files open on demand. A same-size replacement with a preserved timestamp can escape those checks. Use a trusted digest for identity. Library callers can supply a `std::stop_token` in `Options` for cooperative cancellation between records, chunks and graph steps. A single catalog is for one thread. The code does not interrupt blocked filesystem operations.

CMake prefers installed zlib and Zstandard. The [codec configuration](../../cmake/ResourceCodecs.cmake) pins fallback source archives and SHA-256 values. For an offline build provide installed codecs or set `FETCHCONTENT_SOURCE_DIR_RECLONE_ZLIB` and `FETCHCONTENT_SOURCE_DIR_RECLONE_ZSTD` to their unpacked source roots. The original JSON library's offline override still applies.

## Verification and evidence

- The [REasy header, table and reader](https://github.com/seifhassine/REasy/blob/51336e71740970d350af1a2827ce82d8bdfaf2da/file_handlers/pak/pakfile.py), [writer](https://github.com/seifhassine/REasy/blob/51336e71740970d350af1a2827ce82d8bdfaf2da/file_handlers/pak/writer.py), [hash construction](https://github.com/seifhassine/REasy/blob/51336e71740970d350af1a2827ce82d8bdfaf2da/file_handlers/pak/utils.py) and [seed](https://github.com/seifhassine/REasy/blob/51336e71740970d350af1a2827ce82d8bdfaf2da/utils/hash_util.py) informed the supported subset. The lower 32 bits hash the lowercase path, the upper 32 the uppercase path, using MurmurHash3 x86_32 on UTF-16LE with seed `0xffffffff`.
- The eight bundled Ekey profiles contain 359,722 entries in total. Independently hashing each list into a synthetic plain KPKA 4.0 archive produced zero unmatched names and zero duplicate keys within each profile. This exercise checked name lookup only.
- In an earlier comparison, all **40,386** names in the [pinned RE3 STM list](https://github.com/seifhassine/REasy/blob/51336e71740970d350af1a2827ce82d8bdfaf2da/resources/data/lists/RE3_STM.list) matched the independent Python mmh3 results. Four names contain significant leading spaces in a component. The list also supplies the seven candidate suffixes above.
- Local comparison used four resources, including the private RE3 sample, in each of three generated archives. A Python 3.12 harness used REasy's reader, writer and hash functions, adapted import and worker setup, and used Python zlib for raw DEFLATE compression. All **12** extractions matched the originals and reader output. The loose file and all three archives reproduced the earlier **641-row** game-rank inspection. The private file had no rows in the three dependency tables.
- Additional local checks compared 60 cases across chunk boundaries and read an entry at a sparse offset above 4 GiB. Generated cross-mount USER controls exercise missing paths, aliases and cycles. See [the earlier evidence](../research/RE_ENGINE_RESEARCH.md#dependencies-and-archives) for why empty tables and path lists need cautious interpretation.
- Local Release, sanitizer and bundled-codec builds each passed 14 tests. The core-only build passed 10. The 131 Python tool tests and 18 existing CLI integration tests passed. These earlier checks used generated archives.

### Shared DEFLATE payloads

The [REE-Lib reader](../../third_party/references/serialization/REE-Lib/Pak/PakFile.cs#L89-L106) and [REasy reader](https://github.com/seifhassine/REasy/blob/97d2435db38e0a5c826453ba58fd3952c8af518a/file_handlers/pak/pakfile.py) take the codec from the low four bits. REClone checks the entire word. One original plain KPKA 4.0 patch provided the following evidence.

| Attributes | Rows | Reader rule |
| --- | ---: | --- |
| `0x1` | 34 | 31 independent payloads and three that other rows also reference |
| `0x801` | 64 | Require exactly one `0x1` row in the same archive with identical offset, stored size, decoded size and checksum word |
| `0x1001` | 18 | Read as independent raw DEFLATE streams with no overlap |

The shared groups contained 60, 4 and 3 rows including their respective `0x1` rows. The catalog checks ranges independently of table order. Each path keeps its own row ID. A duplicate path hash still requires the usual ambiguity checks. Equality of checksum words is a consistency check only.

A separate Python table walk and raw zlib decode agreed with all 116 native reads by SHA-256. The 52 distinct payloads totaled 90,827,846 decoded bytes. The bundled `re3-rt` list supplied 112 candidate paths. Four rows remained hash-only and were read by catalog index. Single-file extraction reproduced the original decoded bytes for one row of each attribute value and left the archive unchanged.

These rules cover the observed records. Other attribute combinations, partial overlaps, encrypted or remapped archives, game load order and archive writing remain outside this check. [Generated tests](../../tests/cli/resource_tests.py) exercise sharing and rejection without distributing game files.

## Commit guide

Base [1a4acea](https://github.com/REClone-ART/REClone/tree/1a4aceab5e4b34a133ebe6b4d9e05107bbc1d3d6) includes the export workflow. Each link opens the complete file at this guide's revision. Use **Raw** to copy it. A file touched by more than one commit appears under each relevant title.

### 1. Index RE3 STM directories and plain KPKA 4.0 with bounded reads

Normalize and hash explicit paths, preserve archive rows and duplicate candidates, and require an explicit overlay preference. Stream stored, raw DEFLATE and Zstandard entries into bounded buffers. Check cache eviction, source changes and stop tokens.

- **update** [`CMakeLists.txt`](../../CMakeLists.txt)
- **add** [`cmake/ResourceCodecs.cmake`](../../cmake/ResourceCodecs.cmake)
- **add** [`include/reclone/resource/catalog.hpp`](../../include/reclone/resource/catalog.hpp)
- **add** [`include/reclone/resource/path.hpp`](../../include/reclone/resource/path.hpp)
- **update** [`src/CMakeLists.txt`](../../src/CMakeLists.txt)
- **add** [`src/resource/catalog.cpp`](../../src/resource/catalog.cpp)
- **add** [`src/resource/pak.cpp`](../../src/resource/pak.cpp)
- **add** [`src/resource/pak.hpp`](../../src/resource/pak.hpp)
- **add** [`src/resource/path.cpp`](../../src/resource/path.cpp)
- **update** [`tests/CMakeLists.txt`](../../tests/CMakeLists.txt)
- **add** [`tests/resource/catalog_tests.cpp`](../../tests/resource/catalog_tests.cpp)

### 2. Trace RE3 USER resource and UserData paths in a separate bounded pass

Keep table ordinals, both offset origins, UTF-16 spelling and RSZ instance indices. Follow selected USER.2 children once, mark cycles and aliases, and report missing or unsupported targets without guessing field-level dependencies.

- **add** [`include/reclone/resource/dependencies.hpp`](../../include/reclone/resource/dependencies.hpp)
- **update** [`src/CMakeLists.txt`](../../src/CMakeLists.txt)
- **add** [`src/resource/dependencies.cpp`](../../src/resource/dependencies.cpp)

### 3. Expose resource listing, verified extraction and USER inspection through the CLI

Reuse the existing USER inspector and schema verification on mounted bytes. Report logical paths, mount IDs, ambiguity and digest evidence. Publish only to a new explicit destination outside loose mounts and compare staged bytes with a fresh read.

- **update** [`apps/cli/CMakeLists.txt`](../../apps/cli/CMakeLists.txt)
- **update** [`apps/cli/main.cpp`](../../apps/cli/main.cpp)
- **add** [`apps/cli/resource_command.cpp`](../../apps/cli/resource_command.cpp)
- **add** [`apps/cli/resource_command.hpp`](../../apps/cli/resource_command.hpp)
- **update** [`apps/cli/staged_output.cpp`](../../apps/cli/staged_output.cpp)
- **update** [`apps/cli/user_inspector.cpp`](../../apps/cli/user_inspector.cpp)
- **update** [`apps/cli/user_inspector.hpp`](../../apps/cli/user_inspector.hpp)

### 4. Exercise codecs, dependency links and failure handling on generated resources

Independently pack KPKA tables and USER records. Cover exact bytes, output refusal, truncation, corrupt streams, unsupported flags, version selection, repeated paths, ambiguous lookups, cycles and bounds on every CLI build with Python.

- **update** [`src/resource/pak.cpp`](../../src/resource/pak.cpp)
- **update** [`tests/CMakeLists.txt`](../../tests/CMakeLists.txt)
- **add** [`tests/cli/resource_tests.py`](../../tests/cli/resource_tests.py)

### 5. Distinguish physical names, candidate names and version hints in reports

Identify the seven measured RE3 STM suffixes independently of byte validation. Show when a lookup has only a hash or a candidate name from a list and keep the original spelling of loose files.

- **update** [`apps/cli/resource_command.cpp`](../../apps/cli/resource_command.cpp)
- **update** [`include/reclone/resource/path.hpp`](../../include/reclone/resource/path.hpp)
- **update** [`src/resource/path.cpp`](../../src/resource/path.cpp)
- **update** [`tests/cli/resource_tests.py`](../../tests/cli/resource_tests.py)

### 6. Document RE3 resource commands, archive evidence and coverage limits

Show offline and WSL usage, file identification, candidate resolution, graph traversal and extraction safety. Record the generated archive comparison and the open validation work on shipping files.

- **update** [`README.md`](../../README.md)
- **update** [`docs/architecture/ENGINE_ARCHITECTURE.md`](../../docs/architecture/ENGINE_ARCHITECTURE.md)
- **update** [`docs/development/DEVELOPMENT_ROADMAP.md`](../../docs/development/DEVELOPMENT_ROADMAP.md)
- **add** [`docs/development/RESOURCE_MOUNTS.md`](../../docs/development/RESOURCE_MOUNTS.md)
- **update** [`docs/research/RE_ENGINE_RESEARCH.md`](../../docs/research/RE_ENGINE_RESEARCH.md)
