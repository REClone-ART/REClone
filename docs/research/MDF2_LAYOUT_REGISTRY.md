# MDF2 material records

The signed header revision is independent of the suffix. [Candidate byte offsets](layout_sources.json) are research evidence. The 16-byte header precedes the material table. Native .10 and .13 rows use 64 bytes. The .19, .21 and .23 readers use 80 bytes and require both GPBF counts to be zero. Texture headers use 24 bytes in .10 and 32 in the other four layouts. Check descriptor ordering, values relative to each block, parameter counts and exact row endings.

| Suffix | Association | Layout evidence | Native API subset |
|---|---|---|---|
| 5 | RE7 demo | Association | — |
| 6 | RE7 | Selected | — |
| 10 | RE2 / DMC5 | Selected | L7 for RE2 and generated DMC5 property edits |
| 13 | RE3 / Resistance | Selected | L7 for RE3 legacy property edits |
| 16 | Ghosts 'n Goblins Resurrection | Association | — |
| 19 | RE8 / MHRise / RE:Verse variants / Arcade Stadium | Selected | L4 for RE8, generated inspection |
| 20 | RE:Verse PC | Association | — |
| 21 | RE2 RT / RE3 RT / RE7 RT | Selected | L7 for RE3 RT with empty GPBF. L4 for RE2 RT and RE7 RT, generated inspection. |
| 23 | MHRise Sunbreak | Selected | L4 for Sunbreak, generated inspection |
| 24 | Arcade 2nd Stadium | Association | — |
| 30 | Exoprimal beta | Association | — |
| 31 | SF6 / Exoprimal / Ghost Trick / RE8 Apple | Selected | — |
| 32 | RE4 | Association | — |
| 37 | Apollo Justice | Association | — |
| 40 | DD2 historical / Kunitsu-Gami / DRDR / RE4 Mac | Association | — |
| 45 | Monster Hunter Wilds | Association | — |
| 46 | O2 | Association | — |
| 49 | Monster Hunter Stories 3 | Association | — |
| 50 | Onimusha WotS | Association | — |
| 51 | RE9 / Pragmata / DD2 updated / Onimusha WotS | Selected | — |

Select the game before constructing material keys. DMC5 uses x64, TEX.11 and MMTR.1808168797. RE2 has different references despite the shared MDF2.10 layout. Bind exact, unique names in mesh order. Preserve hashes, locks, flags, raw shader values, texture references and unknowns. Keep [shading](MATERIAL_SHADING_REGISTRY.md) separate from [channels](TEXTURE_KIND_REGISTRY.md).

GPBF counts and names, shader and bake order, LOD redirects, extension flags and property storage need independent bounds. Use pinned references and generated records for .49 and .50. Leave retail compatibility unverified. For .51 test standard 108-byte and Onimusha 104-byte alternatives, including flag, shader and LOD offsets. Reject ambiguous records. Conversion needs an explicit semantic mapping and a loss report.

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

Only RE3 RT supports component edits among the five inspection profiles. Keep nonempty GPBF, new documents and edits for the other four profiles open.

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
