# Street Fighter 6 master material declarations

Use [`asset mmtr`](../development/CLI.md#inspect-sf6-master-materials) to inspect a generated master, compare it directly with an MDF2.31 row or select a level through [its MMTRS family](MDF2_LAYOUT_REGISTRY.md#sf6-mmtrs-families). The reader is restricted to the explicit `sf6-reasy` profile and external revisions **221102761** and **250109895**. The revision is absent from the header. Each member has its own suffix. The family suffix cannot select one for it.

The [SF6 table](https://github.com/seifhassine/REasy/blob/51336e71740970d350af1a2827ce82d8bdfaf2da/file_handlers/sdf/profiles/re_engine_profiles.py#L414-L439) and [program reader](https://github.com/seifhassine/REasy/blob/51336e71740970d350af1a2827ce82d8bdfaf2da/file_handlers/sdf/sdf_file.py#L193-L296) establish the three-target layout. [Workbench's generated checks](https://github.com/Monkeysama/MMTR-Workbench/blob/516a7822e715bfe607ae0b663642ea105afce3fd/tests/test_sf6_dd2_support.py#L1-L46) agree on the two revisions. Its [structure reader](https://github.com/Monkeysama/MMTR-Workbench/blob/516a7822e715bfe607ae0b663642ea105afce3fd/mmtr_editor/structure.py#L1-L18) credits REasy, so this is related evidence. See [source identities and byte ranges](layout_sources.json) under `mdf2_candidates.sf6-reasy`. The [implementation](../../src/resource/sf6_mmtr.cpp) and [synthetic fixtures](../../tests/resource/sf6_mmtr.cpp) are original C++20.

## File layout

All integers are little-endian. Each nonzero pointer in these tables is an absolute unsigned 64-bit file offset. The 16-byte header contains `53 44 46 00`, a 16-bit target count of three, a 16-bit program count P per target, and the 64-bit offset S where binary payloads begin. Row (target t, program p) starts at `16 + 264 × (t × P + p)`. Compare decoded names at each ordinal across targets. Multiple offsets can carry the same spelling.

| Row offset in bytes | Field |
|---|---|
| 0 | Program name |
| 8–63 | Seven pointers to the input signature and vertex, hull, domain, geometry, pixel and compute payloads |
| 64–95 | Four pointers to input layout, rasterizer, blend and depth/stencil states |
| 96 | Compact declaration pointer |
| 104–183 | Five binding and metadata pointer pairs |
| 184–211 | Seven u32 payload sizes, excluding trailing eight-byte keys |
| 212 | u32 sum of all 30 stage counts |
| 216–245 | Six u8 counts per resource kind in the stage order above, excluding the signature |
| 246, 247 | u8 constant-buffer and sampler counts |
| 248 | Full u32 compact declaration count |
| 252, 253, 254 | u8 shader-resource, unordered-access and optional counts |
| 255 | Raw requirement flags within mask `0x9e` |
| 256, 258, 260, 262 | Three u16 thread group dimensions and a u16 topology. Compute requires three positive dimensions and zero topology. Otherwise dimensions are zero and topology is 0–41. |

The [binding reader](https://github.com/seifhassine/REasy/blob/51336e71740970d350af1a2827ce82d8bdfaf2da/file_handlers/sdf/sdf_file.py#L375-L428) pairs tables by kind and ordinal. Each 8-byte binding retains six slot bytes, a six-bit stage mask and a type byte. Every active lane contributes to its kind's stage count and to the overall total. Inactive slot bytes are preserved. Recheck counts on every row even when tables are shared.

| Kind | Pointers | Metadata stride | Type bytes in hexadecimal |
|---|---|---|---|
| Constant buffer | 104, 112 | 32 | ff |
| Sampler | 120, 128 | 16 | 00 |
| Shader resource | 136, 144 | 16 | 00 acceleration structure, 01–06 texture classes, 80 buffer |
| Unordered access | 152, 160 | 16 | 0c–10, 80 |
| Optional | 168, 176 | Unverified | Require zero count, pointers and stage counts |

The first 16 bytes of every metadata row hold a name pointer, a u32 name hash and a zero u32. The [name hash](https://github.com/seifhassine/REasy/blob/51336e71740970d350af1a2827ce82d8bdfaf2da/utils/hash_util.py#L7-L20) uses MurmurHash3 x86_32 over the exact ASCII bytes without the terminator, seed `0xffffffff`. Constant buffers add a u32 byte size, u32 variable count and variable-table pointer. A 16-byte variable contains a name pointer, hash, u16 offset **within the constant buffer** and u16 width. Both the encoded and decoded widths are visible. Only an offset of zero in a 65,536-byte buffer permits a zero width encoding for a 65,536-byte variable. The generated subset excludes empty authoring sentinels.

Metadata lies between the end of the program directory and S. The [writer](https://github.com/seifhassine/REasy/blob/51336e71740970d350af1a2827ce82d8bdfaf2da/file_handlers/sdf/canonical_writer.py#L773-L966) pools objects and strings. REClone accepts whole-object aliases with the same purpose, kind and length. It rejects partial overlap, interior string pointers, unclaimed bytes and nonzero alignment padding. Tables and state blocks use eight-byte alignment, compact words use four, and NUL-terminated strings and payloads can start on any byte. Empty tables require zero pointers. Printable names are limited to 511 bytes. Non-buffer resource names may be empty.

Input layouts contain a u32 element count, zero u32 and eight bytes per element. Rasterizer, blend and depth/stencil bodies occupy 16, 36 and 8 bytes. Each state and each nonempty binary has an additional [eight-byte cache key](https://github.com/seifhassine/REasy/blob/51336e71740970d350af1a2827ce82d8bdfaf2da/file_handlers/sdf/runtime_cache.py#L60-L110). The ASCII name hash check is independent of these opaque keys. A compact word has no key. Bit 8 must be clear, its system ID at bits 24–28 is at most 21 and its component type at bits 29–31 is at most 3. Payloads lie at or after S and may share exact extents. The reader never runs a shader.

## Comparison with a packed MDF2.31 row

1. Check the [master reference](https://github.com/seifhassine/REasy/blob/51336e71740970d350af1a2827ce82d8bdfaf2da/file_handlers/mmtr/material_family.py#L54-L66) and [material context](https://github.com/seifhassine/REasy/blob/51336e71740970d350af1a2827ce82d8bdfaf2da/file_handlers/mmtr/material_context.py#L64-L76) on the selected row. For a direct `.mmtr`, require zero LOD count, zero pointer and no redirects. A different row may reference a family. For `.mmtrs`, validate the full normalized family key and equal member and redirect counts. Compare repeated paths at each of their levels. Both paths use the full versioned key in the mounted STM catalog. An unresolved choice gives an inventory only. An explicit member must be one of the exact available keys.
2. Follow [descriptor order](https://github.com/seifhassine/REasy/blob/51336e71740970d350af1a2827ce82d8bdfaf2da/file_handlers/mdf/material_layout.py#L49-L72). A direct row starts at the declared parameter size, including any unused space, and visits every texture followed by every GPBF in file order. A family level rounds that size up to 16 first and visits only its redirected slots. Each slot takes four bytes. Add one word for any positive baked count, then round the allocation up to 16. Absolute file positions and shader binding indices do not enter this calculation.
3. Aggregate [resource declarations](https://github.com/seifhassine/REasy/blob/51336e71740970d350af1a2827ce82d8bdfaf2da/file_handlers/mmtr/mmtr_file.py#L121-L185) across programs and targets. Compare textures against texture SRVs and GPU buffers against buffer SRVs. Prefer exact names. Use ASCII case folding only when the fallback is unique on both sides. Check [texture type consistency](https://github.com/seifhassine/REasy/blob/51336e71740970d350af1a2827ce82d8bdfaf2da/file_handlers/mmtr/material_family.py#L69-L91) for **all** SRVs that share a folded MDF texture name, including levels that omit that slot. Report these types separately from the active descriptors. Contradictory types fail.
4. Compare every public [UserMaterial variable](https://github.com/seifhassine/REasy/blob/51336e71740970d350af1a2827ce82d8bdfaf2da/file_handlers/mmtr/material_context.py#L15-L55) to the MDF fields. An exact buffer spelling also requires equal parameter allocation sizes. Case variants supply fields without establishing that size check. Exclude both [reserved prefixes](https://github.com/seifhassine/REasy/blob/51336e71740970d350af1a2827ce82d8bdfaf2da/file_handlers/material_names.py#L4-L35) from comparison and leave raw declarations visible. Resolve each variable against an exact or uniquely folded MDF name. Its offset and width must agree, even if another spelling already matched. Additional fields may occupy unused bytes. Reject overlapping ranges and contradictory declarations.

For a 20-byte parameter block, one texture, one GPU buffer and a positive bake count, the [native comparison](../../src/render/mmtr_bindings.cpp) gives these byte positions.

| Selection | Texture word | GPBF word | Baked word | Allocation |
|---|---:|---:|---:|---:|
| Direct master | 20 | 24 | 28 | 32 |
| Family level selecting both slots | 32 | 36 | 40 | 48 |

The [Workbench tail calculation](https://github.com/Monkeysama/MMTR-Workbench/blob/516a7822e715bfe607ae0b663642ea105afce3fd/mmtr_editor/material_addresses.py#L14-L30) also starts its texture and GPBF words at the supplied parameter size. Its [extension checks](https://github.com/Monkeysama/MMTR-Workbench/blob/516a7822e715bfe607ae0b663642ea105afce3fd/mmtr_editor/material_extension.py#L277-L291) require unique names across both slot classes. The selected REasy convention keeps separate texture and buffer namespaces. Workbench supplies no independent check of the bake word or redirected alignment here. REClone conservatively rejects contradictory types for a folded texture name within a direct master as well as across family levels.

These checks compare names, layouts and declarations. [Indirect shader reads](https://github.com/seifhassine/REasy/blob/51336e71740970d350af1a2827ce82d8bdfaf2da/file_handlers/mmtr/material_usage.py#L191-L215) can leave a valid descriptor without a named SRV. Conversely a matching declaration cannot establish use. The reports supply no reflection, active shader selection, runtime binding, cache-key verification, editing, rendering or retail evidence. The beta suffix 220720447 and other target counts remain outside this profile.

For one selected program, [`--trace-ps`](SF6_DXIL.md) adds static evidence about indirect reads to a direct or single-level comparison. It preserves the declaration match separately, even when the same name occurs in both slot classes. The shader never runs.

## Limits and regression cases

The reader limits a document to 32 MiB, 1,024 programs per target, 4,096 variables per buffer, 256 input elements per layout, 4 MiB of expanded name bytes and 65,536 declaration, variable, input and compact records combined. Aliases count again when visited. Comparison limits are 128 MiB of distinct selected member files and 65,536 records across levels. Each level charges all MDF properties, textures and GPBF entries plus each program, resource and variable. These are local work limits.

Run `ctest --test-dir build -R 'mmtr|sf6_direct' --output-on-failure`. The [direct tests](../../tests/cli/mmtr_direct.py) distinguish the two layouts, select both revisions, exercise missing and ambiguous mounts and select a direct row between two redirected rows. The [native tests](../../tests/resource/sf6_mmtr.cpp) include truncations, single-bit changes, shared table checks, malformed key extents and encoded size boundaries. The [CLI tests](../../tests/cli/mmtr.py) exercise independent revision choice, repeated members, untouched inputs, parameter collisions and a texture conflict at a level whose only redirected slot is a buffer.
