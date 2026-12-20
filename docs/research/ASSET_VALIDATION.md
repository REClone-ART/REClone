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

All 57 RE8 candidates have basenames in the [RE8 Steam path list](https://github.com/Ekey/REE.PAK.Tool/blob/d22c15314e84eecd31480acfe692092c48043ac0/Projects/RE8_STM_Release.list). The three unresolved types are `app.EventMessageData`, `app.Em1260.Em1260UniqueParameter` and `app.ItemSpecificationData.SpecUnit.BasicSpec`. Preserve them as observations. The type and path evidence is insufficient to identify an exact release. No compatibility exceptions were added. The separate [RE2 checker](RE2_TABLES.md) passed all 17 PFB.16 files including nine embedded RSZ blocks.

## Native results

- The [RE2 chain reader](../development/LEGACY_DIRECTORIES.md#re2-chain21-layout-comparison) checked two chains and their corresponding meshes. Joint matching does not apply constraints.
- The [bank graph](../development/RESOURCE_MOUNTS.md#original-bank-checks) followed 35 original RE3 rows. At frame 12.5 the sampler reported 566 direct motions across 38 distinct list payloads. Of 194,632 tracks, 755 reported [disputed vector parameters](../development/MOT78.md#disputed-vector-parameters). A successful directory read does not resolve those codecs.
- The dedicated EFX readers accepted 48 distinct files and listed 457 entries. All 14 master material directories and three JCNS directories opened. The legacy texture inspector accepted 51 TEX.10 and 31 TEX.190820018 payloads after removing attachment copy suffixes in temporary filenames. The generic metadata command covers a narrower set of [header families](../development/GAME_RESOURCES.md#check-a-file-header).

## Evidence for remaining readers

These are independent structural checks. They do not enable new profiles or native readers.

| Family | Evidence and next boundary |
|---|---|
| [TEX.34](../../third_party/references/serialization/REE-Lib/OtherFiles/TexFile.cs) | Seven files use a 40-byte header. Byte 14 counts images and byte 15 gives the per-image mip directory size in bytes. For 130 records of 16 bytes each, the 64-bit offset, pitch and size agree with block geometry and cover the payload through EOF. Formats 72, 83, 98 and 99 occur. Include the 32-image array in tests and keep the older header layouts separate. |
| [RCOL.11](../../third_party/references/serialization/REE-Lib/RszFile/RcolFile.cs) | One sample has group, data and request offsets at header bytes 48, 56 and 64. The embedded RSZ v16 block has two objects and four non-null records. All four match both legacy RE3 schemas. Test variable group and shape counts before generalizing. |
| RBS.27 | All 14 files start with `BODY`. The first pointer at +16 is 64. The pointer at +24 equals 64 plus 240 times the 32-bit value at +4. The next span is not uniform across the set. These are candidate bounds, with no established physics semantics. |
| [TML.34 and UCURVE.43](../../resources/metadata/clip/layouts.json) | One timeline and four curves use `CLIP`. Nonzero header offsets lie between the end of the relevant 152- or 160-byte header and EOF. Their headers report 32 keys in aggregate. Verify key records and interpolation separately. |
| BNK.2 | One version 132 bank has four bounded chunks in order, BKHD, DIDX, DATA and HIRC. Validate object and media references before playback. |

## Upstream comparison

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
