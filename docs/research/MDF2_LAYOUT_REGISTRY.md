# MDF2 material records

The signed header revision is independent of the suffix. The 16-byte header precedes the material table. The selected game and writer determine the [row layout](layout_sources.json), including the two different widths at .51. Only layout inspection accepts a nonempty GPBF directory. The [packed profiles](MDF2_PACKED_PROFILES.md#profile-matrix) have generated controls and a [private Resistance comparison](ORIGINAL_BINARY_VALIDATION.md#resistance-mdf213-inspection). Existing readers and editors retain their own acceptance rules.

| Suffix | Association | Layout evidence | Native API subset |
|---|---|---|---|
| 5 | RE7 demo | Association | — |
| 6 | RE7 | Selected | L4 for `re7` (generated). |
| 10 | RE2 / DMC5 | Selected | L7 for existing component edits and L6 for [new files](#mdf210-creation). [Layout inspection](#mdf210-layout-inspection) has L5 for RE2 and L4 for generated DMC5. |
| 13 | RE3 / Resistance | Selected | L7 for RE3 legacy property edits and L6 for [new files](#mdf213-creation). L5 for [RE3 legacy layouts](#re3-legacy-layout-inspection), including empty tables, and [Resistance inspection](#resistance-material-names). |
| 16 | Ghosts 'n Goblins Resurrection | Selected | L4 for `ggr` (generated). |
| 19 | RE8 / MHRise / RE:Verse variants / Arcade Stadium | Selected | L4 for RE8, generated inspection. L4 for `cas`, `mhrise-demo`, `reverse-beta` (generated). |
| 20 | RE:Verse PC | Selected | L4 for `reverse` (generated). |
| 21 | RE2 RT / RE3 RT / RE7 RT | Selected | L7 for RE3 RT with empty GPBF. L4 for RE2 RT and RE7 RT, generated inspection. |
| 23 | MHRise Sunbreak | Selected | L4 for Sunbreak, generated inspection. L4 for `mhrise-sunbreak-demo` (generated). |
| 24 | Arcade 2nd Stadium | Selected | L4 for `cas2` (generated). |
| 30 | Exoprimal beta | Selected | L4 for `exoprimal-beta` (generated). |
| 31 | SF6 / Exoprimal / Ghost Trick / RE8 Apple | Selected | L4 for both generated SF6 conventions. L4 for `exoprimal`, `ghost-trick` (generated). |
| 32 | RE4 | Selected | L4 for `re4` (generated). |
| 37 | Apollo Justice | Selected | L4 for `aj-aat` (generated). |
| 40 | DD2 historical / Kunitsu-Gami / DRDR / RE4 Mac | Selected | L4 for `dd2-ccs`, `dd2-old`, `kunitsugami`, `drdr` (generated). |
| 45 | Monster Hunter Wilds | Selected | L4 for `mhws-beta`, `mhws` (generated). |
| 46 | O2 | Selected | L4 for `o2` (generated). |
| 49 | Monster Hunter Stories 3 | Selected | L4 for `mhst3` (generated). |
| 50 | Onimusha WotS | Selected | L4 for `onimushawots-50` (generated). |
| 51 | RE9 / Pragmata / DD2 updated / Onimusha WotS | Selected | L4 for `onimushawots`, `dd2`, `pragmata-demo`, `pragmata`, `re9` (generated). |

Select the game before constructing material keys. DMC5 uses x64, TEX.11 and MMTR.1808168797. RE2 has different references despite the shared MDF2.10 layout. Bind exact, unique names in mesh order. Preserve hashes, locks, flags, raw shader values, texture references and unknowns. Keep [shading](MATERIAL_SHADING_REGISTRY.md) separate from [channels](TEXTURE_KIND_REGISTRY.md).

The [additional packed conventions](#packed-profiles-across-games) keep shader words, flags, redirects and property storage separate. A successful parse cannot distinguish games with the same layout. Conversion needs an explicit semantic mapping and a loss report.

## Packed profiles across games

The [28 named profiles](MDF2_PACKED_PROFILES.md#profile-matrix) select an explicit, read-only subset of the [REasy reader and writer](../../third_party/references/asset_formats/file_handlers/mdf/mdf_file.py#L250-L375). Each requires little-endian `MDF\0`, revision 1, 1–255 rows and zero options. The signed count and size fields must be nonnegative and fit their budgets. A 16-byte header precedes the rows. Offsets below are from each row's start. All pointers are absolute 64-bit byte offsets, including unaligned fields.

| Suffix and convention | Row bytes | Value size, property count, texture count | Shader and flags | First pointer |
|---|---:|---|---|---:|
| .6 | 72 | 20, 24, 28 | 32, 36 | 40 |
| .13 and .16 | 64 | 12, 16, 20 | 24, 28 | 32 |
| .19, .20, .23, .24, .30 | 80 | 12, 16, 20 | 32, 36 | 40 |
| .31, .32, .37, .40, .45, .46, .49, .50 | 100 | 12, 16, 20 | 36, 40–47 | 52 |
| .51 Onimusha | 104 | 12, 16, 24 | 40, 44–51 | 56 |
| .51 standard | 108 | 12, 16, 20 | 36, 40–47 and 48–55 | 60 |

Every row begins with a name pointer and a 32-bit hash at +8. RE7 keeps the next eight bytes opaque. From .19, the two GPBF counts follow the texture count and must agree. From .31 the bake word immediately precedes the shader, and the level count follows the flags. Preserve the raw bits. The [ordering conflict](#sf6-viewer-inspection) remains open outside the named conventions. Pointers appear in property, texture, GPBF (from .19), values, master path and LOD directory (from .31) order.

Select the [.51 layout](../../third_party/references/asset_formats/file_handlers/mdf/mdf_file.py#L557-L586) before reading. The native reader checks the actual row boundary and every subsequent cursor against the selected layout. It never retries with a second stride. Onimusha adds a u32 at +20 for [reserved float slots](../../third_party/references/asset_formats/file_handlers/mdf/mdf_file.py#L761-L779). Four times the count must reach the end of the last property, including gaps. Round this capacity up to 16 bytes and require it to fit the block. The extra 64-bit `flags2` field occurs only in the standard .51 row.

### Directories, strings and values

The [writer](../../third_party/references/asset_formats/file_handlers/mdf/mdf_file.py#L677-L722) emits all texture directories first, then all property directories, then GPBF. Each kind has a running byte cursor. Empty rows use that cursor before .40. From .40 the first **empty** row of each kind records the current cursor. Later empty rows reuse it even across nonempty rows. An alias never advances or resets the physical end. A first empty row can occur after populated rows. These rules also apply when there are no properties. The existing SF6 profiles retain their original property requirements.

The [descriptors](../../third_party/references/asset_formats/file_handlers/mdf/mdf_file.py#L384-L480) keep both stored hashes. RE7 textures occupy 24 bytes. Its 24-byte property record stores a 32-bit component count at +16 and a full 32-bit relative byte offset at +20. The high half of an offset such as 65,536 carries no lock information. From .13, textures occupy 32 bytes including a signed lock at +24 and a zero word at +28. Properties store the relative offset at +16, count at +20 and raw lock bits at +22. Retain the high 16 bits without assigning semantics.

In 80-byte rows accept at most [one packed GPBF pair](#gpbf-inspection) per material. The explicit .31+ profiles use alternating name and path descriptors. The [packed string, value](#packed-tables-and-values) and [redirect](#shader-lod-redirects) checks apply, including physical duplicate strings, zero-filled gaps, finite components, ordered disjoint spans, exact endpoints and file-wide budgets. The final value block ends the file in layouts without redirects. A non-SF6 profile accepts only a direct `.mmtr` master. The [native](../../tests/render/mdf_packed.cpp) and [CLI](../../tests/cli/mdf_packed.py) regressions use generated records throughout.

### Resistance material names

Only `inspect_mdf2` with the explicit `Resistance` profile and suffix 13 accepts the [observed empty name](ORIGINAL_BINARY_VALIDATION.md#resistance-mdf213-inspection). In a one-row file the nonzero u64 at row +0 must point to the first string, at file byte `80 + 32 * textures + 24 * properties`. That address holds one zero UTF-16LE code unit before the value block. The u64 at row +56 must point to the master path two bytes after the name. The raw u32 at +8 must equal `0x81f16f39`, the MurmurHash3 x86-32 result for zero bytes with seed `0xffffffff`.

The [REasy writer](../../third_party/references/asset_formats/file_handlers/mdf/mdf_file.py#L295-L327) queues the name before the master and [hashes the UTF-16LE text](../../third_party/references/asset_formats/utils/hash_util.py#L7-L20) without its terminator. The [string writer](../../third_party/references/asset_formats/utils/binary_handler.py#L163-L169) appends a terminator even for an empty string. The [pool flush](../../third_party/references/asset_formats/utils/binary_handler.py#L243-L257) keeps a physical copy per use. The [source comparison](UPSTREAM_SOURCE_MANIFEST.md#resistance-mdf213) supports the fields. The one-row restriction follows the available samples.

The [reader](../../src/render/re2_static_model.cpp) preserves the empty text and original offsets. It excludes this value from the shared label cache so an alias cannot supply an empty texture slot or property name. Named materials keep their existing raw hash behavior. Null, odd, out-of-pool and duplicate names remain invalid. Paths must be nonempty. The [native](../../tests/render/mdf_packed.cpp) and [CLI](../../tests/cli/mdf13_resistance.py) controls also cover textureless rows, truncation and the separate RE3 legacy read and edit restrictions.

## Material inspection

The [native reader](../../include/reclone/render/mdf2.hpp) and [CLI layout report](../development/CLI.md#inspect-material-layouts) require a [profile](../../include/reclone/resource/mdf2_profile.hpp) and its matching suffix. These five routes use the 80/32/24-byte records and limits below, including revision 1 and zero options. Only .21 accepts the single propertyless row. The inspection report preserves physical descriptor order, source spelling, both stored hashes and binary32 component bits. See the [generated controls](../../tests/cli/mdf_modern.py) and [original comparisons](ORIGINAL_BINARY_VALIDATION.md#file-order-material-reports).

| Profile | MDF2 | TEX | RTEX | MMTR | Exact MDF2 paths | Dictionary |
|---|---:|---:|---:|---:|---:|---|
| `re8` | 19 | 30 | 5 | 2102188797 | 6,116 | Optional |
| `re2-rt` | 21 | 34 | 5 | 2109101635 | 2,801 | Required |
| `re3-rt` | 21 | 34 | 5 | 2109101635 | 2,652 | Required |
| `re7-rt` | 21 | 35 | 5 | 220128762 | 3,768 | Required |
| `mhrise` | 23 | 28 | 5 | 220427553 | 8,780 | Optional |

Across 433,828 rows in the five [pinned dictionaries](../../resources/metadata/ekey.json), count only paths ending at the numeric suffix. The [additional Sunbreak pair](https://github.com/Ekey/REE.PAK.Tool/blob/d22c15314e84eecd31480acfe692092c48043ac0/Projects/MHR_STM_Release.list#L92118-L92119) ends in `.stm` and falls outside this scope. RE2 RT and RE3 RT share 1,015 material paths, including four also present in RE7 RT. Exact membership cannot identify the source game.

The [Noesis table](https://github.com/alphazolam/fmt_RE_MESH-Noesis-Plugin/blob/7950d27bf521f90bf250a9d43239957018d2a294/fmt_RE_MESH.py#L287-L291) gives RE7 RT MMTR.2109101635. Use [MMTR.220128762](https://github.com/kagenocookie/REE-Lib-Resources/blob/3f14ace91dff014b3767f124e5c67212e35c02e1/re7rt/file_extensions.json#L6) because both version tables and all 203 RE7 RT master paths agree on it. The Sunbreak profile excludes base Rise .19.

The [RE Mesh Editor](https://github.com/NSACloud/RE-Mesh-Editor/blob/622daa75b41ec622c3444ecb44ef31a651692687/modules/mdf/file_re_mdf.py#L324-L356) provides a separate stride check. [REasy](../../third_party/references/asset_formats/file_handlers/mdf/mdf_file.py#L48-L75) and [REE-Lib](../../third_party/references/serialization/REE-Lib/OtherFiles/MdfFile.cs#L41-L56) differ on flag boundaries. Preserve the raw bits. Shader type 19 also has different names in the [shading tables](MATERIAL_SHADING_REGISTRY.md) for RE8 and the RT profiles.

## GPBF inspection

For the five profiles above, `inspect_mdf2` and `asset materials --layout` accept zero or one **packed pair per material**. Multiple materials may each have a pair. This subset has generated evidence only. It preserves the physical records and makes no GPU binding or execution claim. All semantic readers, mesh binding, mounts and edits still require both counts to be zero in every row.

| Structure | Byte offsets and interpretation |
|---|---|
| Material | At +24 and +28, two little-endian 32-bit count words in name and data order. Accept only (0,0) or (1,1). At +56, an absolute 64-bit directory cursor, including for empty rows. |
| GPBF pair, 32 bytes | Absolute 64-bit name pointer at +0, two stored 32-bit hashes at +8 and +12, absolute 64-bit path pointer at +16 and two opaque 32-bit words at +24 and +28. |
| Strings | NUL-terminated UTF-16LE within the string pool, limited to 1–1,023 printable ASCII code units. Exact pointers may be shared. Pointers into another label or the value region are invalid. |

With `M` materials, `T` textures and `P` properties, the first cursor is `16 + 80*M + 32*T + 24*P`. Each row advances it by its pair count times 32 bytes. A zero count leaves the cursor in place. The minimum referenced string offset, including GPBF references, must equal the final cursor. The first value block bounds the string pool. The total descriptor budget of 8,192 includes the pairs.

### Evidence and conflicting interpretations

- [REE-Lib](../../third_party/references/serialization/REE-Lib/OtherFiles/MdfFile.cs#L78-L101) compares the counts as signed integers. [REasy](../../third_party/references/asset_formats/file_handlers/mdf/mdf_file.py#L644-L654) and [RE Mesh Editor](https://github.com/NSACloud/RE-Mesh-Editor/blob/622daa75b41ec622c3444ecb44ef31a651692687/modules/mdf/file_re_mdf.py#L368-L379) iterate the first count and read alternating name and path entries. The supported count check rejects negatives and mismatches before computing a span.
- The [010 template](../../third_party/references/binary_layouts/RE_Engine_MDF.bt#L255-L283) groups 16-byte entries in two loops and [checks the first row before visiting the others](../../third_party/references/binary_layouts/RE_Engine_MDF.bt#L634-L649). For two pairs, grouped and alternating order occupy the same space. Reject either ordering above one pair in a row. Check every row even when the first is empty. The [REE-Lib writer](../../third_party/references/serialization/REE-Lib/OtherFiles/MdfFile.cs#L318-L338) emits trailing words 0 and 1. Preserve their actual values without using them to infer order.
- [REasy](../../third_party/references/asset_formats/file_handlers/mdf/mdf_file.py#L697-L722) and [RE Mesh Editor](https://github.com/NSACloud/RE-Mesh-Editor/blob/622daa75b41ec622c3444ecb44ef31a651692687/modules/mdf/file_re_mdf.py#L635-L642) use packed cursors. [REE-Lib at b207aeb](../../third_party/references/serialization/REE-Lib/OtherFiles/MdfFile.cs#L556-L571) aligns to eight, equivalent at these strides. [REE-Lib at 92e62b6](https://github.com/kagenocookie/RE-Engine-Lib/blob/92e62b610efa87266f52b85fc86c55ac9cdb29aa/REE-Lib/RszFile/MdfFile.cs#L419-L439) and [MDF-Manager](https://github.com/Silvris/MDF-Manager/blob/fa24960ee32ad0c4971c5a668b9efd8354647e13/MDF-Manager/Classes/MDFFile.cs#L205-L228) align to 16. An odd property total adds eight bytes under that convention. The current reader rejects the extra gap.

The [CLI fixtures](../../tests/cli/mdf_gpbf.py) distinguish a packed cursor at 152 from a padded cursor at 160. For three materials with counts zero, one and one, they check cursors 496, 496 and 528 and a pool starting at 560. The [native controls](../../tests/render/mdf21_edit.cpp) cover every truncated prefix, label sharing, pointer bounds and refusal of nonempty writes.

## SF6 Viewer inspection

Select [`sf6-viewer`](../development/CLI.md#inspect-generated-sf6-viewer-materials) explicitly for generated Steam layouts. The [native inspector](../../include/reclone/render/mdf2.hpp) decodes material values and alternating GPBF records in this writer convention. The profile does not establish a general .31 rule, retail compatibility or GPU behavior. Ordinary material reads, mesh binding, mounts and editing remain closed.

### Why the shader is at +36

- [RE Mesh Editor](https://github.com/NSACloud/RE-Mesh-Editor/blob/622daa75b41ec622c3444ecb44ef31a651692687/modules/mdf/file_re_mdf.py#L324-L356) reads bake at +32 and shader at +36. Its [old-import correction](https://github.com/NSACloud/RE-Mesh-Editor/blob/622daa75b41ec622c3444ecb44ef31a651692687/modules/mdf/blender_re_mdf.py#L435-L447) explicitly moves the old shader into bake and the old unknown into shader. Compare the [earlier reader](https://github.com/NSACloud/RE-Mesh-Editor/blob/72cdf17ad268f92801e5d65e7cfa7d9991dcf3ff/modules/mdf/file_re_mdf.py#L292-L300) and [corrected writer](https://github.com/NSACloud/RE-Mesh-Editor/blob/c30818763237b69a5c06abbf831b1a3a2c06a6b3/modules/mdf/file_re_mdf.py#L455-L462).
- The [SF6 Viewer reader](https://github.com/maxhorng/sf6-mod-viewer/blob/6a0280d6f69c360ed0401ee225f430b2270f2fa3/src/SF6Viewer.Formats/Mdf/Mdf2File.cs#L26-L61) credits RE Mesh Editor. Its [writer](https://github.com/maxhorng/sf6-mod-viewer/blob/6a0280d6f69c360ed0401ee225f430b2270f2fa3/src/SF6Viewer.Formats/Mdf/Mdf2Writer.cs#L241-L262) explicitly zeros +32 and writes the shader at +36. It also clears +44 where the reader exposes a second flag word. Preserve both raw words. The zero at +32 alone cannot establish bake semantics.
- [REasy](../../third_party/references/asset_formats/file_handlers/mdf/mdf_file.py#L250-L284) changed the [older order](https://github.com/seifhassine/REasy/blob/746882bba003668d0882c590fbf0855134eb8e36/file_handlers/mdf/mdf_file.py#L91-L100) to [bake then shader](https://github.com/seifhassine/REasy/blob/47cc522b91d69be6af2f87d6cdc55ad0d270fec8/file_handlers/mdf/mdf_file.py#L119-L129). [MMTR Workbench](https://github.com/Monkeysama/MMTR-Workbench/blob/516a7822e715bfe607ae0b663642ea105afce3fd/mmtr_editor/mdf.py#L30-L49) credits REasy and [tests the two fields separately](https://github.com/Monkeysama/MMTR-Workbench/blob/516a7822e715bfe607ae0b663642ea105afce3fd/tests/test_mdf_editing.py#L105-L113). Count shared ancestry once.
- [REE-Lib](../../third_party/references/serialization/REE-Lib/OtherFiles/MdfFile.cs#L78-L101) and the [010 template](../../third_party/references/binary_layouts/RE_Engine_MDF.bt#L475-L511) place shader at +32 and an unknown at +36. Keep that conflict open outside this profile. Neither shader enum ranges nor plausible strings select a layout.

### Physical checks

The little-endian header requires `MDF\0`, revision 1, 1–255 rows and zero options. All pointers are absolute 64-bit byte offsets, including unaligned fields. The 16 MiB file and 8,192 combined descriptor limits apply. Each GPBF pair counts once.

| Structure | Offsets in bytes |
|---|---|
| Material, 100 bytes | Name 0, hash 8, value size 12, property and texture counts 16 and 20, equal GPBF counts 24 and 28, zero bake 32, shader bits 36, flag words 40 and 44, zero LOD count 48 |
| Material pointers | Properties 52, textures 60, GPBF 68, values 76, master 84, zero LOD redirect 92 |
| Texture, 32 bytes | Name 0, hashes 8 and 12, path 16, zero extension 24. Up to 256 per row. |
| Property, 24 bytes | Name 0, hashes 8 and 12, block-relative byte offset 16, 16-bit count 20, zero extension 22. Require 1–1,024 properties with disjoint ranges of 1–4 finite binary32 components. |
| GPBF pair, 32 bytes | Name pointer 0, two stored words 8 and 12, path pointer 16, two stored words 24 and 28. Preserve all words and source strings. |

The [writer aligns complete tables](https://github.com/maxhorng/sf6-mod-viewer/blob/6a0280d6f69c360ed0401ee225f430b2270f2fa3/src/SF6Viewer.Formats/Mdf/Mdf2Writer.cs#L147-L178) in material, texture, property and GPBF order. The [pair loop](https://github.com/maxhorng/sf6-mod-viewer/blob/6a0280d6f69c360ed0401ee225f430b2270f2fa3/src/SF6Viewer.Formats/Mdf/Mdf2Writer.cs#L287-L310) writes alternating names and paths, hashing both. The [pool and value blocks](https://github.com/maxhorng/sf6-mod-viewer/blob/6a0280d6f69c360ed0401ee225f430b2270f2fa3/src/SF6Viewer.Formats/Mdf/Mdf2Writer.cs#L180-L235) each end on a 16-byte boundary including EOF. Require exact zero padding and a contiguous pool of referenced, NUL-terminated UTF-16LE labels in the printable ASCII subset. Exact aliases are valid. Reject unequal counts even though the [reference reader](https://github.com/maxhorng/sf6-mod-viewer/blob/6a0280d6f69c360ed0401ee225f430b2270f2fa3/src/SF6Viewer.Formats/Mdf/Mdf2Writer.cs#L101-L112) takes their minimum.

The [native fixture](../../tests/render/mdf31_inspect.cpp) puts textures at 128, properties at 160, GPBF at 192 after eight pad bytes, and the pool at 256 for two pairs. The [CLI tests](../../tests/cli/mdf31_inspect.py) vary both counts across rows and distinguish a shader of five from a zero bake word. A grouped sequence of equally sized records can be structurally identical. The caller must know the convention. The [80-byte profiles](#gpbf-inspection) retain their packed one-pair limit.

## SF6 REasy inspection

Select [`sf6-reasy`](../development/CLI.md#inspect-packed-sf6-reasy-materials) explicitly for the packed [SF6 profile](https://github.com/seifhassine/REasy/blob/51336e71740970d350af1a2827ce82d8bdfaf2da/file_handlers/mmtr/profiles/re_engine_profiles.py#L311-L319). This is a generated, read-only subset of the REasy writer with its descriptor checks. Some bytes satisfy both SF6 profiles. The suffix, a successful parse and the game dictionary cannot identify the writer.

### Packed tables and values

The [header](../../third_party/references/asset_formats/file_handlers/mdf/mdf_file.py#L196-L210) preserves the loaded revision and options. Accept only little-endian `MDF\0`, revision 1, 1–255 materials and zero options. Newly created revision-zero documents remain outside this profile. The [reader and writer](../../third_party/references/asset_formats/file_handlers/mdf/mdf_file.py#L250-L375) agree on these offsets within each row.

| Bytes from row start | Stored fields |
|---|---|
| +0, +8 | Absolute name pointer and raw 32-bit hash |
| +12, +16, +20, +24, +28 | Nonnegative i32 value size, property count, texture count and two equal GPBF pair counts |
| +32, +36, +40, +44, +48 | Raw bake word, shader bits, both flag words, u32 level count N |
| +52, +60, +68, +76, +84, +92 | Absolute 64-bit offsets for properties, textures, GPBF, values, master path and LOD directory |

[Table emission](../../third_party/references/asset_formats/file_handlers/mdf/mdf_file.py#L677-L722) places the pool at `16 + 100M + 32T + 24P + 32G` for file totals of materials, textures, properties and GPBF pairs. Empty tables use the running offset. No alignment gaps intervene. An odd material count places GPBF at 4 modulo 8. Each pair alternates name and path. Keep the two name hashes and both raw path words.

[Texture and property descriptors](../../third_party/references/asset_formats/file_handlers/mdf/mdf_file.py#L384-L507) carry a signed texture lock at +24 followed by a zero word, and a u16 component count at +20 followed by a u16 lock. Preserve both locks without interpreting them. Each row has up to 256 textures and 1–1,024 properties of one to four finite binary32 components. Use ordered, disjoint ranges at relative multiples of four. Require zero-filled gaps and block tails.

The [pool writer](../../third_party/references/asset_formats/utils/binary_handler.py#L243-L257) emits one physical copy per pointer field in field order. Every duplicate points to the global first occurrence. Verify even the unused copies. Labels use 1–1,023 printable ASCII characters encoded in NUL-terminated UTF-16LE. [Consecutive value blocks](../../third_party/references/asset_formats/file_handlers/mdf/mdf_file.py#L724-L781) follow immediately. Their absolute offsets and the subsequent directory can be 2 modulo 4.

### Shader LOD redirects

After all values, the [writer](../../third_party/references/asset_formats/file_handlers/mdf/mdf_file.py#L783-L811) emits one directory per nonempty row in material order. With N zero, +92 must be zero. Otherwise it points to the next byte. Read N pairs of absolute 64-bit offsets, followed in that order by 2N lists. Every list starts with a nonnegative i32 length, even when empty, then that many i32 indices. One level with empty lists takes 24 bytes. Require exact cursors, distinct list extents and EOF after the last row.

The [descriptor validator](../../third_party/references/asset_formats/file_handlers/mdf/material_layout.py#L12-L32) and [consumer](../../third_party/references/asset_formats/file_handlers/mdf/material_layout.py#L49-L67) give these integer lists a narrower meaning. The first selects texture slots, the second GPBF slots, both in the current material. Preserve order and reject negative, repeated or out-of-range indices within a list. Slots can recur at other levels. Require unique case-sensitive names within each group. The [native checks](../../src/render/mdf2_reasy.cpp) limit each file to 16 MiB, 8,192 descriptors including levels and 65,536 indices across all lists. These are inspection budgets.

The [010 template](https://github.com/alphazolam/RE-Engine-010-Templates/blob/96b84be60ba0792b0fab470b505dbbe39143cd77/RE_Engine_MDF.bt#L666-L703) follows four pointers. [REE-Lib](https://github.com/kagenocookie/RE-Engine-Lib/blob/b207aebb3fd29b5c39096ca69ff5691bc8bdd2f9/REE-Lib/OtherFiles/MdfFile.cs#L391-L423) and [RE Mesh Editor](https://github.com/NSACloud/RE-Mesh-Editor/blob/622daa75b41ec622c3444ecb44ef31a651692687/modules/mdf/file_re_mdf.py#L237-L260) use eight. These can coincide with two or four REasy levels. The [native](../../tests/render/mdf31_reasy.cpp) and [CLI](../../tests/cli/mdf31_reasy.py) controls vary the count and check malformed tables, aliases and limits. Retain the Viewer's zero-only rule. No retail layout, runtime selection, binding or editing follows from this evidence.

## SF6 dependency evidence

The [individual](../../resources/format_profiles/sf6/file_extensions.json#L3-L6) and [global](../../resources/format_profiles/global/file_extensions.json#L11417-L11456) version tables agree on MDF2.31 and RTEX.5. The [Steam release dictionary](https://github.com/Ekey/REE.PAK.Tool/blob/d22c15314e84eecd31480acfe692092c48043ac0/Projects/SF6_STM_Release.list#L1-L7) contains both TEX and MMTR choices. Of 293,342 paths, 12,147 end in MDF2.31. Count only exact numeric endings, including streaming paths, and remove only the last numeric segment to compare stems.

| Resource | Individual suffix and count | Global suffix and count | Shared stems |
|---|---|---|---:|
| TEX | 143230113 · 14,182 | 241101895 · 75,354 | 14,164 |
| MMTR | 221102761 · 3 | 250109895 · 843 | 3 |
| MMTRS (REasy only) | 221102761 · 3 | 250109895 · 100 | 3 |
| RTEX | 5 · 151 | 5 · 151 | 151 |

The [MMTRS reader](../../third_party/references/asset_formats/file_handlers/mmtr/mmtrs_file.py#L18-L35) lists both [individual](../../resources/format_profiles/sf6/file_extensions.json#L72-L76) and [global](../../resources/format_profiles/global/file_extensions.json#L11389-L11398) suffixes. Preserve the master extension. [Family binding](../../third_party/references/asset_formats/file_handlers/mmtr/material_context.py#L64-L76) also needs the members and a matching count. A material report alone cannot verify either.

The generic version lookup continues to reject disagreement. Only the inspection exposes both candidates and checks each against the [optional pinned dictionary](../../resources/metadata/ekey.json#L289-L294). No streaming, language, beta or platform fallback is implied. See [source licenses](UPSTREAM_SOURCE_MANIFEST.md).

## SF6 MMTRS families

The [native family inspector](../../include/reclone/render/mmtrs.hpp) accepts the external suffixes 221102761 and 250109895 under `sf6-reasy`. The [pinned reader and writer](../../third_party/references/asset_formats/file_handlers/mmtr/mmtrs_file.py#L18-L69) describe one layout for both. The eight-byte header has no magic or version. Keep [closed beta .220720447](MDF2_PACKED_PROFILES.md#sf6-master-families) outside this scope.

| Absolute byte position | Serialized value |
|---|---|
| 0, 4 | Little-endian u32 member count N, zero u32 reserved word |
| 8 + 8 × level | Absolute little-endian u64 pointer to the first copy of that exact path |
| 8 + 8 × N | Start of N consecutive NUL-terminated UTF-16LE strings, one per level |

The [parser](../../src/render/mmtrs.cpp) walks physical copies in order and checks each pointer against the first occurrence of the original spelling. A repeated path still occupies bytes. Case and separator variants have separate first copies even if their normalized lookup keys agree. Missing or extra bytes, reordered pointers, interior aliases and an unmatched duplicate fail. Accept 1–8,192 members, a 16 MiB file and printable ASCII labels in UTF-16LE. Require relative, unversioned `.mmtr` paths without empty or traversal segments. The complete normalized STM key including the numeric suffix must fit 1,024 bytes.

The [family loader](../../third_party/references/asset_formats/file_handlers/mmtr/material_family.py#L69-L78) preserves level order even when members repeat. The [material context](../../third_party/references/asset_formats/file_handlers/mmtr/material_context.py#L64-L76) checks the referenced path and the number of shader redirects. The [CLI](../development/CLI.md#inspect-an-sf6-master-family) compares one packed SF6 MDF2.31 row against the full mounted family key, then reports its index lists in family order. Each member keeps both MMTR candidates independent of the family suffix. Mount presence, dictionary membership and payload validity are separate. See the [native](../../tests/render/mmtrs.cpp) and [CLI](../../tests/cli/mmtrs.py) tests.

Opt in to [member inspection](MMTR_MEMBER_INSPECTION.md) to compare physical MMTR declarations with each level's selected slots. A [direct master](MMTR_MEMBER_INSPECTION.md#comparison-with-a-packed-mdf231-row) has no redirects and uses the complete texture and GPBF tables from the selected row. Shader binding and runtime selection remain open.

## RT property edits

The [RE3 RT editor](../../include/reclone/render/re2_static_model.hpp) requires suffix 21 and the same finite, fixed-size component operation as the legacy writer. The 16-byte header has internal revision 1 and zero options. All pointers below are absolute little-endian 64-bit byte offsets except the property value offset.

| Structure | Offsets in bytes |
|---|---|
| Material, 80 bytes | Name 0, hash 8, block size 12, property and texture counts 16 and 20, zero GPBF counts 24 and 28, shader type 32, flags 36 |
| Material pointers | Properties 40, textures 48, empty GPBF 56, value base 64, master 72 |
| Texture, 32 bytes | Name 0, stored hashes 8 and 12, path 16, zero extension 24 |
| Property, 24 bytes | Name 0, stored hashes 8 and 12, relative byte offset 16, count 20, zero extension 22 |

The texture and property directories must be consecutive. All GPBF cursors must equal the end of the properties and the first referenced string. Blocks start at even addresses and run consecutively to EOF. Each property covers one to four finite binary32 components at an offset divisible by four relative to its block. Distinct properties in a row cannot overlap in this subset. String pointers can be shared. The editor preserves the rest of the file, including padding.

A single propertyless row can be inspected when texture and value sizes are zero, all directory cursors and the name are at byte 96, and the adjacent name and master strings end exactly at EOF. No component is editable.

The [REasy reader](../../third_party/references/asset_formats/file_handlers/mdf/mdf_file.py#L383-L447) and [REE-Lib reader](../../third_party/references/serialization/REE-Lib/OtherFiles/MdfFile.cs#L207-L267) separate the 16-bit count and extra field. The [010 template](../../third_party/references/binary_layouts/RE_Engine_MDF.bt#L365-L385) treats both together. The supported intersection requires the upper half to be zero. See the [original comparisons](ORIGINAL_BINARY_VALIDATION.md#re3-rt-material-property-edits) and [generated controls](../../tests/cli/mdf21_edit.py).

Only RE3 RT supports component edits among the five 80-byte inspection profiles. Keep nonempty GPBF edits, new documents and edits for the other four profiles open.

## MDF2.10 creation

[`create_mdf10`](../../include/reclone/render/mdf10_create.hpp) accepts ordered fields for RE2 legacy or DMC5. The [writer](../../src/render/legacy_mdf2_create.cpp) emits a new revision-1 file with zero options. It follows the [layout reader](#mdf210-layout-inspection) and rejects duplicate material names, duplicate texture slots or duplicate property names within a material. Limits are 1–255 materials, 0–256 textures and 1–1,024 properties per material, 8,192 descriptors overall and 16 MiB of output. Labels contain 1–1,023 printable ASCII characters.

1. Emit 64-byte material rows, then all 24-byte texture descriptors and all 24-byte property descriptors. An empty texture table points at the current cursor.
2. Compute case-sensitive MurmurHash3 x86_32 with seed `0xffffffff` and no terminator. Material names use UTF-16LE. Texture slot and property names use UTF-16LE then ASCII. See [REasy hash inputs](../../third_party/references/asset_formats/utils/hash_util.py#L7-L20), [its descriptor writer](../../third_party/references/asset_formats/file_handlers/mdf/mdf_file.py#L396-L480) and [REE-Lib](../../third_party/references/serialization/REE-Lib/Common/MurMur3HashUtils.cs#L63-L86).
3. Store UTF-16LE strings with a zero terminator in three passes. Write every material name and master path, every slot and texture path, then every property name. Preserve each physical copy but resolve each pointer to the first identical string across all passes. Keep original case and path spelling.
4. Begin values immediately after the final terminator, even at 2 mod 4. Pack one to four finite binary32 components per property in descriptor order. Write a 32-bit count at +16 and a 32-bit offset relative to the row's block at +20. Pad **each block length** to a multiple of 16 with zeros. The [REE-Lib writer](../../third_party/references/serialization/REE-Lib/OtherFiles/MdfFile.cs#L533-L595) also rounds the block size. Its scalar and four-component cases alone do not establish two- or three-component packing.
5. Inspect the result with the selected profile before returning it. The [CLI](../development/CLI.md#create-an-mdf210-material-file) additionally compares the staged bytes and reopens them with the semantic reader before publication.

[Native tests](../../tests/render/mdf10_create.cpp) cover limits and edit restoration. [CLI tests](../../tests/cli/mdf10_create.py) compare independent bytes under both profiles. [Original validation](ORIGINAL_BINARY_VALIDATION.md#re2-legacy-mdf210-creation) covers RE2 only. The creator does not accept existing offsets, hashes, aliases, arbitrary gaps or padding as input. Use the existing editor to preserve those fields.

## MDF2.10 layout inspection

Pass suffix 10 and either `Mdf2Profile::Re2Legacy` or `Mdf2Profile::Dmc5Legacy` to [`inspect_mdf2`](../../include/reclone/render/mdf2.hpp). The [CLI](../development/CLI.md#inspect-an-mdf210-layout) requires the same explicit choice. The header alone identifies both games. Their x64 dependency versions differ as shown in the [legacy tables](#legacy-property-edits). Both use RTEX.4.

The supported little-endian subset has a 16-byte header with revision 1, 1–255 materials and zero options. Each 64-byte row retains the unsigned name hash at +8, shader type at +24 and flags at +28. Texture descriptors occupy 24 bytes each. The 24-byte property record stores the component count at +16 and a full 32-bit byte offset at +20 relative to that material's value block. Neither descriptor carries a lock field.

The [010 template](../../third_party/references/binary_layouts/RE_Engine_MDF.bt#L365-L385) and [REasy](../../third_party/references/asset_formats/file_handlers/mdf/mdf_file.py#L435-L480) read a four-byte count. [REE-Lib](../../third_party/references/serialization/REE-Lib/OtherFiles/MdfFile.cs#L232-L295) reads two bytes at +16, skips two and writes zeros in the gap. REClone accepts a full count word of 1–4. The [texture reader](../../third_party/references/asset_formats/file_handlers/mdf/mdf_file.py#L384-L415) adds eight bytes only from .13.

Layout inspection requires consecutive material, texture and property directories. A row with no textures points at the current texture cursor. Each row needs at least one property. The gap before the first referenced string must be shorter than a property descriptor. UTF-16LE labels must start at the pool boundary or after a zero code unit and terminate before the first value block. Shared pointers and unreferenced string copies may coexist.

The first value block starts on an even byte. Blocks follow consecutively to EOF. Each property starts at a multiple of four relative to its block and contains finite binary32 components. Unused value bytes remain opaque. Aliases are readable, including partial overlaps. The existing editor requires disjoint spans throughout the document.

The [native tests](../../tests/render/mdf10_layout.cpp) and [CLI controls](../../tests/cli/mdf10_layout.py) exercise offsets above 65,535, both even alignments, shared values, malformed records and game-specific keys. The [original comparison](ORIGINAL_BINARY_VALIDATION.md#re2-legacy-mdf210-layout-reports) covers RE2 legacy only. DMC5 uses pinned references and generated controls.

## MDF2.13 creation

[`create_mdf13`](../../include/reclone/render/legacy_mdf2_create.hpp) requires `Mdf2Profile::Re3Legacy`. The [shared writer](../../src/render/legacy_mdf2_create.cpp) uses the [MDF2.10 limits](#mdf210-creation), revision 1 header, 64-byte rows and case-sensitive hash inputs. It preserves the supplied order and spelling. This is a new document with no nonzero lock fields. Resistance remains a separate inspection profile.

| Record | Byte offsets within the record | Output |
|---|---|---|
| Texture, 32 bytes | +0, +8, +12, +16, +24 | Slot pointer, UTF-16LE and ASCII hashes, path pointer, eight zero bytes |
| Property, 24 bytes | +0, +8, +12, +16, +20, +22 | Name pointer, both hashes, 32-bit byte offset relative to the row's value block, 16-bit count, zero 16-bit extension |

The [REasy writer](../../third_party/references/asset_formats/file_handlers/mdf/mdf_file.py#L398-L476) and [REE-Lib writer](../../third_party/references/serialization/REE-Lib/OtherFiles/MdfFile.cs#L220-L295) put the offset before the count at .13. REasy exposes a texture lock where REE-Lib skips eight bytes. The [NSACloud implementation](https://github.com/NSACloud/RE-Mesh-Editor/blob/622daa75b41ec622c3444ecb44ef31a651692687/modules/mdf/file_re_mdf.py#L171-L234) uses unsigned halves for the count and adjacent word. The accepted counts 1 to 4 and zero extension agree across these interpretations.

For ordinary rows, emit all texture records and then all property records. Empty texture tables point at the current cursor. Write every terminated UTF-16LE string in the three passes used for .10, resolving pointers to the first identical text. Start values at the end of the pool, including at 2 mod 4. Pack each row's components in order and zero-pad its length to a multiple of 16.

The only exception to the one-property minimum is [one named row with both tables empty](#propertyless-re3-legacy-materials). Address the name and master separately even if their text is identical. End at the master terminator without padding. The zero-length block points to EOF.

The writer inspects every result. The [CLI](../development/CLI.md#create-an-re3-legacy-mdf213-material-file) compares the staged bytes and reopens them before publication. [Native](../../tests/render/mdf13_create.cpp) and [CLI](../../tests/cli/mdf13_create.py) controls check independent byte layouts, rejections and subsequent edits. See [original comparisons](ORIGINAL_BINARY_VALIDATION.md#re3-legacy-mdf213-creation) for the observed packing.

## RE3 legacy layout inspection

Pass suffix 13 and `Mdf2Profile::Re3Legacy` to [`inspect_mdf2`](../../include/reclone/render/mdf2.hpp). The [CLI](../development/CLI.md#inspect-an-re3-legacy-material-layout) selects this route with `--profile re3-legacy --layout`. The [legacy records](#legacy-property-edits) use a 16-byte revision 1 header with zero options and 1–255 rows of 64 bytes. The material name hash at +8, shader type at +24 and flags at +28 are unsigned raw words. Match each row to its material by index. The vectors preserve file order, including both descriptor hashes. Look up a property's binary32 values by its exact name within the same material.

The layout reader checks consecutive texture and property directories. A textureless row points to the current texture cursor. The gap before the first referenced string must be shorter than one 24-byte property record. A referenced label starts at the end of the property directory or just after a zero UTF-16LE code unit. Shared pointers and unreferenced string copies may coexist. Referenced strings must terminate before the first value block. The [propertyless case](#propertyless-re3-legacy-materials) has stricter boundaries.

The first value block starts at an even byte. Blocks follow consecutively to EOF. A property's offset is a multiple of four relative to its block. One to four finite components must fit. Property spans may be shared or overlap on this read path. Edits still require disjoint spans. The reader leaves unused value bytes opaque. The [original comparison](ORIGINAL_BINARY_VALIDATION.md#re3-legacy-mdf213-layout-reports) and [generated controls](../../tests/cli/mdf13_layout.py) exercise different packing patterns.

The [REasy row](../../third_party/references/asset_formats/file_handlers/mdf/mdf_file.py#L250-L293) and [REE-Lib row](../../third_party/references/serialization/REE-Lib/OtherFiles/MdfFile.cs#L59-L102) agree on the material fields. The [010 template](../../third_party/references/binary_layouts/RE_Engine_MDF.bt#L365-L385) reads a full count word. The [REasy descriptors](../../third_party/references/asset_formats/file_handlers/mdf/mdf_file.py#L384-L472) and [REE-Lib descriptors](../../third_party/references/serialization/REE-Lib/OtherFiles/MdfFile.cs#L207-L269) split it at +22. This profile requires the upper half to be zero and the eight texture bytes at +24 to be zero. Keep the separate [Resistance](#resistance-material-names) lock fields, empty-name rule and dependency candidates out of the RE3 report.

## Propertyless RE3 legacy materials

The [standalone reader](../../include/reclone/render/re2_static_model.hpp) accepts one named material with zero properties only for this observed legacy shape. Use `StaticProfile::Re3Legacy` and MDF2.13. The [legacy row](#legacy-property-edits) follows a revision 1 header with zero options.

| Absolute byte offset | Required value |
|---|---|
| 16, 48, 56 | The name and both empty directory pointers equal 80, immediately after the 64-byte row. |
| 28, 32, 36 | Value byte length, property count and texture count are all zero. |
| 72 | The master path begins immediately after the name terminator. |
| 64 | The zero-length value block begins immediately after the master terminator, exactly at EOF. |

Both strings use the existing printable ASCII subset of UTF-16LE and must be nonempty. The master must normalize to a valid `.mmtr` reference. The file may end at either even alignment modulo four. No descriptor, gap, alias or trailing padding is allowed. The name hash, shader type and flags remain raw values.

The [REasy reader](../../third_party/references/asset_formats/file_handlers/mdf/mdf_file.py#L588-L621) and [REE-Lib reader](../../third_party/references/serialization/REE-Lib/OtherFiles/MdfFile.cs#L446-L483) traverse descriptor counts independently. Their [REasy](../../third_party/references/asset_formats/file_handlers/mdf/mdf_file.py#L685-L725) and [REE-Lib](../../third_party/references/serialization/REE-Lib/OtherFiles/MdfFile.cs#L543-L576) writers record both table positions before the strings, then the value position. The [three original files](ORIGINAL_BINARY_VALIDATION.md#propertyless-re3-legacy-materials) establish the exact boundaries used here. The [native](../../tests/render/mdf13_edit.cpp) and [CLI](../../tests/cli/mdf13_propertyless.py) tests keep this exception out of edits and mesh binding. The [empty name in Resistance](#resistance-material-names) is a separate case.

## Legacy property edits

[The native writer](../../src/render/re2_static_model.cpp) requires the physical suffix and an explicit game profile. All three profiles expect internal header revision 1. The caller must know where the file came from. A shared suffix cannot establish this. The [CLI](../development/CLI.md#edit-a-legacy-material-parameter) requires a new output file with the same suffix.

| Profile | Suffix | Texture stride | Texture and master references |
|---|---|---|---|
| `re2-legacy` | .10 | 24 | x64, TEX.10, MMTR.1808160001 |
| `dmc5` | .10 | 24 | x64, TEX.11, MMTR.1808168797 |
| `re3-legacy` | .13 | 32 | stm, TEX.190820018, MMTR.1905100741 |

| Record | Byte offsets within the record |
|---|---|
| 16-byte header | Material count at 6, options at 8 |
| 64-byte material starting at 16 + 64 × row | Name at 0, byte length of values at 12, property count at 16, texture count at 20, property directory at 32, texture directory at 40, value base at 48, master path at 56 |
| Texture descriptor | Name at 0, hashes at 8 and 12, path at 16. The .13 extension at 24 must be zero. |
| 24-byte property, .10 | Name at 0, hashes at 8 and 12, component count at 16, relative byte offset at 20 |
| 24-byte property, .13 | Name at 0, hashes at 8 and 12, relative byte offset at 16, component count at 20, required zero field at 22 |

The editor requires contiguous material, texture and property tables in that order. A gap before the first referenced string must be shorter than a 24-byte property. This catches reduced counts that could hide an overlapping descriptor. The texture stride also distinguishes some mislabelled files where the count and offset happen to be equal. Identical layouts still require external identification.

The target is the value base plus the relative byte offset plus four times the component index. The UTF-16LE string pool can finish two bytes past a four-byte boundary. The first value block must start on an even byte. Every subsequent block and every property must be four-byte aligned relative to that first block. The editor uses byte reads and writes and requires disjoint spans for every material. It accepts unsorted value offsets, shared strings, adjacent values and opaque value padding. Ordinary inspection remains available for shared value spans. Names must resolve uniquely within their scope. The writer copies the input, writes through a four-byte view, reopens it and verifies the exact binary32 bits, including the sign of zero.

[REasy](../../third_party/references/asset_formats/file_handlers/mdf/mdf_file.py) at `51336e7` uses a four-byte count for .10. [REE-Lib](../../third_party/references/serialization/REE-Lib/OtherFiles/MdfFile.cs) at `b207aeb` reads two bytes and skips two. For .13 REasy describes the field at 22 as a lock, while REE-Lib reads an extra value. Both references are MIT-licensed at the [pinned revisions](UPSTREAM_SOURCE_MANIFEST.md). The editor requires the high two bytes of each count word to be zero. Generated fixtures exercise one to four components. [Original comparisons](ORIGINAL_BINARY_VALIDATION.md#legacy-material-property-edits) are recorded separately.
