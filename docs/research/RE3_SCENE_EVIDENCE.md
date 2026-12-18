# Evidence for RE3 scene inspection

## Scope and reproducibility

The current implementation is a reconstruction from the resource mounting baseline. Earlier research and current tests answer different questions. The earlier account reported unpublished changes, including commits `3c579b9` and `e00c3c0`. Neither commit was available to compare. The implementation here was written independently from the documented file layout, the existing RSZ reader and the observations below. No game files or third-party source files accompany it.

### Reproduced with the replacement implementation

- [Independent Python controls](../../tests/cli/scene_inspector_tests.py) pack tables with Python `struct`. One control uses the reported camera header counts and offset, with invented relationships, paths and opaque data. The same layout also works at RSZ offsets 513 and 1,024. Structural reading preserves the complete input. Mounted and standalone observations agree.
- A generated non-RT scene contains seven non-null instance records. Both authenticated non-RT inputs match all seven. Both RT inputs disagree on all seven CRCs. The RT control produces `rt-only`. Matching records establish candidate metadata, never complete field-level compatibility.
- The [native controls](../../tests/scene/re3_scene_reader_tests.cpp) test every truncated prefix before a complete structural boundary, nonzero gaps, absent and aliased strings, invalid table extents, negative counts, wrong origins, overlap, broken references and a 20,000-folder chain with and without a cycle.
- The [folder audit](../../tools/rsz/validate_re3_scenes.py) checks SHA-256 independently, compares outer header counts and can compare all non-null rows against both local non-RT snapshots. A successful structural read can still contain an incomplete or incorrect opaque payload.

### Private verification of bundled metadata

The installed CLI read 40 Clocktower and eight system scenes from a private extraction. SHA-256 before and after each read matched the report. The aggregate counts were 1,049 game objects, 4,127 components, 164 folders, 293 prefab entries, 1,062 resource rows and 99 external UserData records. All 11,574 non-null instance records matched the non-RT REasy and RE_RSZ inventories by type and CRC in a separate folder audit. With the two bundled REasy-format schemas, 44 scenes produced a non-RT candidate. The remaining four had no non-null instances and returned `no-evidence`. No retail build identifier was established.

The camera header contains `53 43 4e 00` at zero, three game objects, 21 resources and `0x97e` at `0x38`. An earlier experimental reader reportedly rebuilt 48 scenes identically. The new checks cover structural reading and byte retention. Independent scene serialization remains open.

The local and bundled lists have 39,755 and 40,386 distinct paths respectively after lowercasing and slash normalization. Their intersection contains 38,973 names and their union 41,168. List membership cannot prove presence in a particular archive.

### Private field verification

A follow-up run of the [folder audit](../../tools/rsz/validate_re3_scenes.py) with `--fields` returned zero failures across the 48 files. The [Python verifier](../../tools/rsz/check_scene_fields.py) checked 44 populated traces against the original bytes. Four scenes had no non-null instances and no payload. The audit verified 97,945 field descriptors, 281,326 value entries, 67,175 gap bytes and 1,341,011 consumed payload bytes. Of the value entries, 1,551 remain opaque.

These results establish agreement between the C++ and Python readers under the same schema. The original hashes were unchanged. The check cannot establish a retail patch identity, the meaning of opaque values or a correct scene rewrite. The private files and detailed per-file reports stay outside the repository.

## Field identity

The non-RT REasy RE3 pin contains eight classes with repeated nonempty field names and twelve occurrences after each first occurrence. The C++ inspector prints every later ordinal alongside the first one with `--resolution-details`. The Python comparison JSON groups all positions under `repeated_field_names`. The checks are case-sensitive within one type ID.

In `via.render.ToneMapping` (`d0742287`, CRC `43607f87`), `EchoPrevRate` occurs at zero-based positions 20 and 24, both F32. The RE_RSZ input has the same ID, name and CRC but opaque `Data` at those positions. A camera experiment previously reported a byte difference at `0x10db`. The duplicate descriptors are reproducible. In a [hand-packed control](../../tests/cli/scene_field_tests.py), the decoder reads 0.125 at payload byte 236 and 0.875 at byte 252. The reported retail edit remains unverified.

Keep the schema digest, instance index, type ID, CRC, field ordinal and element index together. Names are labels. A name-keyed map would overwrite one value. The [field verifier](../../tools/rsz/check_scene_fields.py) independently walks earlier fields, alignment and array counts before checking each occurrence.

## Layout contract

All offsets and sizes below are in bytes, little-endian. The external selector is RE3 non-RT SCN.20. No independent scene-version discriminator is assumed in the signature.

| File position | Interpretation |
| --- | --- |
| 0 | Four-byte SCN signature including the terminating zero |
| 4 through 23 | Five 32-bit counts for game objects, resources, folders, prefabs and outer UserData |
| 24 through 63 | Five 64-bit file offsets for folders, resources, prefabs, outer UserData and RSZ |
| 64 | Game objects in 32-byte rows. GUID bytes, signed object and parent IDs, component count, opaque 16-bit word and signed prefab ID |
| Folder table | Two signed 32-bit object and parent IDs |
| Resource table | One path pointer in eight bytes. Accept the common representation with a zero upper word |
| Prefab table | Unsigned 32-bit path pointer and signed parent word |
| Outer UserData | Two 32-bit words and a file-relative 64-bit path pointer |
| Inner RSZ UserData | Instance index, hash and 64-bit path pointer relative to RSZ |

The reader follows declared offsets even at unaligned bases. Each table must fit before the following section. A zero table pointer is permitted for an empty table. Nonzero path pointers must lead to terminated UTF-16LE within the appropriate pool. Preserve aliases. The file limit is 64 MiB with at most 65,536 rows per table. Each path is limited to 4,096 UTF-16 units including the terminator and the scene to 2,097,152 such units, counting each occurrence. The component count is restricted to the common nonnegative signed 16-bit range. Future variants need independent tests.

An object or folder claims a slot. Components occupy the following slots. Parents must name another valid owner, and folders can only have folder parents. Walking parent links is iterative. Unclaimed slots are counted. The code checks the game object's prefab index but preserves the prefab row's parent word without assuming it identifies a particular folder. Payload fields, transforms and runtime types cannot be inferred from these checks.

## Community references and design decisions

| Pinned source | Use in REClone |
| --- | --- |
| [REasy RSZ structures](https://github.com/seifhassine/REasy/blob/51336e71740970d350af1a2827ce82d8bdfaf2da/file_handlers/rsz/rsz_file.py) | Cross-check header order, row widths, external UserData and the distinction between the outer and inner path pools |
| [RE-Engine-Lib SCN file](https://github.com/kagenocookie/RE-Engine-Lib/blob/b207aebb3fd29b5c39096ca69ff5691bc8bdd2f9/REE-Lib/RszFile/ScnFile.cs) | Confirm version-dependent field order, object-table indexing and the consecutive component slots. Keep older scene versions separate |
| [REE-Lib-Resources RE3 versions](https://github.com/kagenocookie/REE-Lib-Resources/blob/3f14ace91dff014b3767f124e5c67212e35c02e1/re3/file_extensions.json) | Cross-check SCN.20, PFB.17 and USER.2 suffixes. Treat correction patches and prefab property IDs as separately versioned evidence |
| [REE Content Editor scene loader](https://github.com/kagenocookie/REE-Content-Editor/blob/cf63f539f79663825e94812d216860080e4d9ea6/ContentEditor.App/CustomizedFileLoaders/SceneLoader.cs) | Keep parsed files separate from instantiated scene views. Preserve identity when multiple consumers share a resource |
| [ReachForGodot scene converter](https://github.com/kagenocookie/ReachForGodot/blob/665d1badcced0b6c45fc35e8713f5490d544504c/addons/ReachForGodot/RszInterop/Converters/ScnConverter.cs) | Study the boundary between imported folders, prefab nodes and exported tables before interpreting transforms or rebuilding a graph |

These projects share dependencies and assumptions. Consult the [source review](RE_ENGINE_RESEARCH.md) before considering any code reuse. Independently validate a real prefab with a populated reference table and known destination before implementing prefab editing.
