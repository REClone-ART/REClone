# TEX documents

The [native profile table](../../include/reclone/resource/tex_profile.hpp) selects 19 suffixes from the [pinned sources](layout_sources.json). The association column includes research leads. Only serializer candidates appear in header output. A filename alone cannot identify a title, platform or build. L7 records a byte-identical no-op for the [specified subset](NATIVE_IMPLEMENTATION_COVERAGE.md).

| Suffix | Association | Storage | Native API subset | New row alignment in bytes |
|---|---|---|---|---|
| 6 | RE7 demo | Open | — | — |
| 8 | RE7 | legacy | L7 | 1 |
| 10 | RE2 | legacy | L7 | 1 |
| 11 | DMC5 | legacy | L7 | 1 |
| 25 | Ghosts 'n Goblins Resurrection | Open | — | — |
| 28 | MHRise | inline | L7 | 1 |
| 30 | RE8 / RE:Verse beta / Arcade Stadium | inline | L7 | 1 |
| 31 | RE:Verse retail | Open | — | — |
| 34 | RE2 RT / RE3 RT / Sunbreak demo / Arcade 2nd Stadium | inline | L7 | 1 |
| 35 | RE7 RT / Exoprimal beta / Ghost Trick | inline | L7 | 1 |
| 36 | SF6 beta | Open | — | — |
| 40 | Exoprimal retail | Open | — | — |
| 143221013 | RE4 | inline | L7 | 256 |
| 143221104 | RE8 Apple | Open | — | — |
| 143230113 | SF6 | inline | L7 | 256 |
| 190820018 | RE3 / Resistance | legacy | L7 | 1 |
| 231106777 | Kunitsu-Gami | inline | L7 | 256 |
| 240606151 | Dead Rising Deluxe Remaster | inline | L7 | 1 |
| 240701001 | O2 / MHWilds beta | inline | L7 | 256 |
| 241101895 | SF6 update | inline | L7 | 256 |
| 241106027 | Monster Hunter Wilds | stored | L7 | 256 |
| 250813143 | RE9 / Pragmata demo | stored | L7 | 256 |
| 251111100 | MHST3 / Pragmata / Onimusha WotS | inline or stored | L7 | 256 |
| 251211553 | DD2 updated | inline | L7 | 256 |
| 691230823 | RE4 Mac / Ghost Trick Android | Open | — | — |
| 719230324 | Apollo Justice | Open | — | — |
| 760230703 | DD2 original / RE:Verse (conflicting profile labels) | inline | L7 | 1 |

## Read, edit and create

The [document API](../../include/reclone/render/tex_document.hpp) and [CLI](../development/CLI.md#texture-documents) operate on complete encoded levels. A replacement has the original tight size. Creation builds one image with a single mip and zero flags from a tight DXGI payload. BC inputs must already be encoded. New and replaced RGBA16F levels require finite channels. Unchanged bytes can still be preserved in copies.

- All profiles support the tight 2D BC1, BC4 and BC7 subset with DXGI 71, 72, 80, 98 and 99. The 15 added versions require a single image, depth 1 and zero flags. TEX.10 and .11 retain flags 0 or 1.
- Modern profiles also support RGBA8, RGBA8 sRGB, RG8, R8 and BC5 with DXGI 28, 29, 49, 61 and 83. TEX.190820018 additionally supports 28 and 29 over the legacy BC set. TEX.34 and .190820018 retain [their existing HDR, array, cube and volume restrictions](../development/RE2_TEXTURES.md#editable-legacy-texture-documents).
- For 256-byte profiles, each row pitch must be tight or rounded up to the next multiple of 256. Existing per-row padding survives edits, including nonzero bytes. Newly created padding is zero. Only logical bytes reach the block and pixel decoders.
- Limits are 4096 per 2D axis, 13 mips within the dimension chain, and 128 MiB total encoded bytes including both directories. Validate all extents and pitches before copying any mip.

## Layout evidence

The [REasy profiles](../../third_party/references/asset_formats/file_handlers/tex/profiles.py) define the 19 versions and nine pitch-aligned profiles. [REasy authoring](../../third_party/references/asset_formats/file_handlers/tex/authoring.py) and [the reader](../../third_party/references/asset_formats/file_handlers/tex/tex_file.py) describe pitches, reserved fields and raw stored records. [REE-Lib](../../third_party/references/serialization/REE-Lib/OtherFiles/TexFile.cs) distinguishes both storage forms for .251111100. That version requires an explicit layout. The DD2 and RE:Verse labels for .760230703 disagree. Use the inline layout without claiming either game. Of these two sources, only REasy lists .143230113, .231106777 and .241101895.

Legacy headers are 32 bytes with mip count then image count. Modern headers are 40 bytes with image count followed by 16 times the mip count. The low nibble of the second byte must be zero to satisfy both count encodings. Each descriptor holds a 64-bit virtual offset, 32-bit pitch and 32-bit slice size. Inline bytes start immediately after these descriptors.

For stored profiles the first virtual offset still equals 40 + 16 times the record count. An additional directory of 8 bytes per record holds the raw stored size and offset relative to the physical payload. Require exact raw lengths and contiguous offsets starting at zero. Reject a physical chunk beginning with the GDeflate marker `04 FB`, even at equal size. This conservative rule may exclude a raw chunk that happens to begin with the marker.

## Legacy array pairs

The [read-only API](../../include/reclone/render/tex_document.hpp) and [pair command](../development/CLI.md#inspect-legacy-texture-array-pairs) inspect TEX.10 and TEX.190820018 with 32 or 64 2D images, DXGI 98 and exactly two additional leading mips per image. The low file sets flag bit 0 and the high file clears it. TEX.190820018 also permits matching type bits 7–11. Both inputs require depth 1, no cube marker, swizzle `0xffffffff`, tight BC7 rows, valid block modes and a contiguous directory and payload through EOF.

The [reference reader](https://github.com/NSACloud/RE-Mesh-Editor/blob/622daa75b41ec622c3444ecb44ef31a651692687/modules/tex/file_re_tex.py#L319-L334) walks images before mip levels. For image `i` and resident mip `m`, compare records `i * low_mips + m` and `i * high_mips + 2 + m`. Dimensions and all encoded bytes must agree. The two leading levels of each image are also validated. See the [original comparisons](ORIGINAL_BINARY_VALIDATION.md#legacy-texture-array-pairs).

Inspection returns offsets and sizes without joining payloads. TEX.10 array editing and material rendering remain unsupported. Existing TEX.190820018 document operations are unchanged.

## Nine-image BC4 pairs

`inspect_tex_array_pair` accepts nine non-cube 2D images in BC4 UNORM (DXGI 80) with exactly three additional leading mips per image. TEX.10 and TEX.190820018 use the 32-byte legacy header. TEX.34 uses the 40-byte inline header with the image count first, 16 times the mip count second and eight zero extension bytes. The [legacy entry point](../../include/reclone/render/tex_document.hpp) continues to reject modern headers.

The [REasy directory reader](../../third_party/references/asset_formats/file_handlers/tex/tex_file.py#L281-L299) and [REE-Lib header](../../third_party/references/serialization/REE-Lib/OtherFiles/TexFile.cs#L57-L86) support the descriptor and count encodings. Each [BC4](../../third_party/references/asset_formats/file_handlers/tex/dxgi.py#L43-L56) block occupies eight bytes. The pitch is `8 * ceil(width / 4)` and the slice holds `ceil(height / 4)` rows. All levels, including the three companion-only levels of every image, require exact offsets, pitches, extents and EOF. There is no BC7 mode test for BC4.

The [original pairs](ORIGINAL_BINARY_VALIDATION.md#nine-image-bc4-array-pairs) establish the three-level difference for this subset. Compute it from the two mip counts. Require bit 0 only on the resident file and all other allowed flag bits to agree. TEX.10 permits only bit 0. TEX.190820018 and TEX.34 also allow matching bits 7–11. For image `i` and mip `m`, compare `i * low_mips + m` with `i * high_mips + 3 + m` using exact dimensions and complete encoded bytes. This check grants no new editing, rendering or single-image support. The separate `verify_tex34_pair` API retains its one- or two-level limit.

## Single-image RE3 pairs

[`inspect_tex_pair_layout`](../../include/reclone/render/tex_document.hpp) also handles one non-cube image at depth 1 in TEX.190820018 and inline TEX.34. The two files must use the same version and DXGI format. Supported formats are BC1 UNORM (71, eight bytes per block), BC7 UNORM (98) and BC7 sRGB (99, both BC7 formats use 16 bytes per block). The older array APIs continue to reject single images.

The [legacy header](../../third_party/references/serialization/REE-Lib/OtherFiles/TexFile.cs#L57-L86) gives the mip count at byte 14 and image count at 15. The RT header gives the image count at byte 14 and the per-image directory size at 15. Require an integral number of [16-byte records](../../third_party/references/asset_formats/file_handlers/tex/tex_file.py#L281-L299) and exactly three more companion levels. In all ten [original pairs](ORIGINAL_BINARY_VALIDATION.md#single-image-re3-texture-pairs), bits 13–15 were zero despite that difference. Derive the gap from the two counts. Require bit 0 only on the resident and matching type bits 7–11. Other flag bits are unsupported.

Validate both complete tight directories through EOF. Check every BC7 block for a nonzero mode prefix, including all three companion-only levels. For each resident mip `m`, compare dimensions and every encoded byte with companion mip `m + 3`. Preserve the two absolute offsets in the report. An exact match does not require any pixel conversion. A mismatch fails inspection even if both files decode independently. This operation neither merges mips nor selects a preview. The legacy loader and `verify_tex34_pair` keep their one- or two-level limit.

## RE3 chain comparison

[`compare_re3_tex_pair`](../../include/reclone/render/tex_document.hpp) and [`tex compare`](../development/CLI.md#compare-re3-texture-chains) reuse the single-image 2D layout checks above. The caller selects RE3 legacy or RT. Both files must have the corresponding version, matching DXGI 71, 98 or 99 and identical type bits. Bit 0 must be set only on the resident file. Other flag bits remain unsupported. Accept a directory count difference of one, two or three. Require the dimensions, pitch and size of every corresponding mip to match. Reject bad offsets, truncated data, trailing bytes and invalid BC7 modes in either complete input before producing a report.

The [flag reader](../../third_party/references/asset_formats/file_handlers/tex/flags.py#L68-L87) extracts bits 7–11 of the little-endian word at byte 28. REasy's [profiles](../../third_party/references/asset_formats/file_handlers/tex/profiles.py#L32-L59) and [conversion](../../third_party/references/asset_formats/file_handlers/tex/profiles.py#L151-L166) explain why the same enum can have different stored indices.

| Selected profile | Stored index to enum | Normal | NormalRoughness | First excluded enum |
|---|---|---:|---:|---:|
| [RE3 legacy](https://github.com/seifhassine/REasy/blob/51336e71740970d350af1a2827ce82d8bdfaf2da/resources/data/enums/re3_enums.json#L80259-L80340) | Add 1 | 2 → 3 | 11 → 12 | 19 |
| [RE3 RT](https://github.com/seifhassine/REasy/blob/51336e71740970d350af1a2827ce82d8bdfaf2da/resources/data/enums/re3rt_enums.json#L96685-L96770) | Unchanged | 3 → 3 | 12 → 12 | 20 |

Preserve unmapped indices without assigning a name. The [legacy catalog](https://github.com/seifhassine/REasy/blob/51336e71740970d350af1a2827ce82d8bdfaf2da/resources/data/texture_kinds/re3.1905100741.json#L700-L701) and [RT catalog](https://github.com/seifhassine/REasy/blob/51336e71740970d350af1a2827ce82d8bdfaf2da/resources/data/texture_kinds/re3rt.2109101635.json#L690-L691) associate RGB with a normal in both cases. Alpha is a mask for `Normal` and roughness for `NormalRoughness`. These are profile hints. The diagnostic reports raw channels without inferring material bindings from filenames.

The [Rust reference](https://github.com/eigeen/re-tex/blob/3c5e694b51493ead39176600e130f20ad5715eb3/src/tex.rs#L45-L47) describes a wider type and a count in bits 13–15. The [original RE3 pairs](ORIGINAL_BINARY_VALIDATION.md#re3-chain-comparison) have clear count bits despite differing directory lengths. REClone derives the gap from the two validated directories. [REasy's high-quality lookup](https://github.com/seifhassine/REasy/blob/51336e71740970d350af1a2827ce82d8bdfaf2da/file_handlers/mesh/material_resolver.py#L619-L647) and [RE2UE's preview selection](https://github.com/AtomAntzzz/RE2UE/blob/ab3d5c3d4dc9c896113f1ed3198e19bbec0a0be3/Source/RE2UEEditor/Private/Operations/REValidation.cpp#L779-L801) illustrate tool behavior. In-game precedence is unknown.

Compare every shared encoded block. Equal byte sequences imply equal decoded pixels for the same format and dimensions. For a differing level, decode both sides with the existing decoder and compare only logical pixels, excluding texels outside partial [edge blocks](https://learn.microsoft.com/en-us/windows/win32/direct3d10/d3d10-graphics-programming-guide-resources-block-compression). Count each changed pixel once and each changed component independently. Distinct blocks can decode identically. No comparison selects a chain or changes the existing equality requirements.

## RE3 RT BC7 array comparison

[`compare_re3_rt_tex_array_pair`](../../include/reclone/render/tex_document.hpp) and [`tex compare-array`](../development/CLI.md#compare-re3-rt-bc7-arrays) are read-only. The caller identifies RE3 RT. Both inputs must be inline TEX.34, DXGI 98, non-cube, depth 1, with the same 32 or 64 images. Require the 40-byte header, swizzle `0xffffffff`, eight zero extension bytes and contiguous, tight data through EOF. Bit 0 at offset 28 is set only on the resident side. Bits 7 through 11 must match. See the [RT type mapping](#re3-chain-comparison).

The [REasy directory reader](../../third_party/references/asset_formats/file_handlers/tex/tex_file.py#L252-L310) and [REE-Lib header](../../third_party/references/serialization/REE-Lib/OtherFiles/TexFile.cs#L57-L96) agree for these counts. Byte 14 holds the image count. Byte 15 holds 16 times the mip count, with the low nibble clear. Each 16-byte row gives the absolute offset, row pitch and slice size. The [REE-Lib indexing](../../third_party/references/serialization/REE-Lib/OtherFiles/TexFile.cs#L300-L313) and [image-major reference loop](https://github.com/NSACloud/RE-Mesh-Editor/blob/622daa75b41ec622c3444ecb44ef31a651692687/modules/tex/file_re_tex.py#L319-L334) use the mip count of the corresponding file.

For resident count `L` and companion count `H`, require `H = L + 2` for this subset. This gap comes from the [two observed array pairs](ORIGINAL_BINARY_VALIDATION.md#re3-rt-bc7-array-comparison). At image `i`, compare `i * L + m` with `i * H + 2 + m`. Require matching logical dimensions, pitch and size even when multiple dimensions would occupy the same number of blocks. Validate all block prefixes, including both leading levels per image, before decoding any differences.

Each [BC7 block](https://learn.microsoft.com/en-us/windows/win32/direct3d11/bc7-format) uses 16 bytes for at most 16 logical pixels. The 128 MiB resident limit therefore bounds every 32-bit block, pixel and individual channel count. Decode only differing shared levels and exclude pixels outside the logical bounds of edge blocks. Totals exclude leading levels. Exact equality remains mandatory for strict pairing.

## RE3 RT mip overlap

The [four original pairs](ORIGINAL_BINARY_VALIDATION.md#re3-rt-mip-overlap) have the same number of mips in both files. Matching row numbers would compare different resolutions. [`compare_re3_rt_tex_overlap`](../../include/reclone/render/tex_document.hpp) and [`tex compare-overlap`](../development/CLI.md#compare-re3-rt-mip-overlap) require an explicitly selected RE3 RT pair of single-image, depth-one, non-cube TEX.34 BC7 UNORM files. Both use the [inline directory and role bits](#re3-rt-bc7-array-comparison). Neither the version suffix nor equal counts alone identify this relationship.

1. Require the same mip count `N >= 2` and exactly doubled width and height in the companion. Reject an odd dimension that would only match after rounding down.
2. Walk both complete directories to EOF. Require tight pitches, exact offsets and extents, and valid BC7 mode prefixes even in the first companion and last resident levels.
3. Check logical width, height, pitch and size at resident index `i` and companion index `i + 1` for `0 <= i < N - 1`. Retain both unmatched rows in the directories. Only the shared range contributes to [block and pixel comparisons](#re3-chain-comparison).

The [REasy replacement writer](https://github.com/seifhassine/REasy/blob/51336e71740970d350af1a2827ce82d8bdfaf2da/file_handlers/tex/authoring.py#L590-L631) derives the resolution shift from the dimensions and calculates each chain length separately. It can encode the resident chain independently when slicing would give the wrong count. [REE-Lib](https://github.com/kagenocookie/RE-Engine-Lib/blob/b207aebb3fd29b5c39096ca69ff5691bc8bdd2f9/REE-Lib/OtherFiles/TexFile.cs#L590-L598) computes logical dimensions per level, clamping each axis to one. The [TEX template](https://github.com/alphazolam/RE-Engine-010-Templates/blob/96b84be60ba0792b0fab470b505dbbe39143cd77/RE_Engine_TEX.bt#L177-L210) also reads the per-file table size and 16-byte descriptors. These sources support the layout comparison. They do not establish how the original files were produced or which copy the runtime selects.

## Limits

The eight open suffixes require further layout evidence. Compressed stored chunks, general streaming joins, DDS conversion, ASTC and platform swizzles remain unsupported. The [TEX.34 pair check](../development/RE2_TEXTURES.md#tex34-arrays-and-companions) verifies shared mips without merging them. No generated result establishes retail or runtime compatibility.

## Streaming and compression gates

Validate every overlapping resident mip before joining companions. Normal maps may differ. Check each raw or compressed mip independently. Compressed chunks and GDeflate remain research. Check the 04 FB marker, u16 tile count, flags, 64 KiB tile profile and the special first entry containing final tile size. Validate the entire table before allocating. Reject unsupported size indices, nonmonotone offsets, overruns, multiplication overflow and oversized output. Interpret a zero final size only where defined. Pass actual remaining capacity to the last tile. Verify exact decompressed byte count and pitch alignment, including any 256-byte rule, and fail cleanly. The Rust notes are static observations. No crash was reproduced.
