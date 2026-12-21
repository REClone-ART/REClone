# Cross-game asset validation

This review uses private samples outside the repository. Only aggregate observations, format identifiers and public references are recorded. The [compatibility matrix](COMPATIBILITY.md) describes the native support available to callers.

## Identity and provenance

All 1,048 archive members passed ZIP integrity checks. SHA-256 identified 1,010 distinct payloads, of which 30 already occurred among 373 distinct earlier loose inputs. The union contains 1,353 distinct payloads from 1,467 file occurrences. Within the archive, 21 case-folded basenames each identify more than one payload. Across both inputs the count is 83.

Keep each occurrence and its virtual name when testing dependencies. Deduplicate by content only for byte-level statistics. For example, two different banks with one basename belong to different dictionary candidates. Conversely, deleting alternate names for identical motion lists loses three valid dependency edges in the reconstructed mount.

## RSZ compatibility

Use the outer container's RSZ offset, validate its table bounds and compare every distinct non-null (type ID, CRC) pair in that table. The comparison used the 8 [RE_RSZ](../../tools/rsz/schema_manifest.json) snapshots, 8 [REasy](../../tools/rsz/reasy_manifest.json) counterparts and 14 [research dumps](../../tools/rsz/reasy_research_manifest.json). Each input matched its manifest digest. This test covers outer tables only. A complete table match cannot authenticate provenance, field offsets, nested instances or gameplay behavior.

| Archive occurrences | Outer table result |
|---:|---|
| 868 | Only the two RE3 RT snapshots match completely |
| 5 | Both RE3 RT snapshots match, along with other profiles |
| 1 | Only RE_RSZ for RE3 RT matches |
| 17 | Both legacy RE2 snapshots match |
| 1 | Both legacy RE3 snapshots match |
| 54 | Both RE8 snapshots match |
| 3 | Each differs from both RE8 snapshots by one pair and has no complete match |

All 874 SCN.20, PFB.17 and USER.2 entries in the RT-labelled folder matched RE_RSZ for RE3 RT. One scene contained two differing manager CRCs. Keep both pinned schemas independent.

| Type | Type ID | Observed and RE_RSZ RT | REasy RT |
|---|---|---|---|
| offline.OptionManager | e4646bae | 5ffad3a4 | 40cb3143 |
| offline.gamemastering.MessageManager | fd9470f2 | 66e5222c | 7cc58a8f |

A separate [original patch](../development/RESOURCE_MOUNTS.md#shared-deflate-payloads) supplied 24 distinct prefabs and one scene. All 712 distinct non-null outer RSZ type and CRC pairs matched REasy RT. The two manager entries above differed from RE_RSZ RT in this sample. The corresponding scenes had the same type sequence but differed in two CRC words and one payload word. Keep the two pinned schemas separate and check each file against the selected schema before interpreting fields.

All 57 RE8 candidates have basenames in the [RE8 Steam path list](https://github.com/Ekey/REE.PAK.Tool/blob/d22c15314e84eecd31480acfe692092c48043ac0/Projects/RE8_STM_Release.list). The three unresolved types are `app.EventMessageData`, `app.Em1260.Em1260UniqueParameter` and `app.ItemSpecificationData.SpecUnit.BasicSpec`. Preserve them as observations. The type and path evidence is insufficient to identify an exact release. No compatibility exceptions were added. The separate [RE2 checker](RE2_TABLES.md) passed all 17 PFB.16 files including nine embedded RSZ blocks.

## Native results

- The [RE2 chain reader](../development/LEGACY_DIRECTORIES.md#re2-chain21-layout-comparison) checked two chains and their corresponding meshes. Joint matching does not apply constraints.
- The [bank graph](../development/RESOURCE_MOUNTS.md#original-bank-checks) followed 35 original RE3 rows. At frame 12.5 the sampler reported 566 direct motions across 38 distinct list payloads. Of 194,632 tracks, 755 reported [disputed vector parameters](../development/MOT78.md#disputed-vector-parameters). A successful directory read does not resolve those codecs.
- The dedicated EFX readers accepted 48 distinct files and listed 457 entries. All 14 master material directories and three JCNS directories opened. The legacy texture inspector accepted 51 TEX.10 and 31 TEX.190820018 payloads after removing attachment copy suffixes in temporary filenames. The generic metadata command covers a narrower set of [header families](../development/GAME_RESOURCES.md#check-a-file-header).

### RT skeletal models and materials

The [native RE3 RT inspector](../development/RE3_RT_MODELS.md) read six original skeletal files and rejected four static RT files at the skeleton boundary. All ten passed header recognition. The separate comparison used Python little-endian records and the results of a local C++ harness. It covered positions, packed and expanded directions, both UV sets, every joint index and effective weight, triangle indices, draw ranges, bounds, LOD distances, name remaps, material slots, palettes, parent indices and all local, global and inverse-bind matrices. All six matched. Maximum absolute coordinate error after native bind-pose skinning was below 0.00000036.

| Sample | Vertices | Triangles | Bones | Palette | Draws | Nonzero eighth weights |
|---|---:|---:|---:|---:|---:|---:|
| Body | 52,055 | 80,390 | 190 | 128 | 23 | 0 |
| Part A | 41,720 | 43,082 | 260 | 254 | 5 | 354 |
| Part A auxiliary mesh | 1,323 | 2,431 | 260 | 249 | 1 | 38 |
| Part B | 44,742 | 41,809 | 36 | 17 | 1 | 0 |
| Part C | 57,210 | 90,926 | 187 | 127 | 21 | 1 |
| Part D | 33,278 | 32,485 | 36 | 17 | 2 | 0 |
| Total across files | 230,328 | 291,123 | 969 | 792 | 53 | 393 |

The 393 positive remainders ranged from 1 to 12. Each affected vertex had seven positive stored weights, eight distinct palette indices and a zero storage tail. The derived value was at most the smallest stored positive weight. The [RE2/RE3 RT profile](../../third_party/references/asset_formats/file_handlers/mesh/profiles/re_rt_profile.py#L43-L58) enables the implicit lane, while the general RT family profile defaults to explicit weights. Keeping this rule specific to the tested layout preserves the legacy sum check. Runtime deformation under animation remains unverified.

Part D also had a legacy counterpart. Its raw vertex planes, padded index bytes, hierarchy links and decoded results matched across the two layouts, including bounds, assignments and matrices. A later comparison recovered the legacy body sample and confirmed the same five vertex planes, index buffer, hierarchy, palette, bone remap and three matrix arrays as the RT body. Native skeleton reports agreed on bones, material names, draw count, LODs, palette and bind error. The RT body's final influence is zero throughout. The other parts above still require the implicit-weight rule.

The material check read 17 original MDF2.21 files. All 118 rows matched an independent comparison of names, stored hashes, shader types, flags, master paths, 1,759 texture slots and 4,573 properties containing 8,107 scalar values. The texture slots include 73 render-target references. Three materials were textureless. Twelve character mesh and material combinations resolved all 109 slots by exact name. Eight combinations required reordering. These are row and dependency-name checks. The next comparison measures texture availability.

[Generated tests](../../tests/cli/skeleton_tests.py) cover two draws with padding, nonidentity bone and material remaps, the implicit last influence, zero texture counts and malformed tables. A local AddressSanitizer and UndefinedBehaviorSanitizer harness tested every proper prefix and single-bit change of the generated pair, plus selected single-bit changes in the private controls. It tried 167,242 inputs, with 69,264 structurally accepted and no sanitizer diagnostic. This is a memory-safety check on those paths only.

### RT motion directories

An independent Python read compared [native directory output](../development/RE3_RT_MODELS.md#inspect-rt-motion-directories) with 109 distinct MOTLIST.524 files from 120 occurrences. Two lists had no slots. All 4,055 slots agreed on number, kind and offset. There were 2,507 empty slots, 234 tree entries and 1,314 motion entries. The latter included 71 aliases. Within each list, repeated offsets referred to a single parsed motion.

Across 1,243 distinct embedded motions the two reads agreed on names, frame counts, playback rates, bone counts, 217,596 bone clips and 423,422 channel tracks. There were 59 local skeletons. The remaining 1,184 motions ended at their aligned skeleton offset. The [same-list checks](ANIMATION_SHADER_EVIDENCE.md#shared-skeleton-and-multipart-checks) resolved 806 of them.

The standalone MOT.492 supplied 189 bones and 186 animated joints across 366 channel tracks. All animated indices and hashes agreed with the local table. The tested MESH.2109108288 shared 187 bone names and all their immediate parent names. Of the animated joints, 184 matched by name. Two remained unmatched. These checks cover directories and skeleton comparisons only.

The [codec and sequence comparison](ANIMATION_SHADER_EVIDENCE.md#motion-directories) extends these checks to scalar parameter bounds, signed track IDs and same-list skeleton conflicts.

### RT material texture coverage

A separate pass reconstructed an STM directory from original TEX.34 and RTEX.5 files. Several files arrived without their full directory. Each resident file was placed at its declared material path. Retained directory suffixes agreed. Where the basename alone was ambiguous, the reconstruction used the requested virtual path. All five streaming pairs matched on all 34 shared mip records. Two larger files added one level each. The two additional BC7 pairs (DXGI 98 and 99) each supplied a 2,048 and a 1,024 pixel level above seven resident levels starting at 512 pixels. This tests a reconstructed mount, without establishing the original install locations or load order.

The 17 MDF2.21 files contained 1,759 texture slots and 126 distinct paths. All 126 appeared in the RE3 RT dictionary. An independent Python walk compared every slot with the [native loader](../development/RE3_RT_MODELS.md#load-textures-from-an-stm-directory). Three material files had every referenced input present.

| Result | Distinct paths | Slot references |
| --- | ---: | ---: |
| Resident TEX.34 | 79 | 1,205 |
| Verified streaming pair | 5 | 219 |
| RTEX.5 descriptor | 4 | 68 |
| Missing TEX.34 or RTEX.5 | 38 | 267 |

The missing paths comprised 36 textures and two descriptors. The 12 matching mesh and material combinations reproduced their bindings in mesh order, including missing items. All input files remained unchanged. No shader behavior is inferred from a slot name.

The latest companion pair brings the total to 144 distinct TEX.34 files. It adds one material path and resolves 64 slots. Its resident and streaming chains begin at 128 and 512 pixels respectively.

In the preceding check, eight uploads contained five distinct BC7 files, including those two additional pairs. All five round-tripped byte for byte and all 33 mip levels matched Pillow BC7 decoding across 11,883,840 pixels. These three paths resolved 619 additional slot references.

In the earlier comparison, 137 distinct TEX.34 files round-tripped byte for byte. The 1,078 image and mip records held 1,177 slices. All 105,724,650 pixels matched separate checks using a Python directory walk, RGB565 and BC4 interpolation, channel expansion, binary16 conversion, Pillow BC7 decoding and Mesa OpenGL unsigned BC6H readback. The comparison used RGBA8 or RGBA32F in stored color space. A local AddressSanitizer and UndefinedBehaviorSanitizer run exercised the loader on all 17 materials and 91,186 texture probes including truncated inputs and header and directory mutations. No sanitizer diagnostic occurred.

### TEX.34 and legacy static meshes

Seven [TEX.34 documents](../development/RE2_TEXTURES.md#tex34-arrays-and-companions) covered 130 records and 1,714,048 pixels, including a 32-image array. An independent little-endian read confirmed the 40-byte header, 16-byte directory rows, offsets, pitches, sizes and complete coverage through EOF. All seven files reserialized and reopened byte-identically. Replacing the final level of each scratch copy with a one-bit change altered exactly one byte per output. The original inputs remained unchanged.

| DXGI | Image and mip records | RGBA8 comparison |
|---|---:|---|
| 72 | 6 | Pillow agreed on alpha. 88,931 RGB bytes differed by one. An independent RGB565 calculation matched all 349,440 output bytes. |
| 83 | 6 | Pillow BC5 matched exactly after assigning blue 0 and alpha 255. |
| 98, 99 | 114, 4 | Pillow BC7 matched exactly. |

The independent BC1 calculation interpolated the two endpoint values in their original 5/6/5 ranges, scaled to 255 and rounded once. [The regression test](../../tests/cli/tex_document.py) checks this convention. For each of the seven files, removing its first mip per image and rebuilding the directory with bit 0 set produced a test resident document. All 92 remaining levels matched their source files. A change to the last byte of each resident caused rejection. These are derived pairs. A [separate native run](#tex34-bc1-unorm-and-original-companions) covered the two original pairs.

Two [legacy static model](../development/RE2_STATIC_MODELS.md) pairs had one UV set. A separate Python `struct` read matched the native positions, packed normal and tangent bytes, expanded binary16 UVs, compact triangle indices, draw ranges, material names, numeric parameters and texture references. Neither pair required a synthetic second UV.

| Suffix pair | Vertices | Indices | Draws | Properties | Texture slots |
|---|---:|---:|---:|---:|---:|
| MESH.1808312334 and MDF2.10 | 4 | 6 | 1 | 42 | 8 |
| MESH.1902042334 and MDF2.13 | 3,765 | 3,765 | 13 | 22 | 5 |

A local C++ harness instrumented the affected readers and writers with AddressSanitizer and UndefinedBehaviorSanitizer. Across the eleven inputs it tried 14,371 prefixes and single-bit changes. No sanitizer diagnostic occurred. 4,021 variants were still structurally valid to the reader. These checks cover memory safety on the tested paths, with no claim about the correctness of altered assets in a game.

## Evidence for remaining readers

These are independent structural checks. They do not enable new profiles or native readers.

| Family | Evidence and next boundary |
|---|---|
| [RCOL.11](../../third_party/references/serialization/REE-Lib/RszFile/RcolFile.cs) | One sample has group, data and request offsets at header bytes 48, 56 and 64. The embedded RSZ v16 block has two objects and four non-null records. All four match both legacy RE3 schemas. Test variable group and shape counts before generalizing. |
| RBS.27 | All 14 files start with `BODY`. The first pointer at +16 is 64. The pointer at +24 equals 64 plus 240 times the 32-bit value at +4. The next span is not uniform across the set. These are candidate bounds, with no established physics semantics. |
| [TML.34 and UCURVE.43](../../resources/metadata/clip/layouts.json) | One timeline and four curves use `CLIP`. Nonzero header offsets lie between the end of the relevant 152- or 160-byte header and EOF. Their headers report 32 keys in aggregate. Verify key records and interpolation separately. |
| BNK.2 | One version 132 bank has four bounded chunks in order, BKHD, DIDX, DATA and HIRC. Validate object and media references before playback. |

## Asset source audit after PR #48

The [inventory](upstream_inventory.json) keeps the previous 62 project pins, records the REFramework revision change separately and adds 18 project trees. One historical MDF Manager URL is an alias. The 80 trees contain 13,492 blob paths with 10,076 distinct Git object IDs. The audit counts each path once per project and excludes directories and submodule commits.

All 1,117 [manifest entries](../../third_party/references/manifest.json) matched their pinned local contents and their reviewed upstream paths. These entries include shared notices and two identical headers required under different include names. The byte comparison downloaded 678 selected paths across 36 projects as 652 distinct blobs (10,338,751 bytes). Of those blobs, 191 already occur in the local reference manifest. Other tree entries received path and identity checks only. The comparison added no third-party source, game files or executable dependencies.

| Area | Finding and boundary |
|---|---|
| Blender tools and materials | [REME](https://github.com/TrueShadow01/REME-RE-Engine-Blender-Addon/tree/51fa11ad974270a7ec6cff617d5972dc24e5f60c) and [RE Mesh Editor](https://github.com/NSACloud/RE-Mesh-Editor/tree/622daa75b41ec622c3444ecb44ef31a651692687) share 138 distinct blobs. Their primary MESH, MDF and TEX readers differ. REME's asset browser MDF reader matches [RE Asset Library](https://github.com/NSACloud/RE-Asset-Library/blob/4d04bde69693b2eb613fb0b9625a2dc3282f74d5/modules/mdf/file_re_mdf.py) exactly. Silvris and SilverEzredes have different MDF readers. Keep their version choices separate. |
| Texture and mesh layout | The count representations intersect for the tested TEX.34 files. Both single-UV meshes declare three planes. The material parameter order changes at MDF2.13. The existing native readers can share validation across these subsets. |
| Archives, scenes and messages | Selected Rust and C# archive records, RSZ readers, chain readers, message tools and 010 templates provide cross-checks. The available controls do not establish new PAK variants, message writes or physics behavior. |
| Runtime and game-specific tools | The REFramework book, editor loaders, runtime project descriptions, mod pages and scripts explain integration points. Game-specific runtime tools, update utilities and unrelated projects remain outside the engine build. |

To repeat the byte comparison, run `python3 tools/verify_upstream.py --github` with an authenticated GitHub CLI. This optional audit uses 80 recursive trees and 652 individual blob requests. It checks every path pattern against the pinned tree, verifies the Git identity of each selected download and hashes a sorted index of the resulting SHA-256 digests. The selection patterns match whole relative paths, including nested directories. No third-party code runs. Builds and ordinary tests use no audit network calls.

## Earlier upstream comparison

Compared the default branch trees of the [62 indexed projects](upstream_inventory.json) and four additional projects linked from the [Havens-Night directory](https://github.com/Havens-Night/REEngine-Modding-Documentation/blob/f4da2d63d92fa154e6f1d7bf1cf2cc82ecad3484/README.md). Together they contained 11,765 blob paths and 8,580 distinct Git blob IDs. All 1,113 [local reference entries](../../third_party/references/manifest.json) matched their source paths. Among the 62 recorded trees, the [REFramework difference](https://github.com/praydog/REFramework/compare/19a0010086fe5a9d03288cfa69e88e1ccfe96ef5...d8f215acbb7c69edfe959a8c60730f6910b12e52) affected seven .NET, OpenXR and test paths. The old MDF-Manager_RE4R URL resolves to the already indexed [MDF-Manager](https://github.com/SilverEzredes/MDF-Manager/tree/63815f611d7372f9a9fbe00c51bbfbef7df79c6d).

| Additional source | Relevance |
|---|---|
| [ree-pak-gui](https://github.com/eigeen/ree-pak-gui/tree/29679df293a6d1e1c59c4e9376794d60b1e1d2fa/src-tauri) | Archive grouping and Rust MESH and MDF preview code for comparison |
| [RE_MSG](https://github.com/dtlnor/RE_MSG/blob/3b78deae1a9af2711c83810de804513f23ed4ac3/RE_MSG.bt) | Versioned message layout for future localization work |
| [Skill Maker](https://github.com/alphazolam/Skill-Maker/tree/b9d5d51e369dc19873adfb05eb7967e53388b403) | Game-specific Lua tools |
| [DD2 Content Editor](https://github.com/kagenocookie/dd2-content-editor/tree/12e6c0fc80c66b70e974cf3f39e9e33b7c04d211) | REFramework-dependent editing and JSON serialization |

None supplies the missing RE2 hit-filter control or measured JCNS transforms. The implementation uses existing C++ utilities and adds no third-party dependency.

## RE3 RT body material checks

An independent read of two MDF2.21 body materials resolved the same six logical resources against the RE3 RT path list. Eight distinct private files cover those resources because two textures have both a resident file and a higher-resolution companion. The following observations apply to these samples only.

| Resource | Observation |
|---|---|
| MMTR.2109101635 | The SDF header gives five targets and 692 programs per target. All 3,460 rows fit a 264-byte stride. The five tables share the same 692 name offsets, with terminated names between the tables and the data section. The legacy native reader requires four targets. |
| RTEX.5 | Both 64-byte [descriptors](../../resources/metadata/rtex/layouts.json) specify 512 by 512, with format codes 28 and 61. The render-target and unordered-access flags are set. These are allocation descriptors without pixel data. |
| TEX.34 | The five files contain 38 bounded mip records. The 1,024 and 2,048 pixel dirt pair shares eight identical levels. The 512 and 1,024 pixel blood-mask pair shares seven. Each larger file adds one top level. The remaining mask is a single 256 pixel texture. |

Match companions by logical path, dimensions, format and overlapping mip bytes, preserving both physical files. The observed data fits ordinary block-compressed mip sizes. These samples do not validate [GDeflate decompression](ENGINE_SOURCE_SELECTION.md#scene-posing-lit-draws-and-compressed-texture-pages), shader execution or native RT rendering.

### TEX.34 BC1 UNORM and original companions

[REasy](../../third_party/references/asset_formats/file_handlers/tex/dxgi.py#L37-L38) and the matching [REME](https://github.com/TrueShadow01/REME-RE-Engine-Blender-Addon/blob/51fa11ad974270a7ec6cff617d5972dc24e5f60c/modules/tex/enums/tex_format_enum.py#L74-L75) and [RE Mesh Editor](https://github.com/NSACloud/RE-Mesh-Editor/blob/622daa75b41ec622c3444ecb44ef31a651692687/modules/tex/enums/tex_format_enum.py#L74-L75) tables agree with [DirectX](https://github.com/microsoft/DirectX-Headers/blob/656fef2c2310bf41060741887713670718917655/include/directx/dxgiformat.h#L83-L85) on BC1 UNORM (71) and BC1 UNORM sRGB (72). REClone already decoded both formats. The TEX.34 layout check excluded 71.

The installed CLI copied 11 private RE3 RT textures byte-for-byte. The four DXGI 71 files contained 29 mip levels. An independent RGB565 calculation matched all 2,446,592 decoded pixels. Replacing the final encoded level on scratch copies changed only the intended byte in each file. Pillow matched the remaining 57 BC7 levels.

| DXGI | Resident flags | Streaming flags | Identical shared levels |
|---|---|---|---:|
| 71 | `0x481` | `0x480` | 7 |
| 99 | `0x581` | `0x580` | 8 |

Each streaming file supplied one additional top level. Both pairs failed as expected after reversing the inputs, changing the format, toggling the streaming file's low flag bit or modifying a shared level. No private inputs are required by the [generated tests](../../tests/cli/tex_document.py).
