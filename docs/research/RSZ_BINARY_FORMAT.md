# RSZ evidence and decoder prerequisites

## What REClone reads today

The [USER inspector](../development/RE3_USER.md) validates one outer layout before delegating the bounded inner span to this reader. The version and offset table below describe the inner reader alone.

[RszReader](../../src/rsz/rsz_reader.cpp) consumes a bounded span starting at the RSZ signature. The following table describes checks in that implementation for little-endian versions 8 and 16. It is not a general specification for other versions. Offsets in this table are relative to the inner block.

| Position | Current interpretation | Check or retention |
| --- | --- | --- |
| `0x00` | 32-bit signature `0x005A5352` | Require signature and enough bytes for version |
| `0x04` | 32-bit version | Accept 8 and 16 under the standard layout |
| `0x08, 0x0C, 0x10` | Signed 32-bit counts for objects, instances and UserData | Reject negatives, validate full table extents before allocation |
| `0x14` | 32-bit reserved value | Retain in `flags`, meaning unresolved |
| `0x18, 0x20, 0x28` | 64-bit instance, data and UserData section offsets | Validate order and range, permit zero UserData offset only for zero rows |
| `0x30` | Object table, 4 bytes per entry | Each index must be below the instance count |
| Declared instance offset | 8 bytes per record | Read type ID and CRC without consulting a schema |
| Declared UserData offset | Capacity for 24 bytes per v8 row or 16 per v16 row | Bounds only. Row contents and links remain undecoded |
| Declared data offset | Opaque bytes through end of supplied span | The caller must establish the end. Optional raw preservation retains the full span |

For fixed records require `start <= limit`, positive stride and `count <= (limit - start) / stride`. The [synthetic regression suite](../../tests/rsz/rsz_reader_tests.cpp) tests truncation, a one-byte overlap and a table at `RSZ+0x34`. Never impose a new alignment on an explicit table pointer. A structurally valid result can have zero payload bytes. Before assigning a field value, check the selected schema, version and remaining bytes independently.

## Study of one RE3 USER resource

A private, extracted `gamerankparameterdata.user.2` was supplied as RE3. It is consistent with the older non-RT metadata. Its exact build remains unknown. No game files, raw field traces or game-derived fixtures are distributed here. This table describes one observation only. The offsets are absolute file positions unless marked relative.

| Evidence | Observation |
| --- | --- |
| Container | 3,364 bytes, USR signature, no resource or UserData rows, inner pointer at `0x20` with value `0x30` |
| Inner document | RSZ v16, one root index 85, 86 slots including null slot 0, six distinct non-null type and CRC pairs |
| Instance records | Start at `0x64`, corresponding to `RSZ+0x34` |
| Field stream | `[0x320, 0xD24)`, 2,564 bytes. The study attributed 2,393 to fields and counts, and 171 to 57 three-byte gaps |
| Root | `offline.GameRankParameterData`, ID `ea1ef438`, CRC `2e1d92af`, first field at `0x7C4` |
| Independent checks | `RankLimit` was 20 at `0x7D8`. The first elements of three arrays appeared at `0x7E0`, `0x834` and `0x888`. Each array had its own count |
| Trace | 322 field occurrences. 641 entries comprise 17 counts, 84 references and 540 scalar values (354 F32, 129 S32, 57 Bool) |

The separate research walker was relinked against the baseline library and loaded unmodified REasy JSON through the new format. It reproduced the earlier trace byte for byte and rejected all 3,364 proper prefixes and 243 targeted mutations (17 counts, 84 references, 57 Bool bytes and 85 CRCs). The walker's assumptions included one root, no external data, specific reachable classes and exact end of input. Those are fixture checks. [The rank reader](../development/RE3_RANK_FIELDS.md) now implements a separate read-only observer for this subset. The CLI requires explicit selection and the pinned REasy bytes. The table above still describes the structural reader alone.

The two non-RT sources agreed on all six ID/CRC pairs. The RT source differed in CRC even where field descriptions agreed. The older RE_RSZ input supplied exact declared target names for 5 of 84 reference occurrences, while REasy supplied all 84. The [separate damage tool](https://github.com/Moehammered/re3r-tools-da-modifier/blob/4402a6d63ced26729cf290e8cec3f4588e21da4e/RE3R_Tools_DA_Modifier/RE3R_Tools_DA_Library/DADamageParser.cs) corroborated 40 floats in the first two arrays. Fixed offsets failed on rearranged controls. Never hard-code this table as a parser.

### REClone export checks

[The export workflow](../development/RE3_RANK_EXPORT.md#verification-evidence) tested every scalar occurrence above in isolation. The writer preserves the original header, table positions and gaps. After changing one value the CLI requires all other bytes to match and restores through an inverse operation. This evidence covers byte storage on the studied layout. The game build and acceptable gameplay values remain unknown.

### Earlier experiments and negative controls

- REasy preserved the entire sample on a no-op rebuild. Each of 540 isolated scalar edits matched a change restricted to its original span, reopened and reverted exactly. REE-Lib moved the instance table to `RSZ+0x38`. The pointer change and relocation accounted for 685 differing bytes with an identical payload. Distinguish original identity from identity after normalization.
- A deliberately wrong schema swapped two array labels while preserving CRCs and widths. The rebuild still matched its input. Editing the first player value then changed `0x834` instead of `0x7E0`. Swapping references yielded another counterexample. Of 3,486 pairs, type checks rejected 2,137 and allowed 1,349 same-type swaps. Validate roles, order and aliasing separately.
- A generated RE3 corpus exercised 13,266 classes with fields, including array lengths zero, one and two. The generator and a separate walker agreed on 74,736 proposed top-level spans across 17,152 cases. They shared assumptions and deliberately skipped some unknown values. Both external tools reproduced 17,146 controls with default filler. Neither reproduced any of the 8,311 nonzero-gap stress inputs exactly. Preserve every gap and vector tail.
- Among those classes, 82 had conflicting layout descriptors across producers despite matching ID, CRC and name. Three (`8f84dc9c`, `9bf46e16`, `ec1600f8`) allowed an incorrect walk to reach the expected endpoint. In `8f84dc9c`, the proposed 16 versus 8 byte width shifted a boolean by eight bytes before alignment made the next vector start agree.
- Quarantine `TriggerParam` (type `8a100ab1`, declared four-byte element with U64 token), the `Segment` / `via.Size` conflict and the tested `DateTime` case. Reading a wider value can consume the next field and still rebuild exactly. If a length is uncertain, stop at the last proven boundary.

## Containers, dependencies and versions

| Scope of prior evidence | What it establishes | Unresolved work |
| --- | --- | --- |
| RE7 v3 synthetic controls | A distinct control used a 32-byte header and 16-byte instance stride. An SCN.18 wrapper could round-trip a fixture that a standalone REasy build failed to rebuild | REClone returns `UnsupportedLayout`. Require independent v3 samples and separate dispatch |
| v8 synthetic nested UserData | Path edits restored in a control with a correctly initialized path hash. A zero placeholder was regenerated | Verify hash policy, boundary origin, embedded block lengths and game-specific variants |
| v16 synthetic external UserData | A row can identify an external instance. In seven public USER samples, 12 external records contributed no inline fields | Validate the row, referenced ID, path and container context before skipping bytes |
| RE3 USER.2, PFB.17 and SCN.20 controls | The tested little-endian pointers to embedded RSZ were at outer offsets `0x20`, `0x30` and `0x38` respectively | Separate each layout by measured version. Verify every offset and extent, avoid signature scanning |
| Outer and inner resources | A generated scene led to a prefab, then an external USER and a path to RTEX. The RTEX target was absent. One-sided path changes could survive a save | Preserve both occurrences and report discrepancies. Resolution priority and game acceptance are unknown |

The 44 generated USER controls used 11 class pairs at four reference-array lengths. A separate path-length sweep had 32 matching and 32 deliberately inconsistent cases. The RSZ base visited every even residue modulo 16. Retain the container base, inner base, field start and alignment origin separately. Never generalize the private sample's aligned base or empty dependency lists.

Eleven generated PFB controls exercised exact, derived, unrelated, null and repeated targets. Of 34 positions there were 18 exact, 11 derived, four null and one unrelated control by the supplied chains. Both external readers preserved indices even in the unrelated case. A separate incorrect prefab reference ordinal also survived exact reserialization. Preserve table order, source object, property ID, field ordinal, array index and destination as distinct facts. Record uncertainty about inferred property maps.

## Before implementing a decoder

Start with generated RE3 v16 data and a trace oracle specified independently of the parser. Emit a bounded record per count, gap, value, reference and unexplained tail. Include absolute and relative ranges, instance ID, type and CRC, field ordinal, source revision and evidence status. Fail closed on truncated reads, arithmetic overflow or ambiguous widths. Compare field identities and values in addition to the final cursor. Keep writing disabled until no-op, targeted edit, independent reopen, inverse edit and original-byte restoration pass separately on the supported build. See the [roadmap](../development/DEVELOPMENT_ROADMAP.md) for the next gate.
