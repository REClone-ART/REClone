# MDF2 material records

The signed header revision is independent of the suffix. [Candidate byte offsets](layout_sources.json) are research evidence. The 16-byte header precedes the material table. Existing native .10/.13 rows use 64 bytes and .21 uses 80. Texture headers use 24 bytes in .10 and 32 in .13/.21. Check descriptor ordering, values relative to each block, parameter counts and exact row endings. Require empty GPBF counts for the native RT subset.

| Suffix | Association | Layout evidence | Native API subset |
|---|---|---|---|
| 5 | RE7 demo | Association | — |
| 6 | RE7 | Selected | — |
| 10 | RE2 / DMC5 | Selected | L4 |
| 13 | RE3 / Resistance | Selected | L7 for RE3 legacy property edits |
| 16 | Ghosts 'n Goblins Resurrection | Association | — |
| 19 | RE8 / MHRise / RE:Verse variants / Arcade Stadium | Selected | — |
| 20 | RE:Verse PC | Association | — |
| 21 | RE2 RT / RE3 RT / RE7 RT | Selected | L5 |
| 23 | MHRise Sunbreak | Association | — |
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

GPBF counts and names, shader and bake order, LOD redirects, extension flags and property storage need independent bounds. Use pinned references and generated records for .49 and .50. Leave retail compatibility unverified. For .51 test standard 108-byte and Onimusha 104-byte alternatives, including flag, shader and LOD offsets. Reject ambiguous records. Conversion needs an explicit semantic mapping and a loss report. All other MDF versions remain read-only where supported.

## RE3 legacy property edits

[The native writer](../../src/render/re2_static_model.cpp) accepts only the RE3 legacy profile and physical suffix 13. The internal header revision is 1. The shared suffix does not identify a game. The [CLI](../development/CLI.md#edit-an-re3-legacy-material-parameter) requires a new output file.

| Record | Byte offsets within the record |
|---|---|
| 16-byte header | Material count at 6, options at 8 |
| 64-byte material starting at 16 + 64 × row | Name at 0, byte length of values at 12, property count at 16, texture count at 20, property directory at 32, texture directory at 40, value base at 48, master path at 56 |
| 24-byte property | Name at 0, hashes at 8 and 12, relative byte offset at 16, component count at 20, required zero field at 22 |

The target is the value base plus the relative byte offset plus four times the component index. The UTF-16LE string pool can finish two bytes past a four-byte boundary. The first value block must start on an even byte. Every subsequent block and every property must be four-byte aligned relative to that first block. The editor uses byte reads and writes and requires disjoint spans for every material. It accepts unsorted descriptors, shared name strings, adjacent values and opaque padding. The ordinary inspection path remains available for shared value spans. Names must resolve uniquely within their scope. The writer copies the input, writes through a four-byte view, reopens it and verifies the exact binary32 bits, including the sign of zero.

[REasy](../../third_party/references/asset_formats/file_handlers/mdf/mdf_file.py) at `51336e7` describes the field at 22 as a lock. [REE-Lib](../../third_party/references/serialization/REE-Lib/OtherFiles/MdfFile.cs) at `b207aeb` reads an extra value. Both references are MIT-licensed at the [pinned revisions](UPSTREAM_SOURCE_MANIFEST.md). The editor rejects a nonzero field without assigning it a meaning. Generated fixtures exercise one to four components. Private comparisons are recorded separately.
