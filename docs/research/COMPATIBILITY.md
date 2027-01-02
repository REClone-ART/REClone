# Compatibility evidence

See the [component review](ENGINE_COMPONENTS.md) for source revisions, dependency checks and remaining work.

These are independent capabilities. Each cell covers **only the named subset**. A check in the last column means a private retail input exercised at least the documented operation. It never certifies all versions, all cells or in-game behavior. A dash means no positive claim. P means a partial operation, Y means tested for the stated subset and T means an offline research tool. Detection may require a profile and filename suffix. Run means REClone can use decoded data for the named operation. There is no retail game execution here.

The columns distinguish reference, detection, header validation, binary reading beyond the header, semantic decoding, edit, write, creation, reopening output, lossless no-op round trip, conversion to another file format, execution and retail evidence. A public fixture is enough to test rejection and serialization. Only original data counts in the last column.

| Format and scope | Ref | Detect | Header | Read | Decode | Edit | Write | Create | Reopen | Lossless | Convert | Run | Retail |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| Plain KPKA 4.0, stored and Zstandard | Y | Y | Y | Y | P | – | – | – | – | – | – | P | – |
| [Plain KPKA 4.0, standalone and shared raw DEFLATE](../development/RESOURCE_MOUNTS.md#shared-deflate-payloads) | Y | Y | Y | Y | P | – | – | – | – | – | – | P | Y |
| RSZ v16 standard span, verbatim output | Y | Y | Y | Y | P | – | P | – | Y | Y | – | – | Y |
| RE3 SCN.20 objects, hierarchy and fields | Y | Y | Y | Y | P | – | – | – | – | – | – | – | Y |
| RE3 USER.2 game-rank scalar subset | Y | Y | Y | Y | P | P | P | – | Y | Y | – | – | Y |
| RE3 PFB.17 research controls | Y | T | T | T | P | – | – | – | – | – | – | – | – |
| RE2 SCN.19, PFB.16, WCC.2 and RSZ v8 tables | Y | T | T | T | P | – | – | – | – | – | – | – | Y |
| RE2 UVAR.2 tables | Y | T | T | T | P | – | – | – | – | – | – | – | Y |
| RE2 static MESH.1808312334 and MDF2.10, CPU preview | Y | Y | Y | Y | P | – | – | – | – | – | – | P | Y |
| Skinned MESH.1808312334 and 1902042334, positions and LODs | Y | Y | Y | Y | P | – | – | – | – | – | – | P | Y |
| [RE3 RT MESH.2109108288, single-LOD skeleton and CPU bind pose](../development/RE3_RT_MODELS.md) | Y | Y | Y | Y | P | – | – | – | – | – | – | P | Y |
| [RE3 RT MDF2.21, empty GPBF, binding and one existing component](../development/RE3_RT_MODELS.md#material-binding) | Y | Y | Y | Y | P | P | P | – | Y | Y | – | – | Y |
| [RE2 RT and RE7 RT MDF2.21, generated material inspection](MDF2_LAYOUT_REGISTRY.md#material-inspection) | Y | Y | Y | Y | P | – | – | – | – | – | – | – | – |
| [RE8 MDF2.19 and MH Rise Sunbreak MDF2.23, generated material inspection](MDF2_LAYOUT_REGISTRY.md#material-inspection) | Y | Y | Y | Y | P | – | – | – | – | – | – | – | – |
| [MDF2.19, .21 and .23, generated GPBF inspection, one packed pair per row](MDF2_LAYOUT_REGISTRY.md#gpbf-inspection) | Y | Y | Y | Y | P | – | – | – | – | – | – | – | – |
| [SF6 Viewer MDF2.31, generated inspection with aligned alternating GPBF pairs](MDF2_LAYOUT_REGISTRY.md#sf6-viewer-inspection) | Y | Y | Y | Y | P | – | – | – | – | – | – | – | – |
| [SF6 REasy MDF2.31, generated inspection of packed GPBF and shader LOD indices](MDF2_LAYOUT_REGISTRY.md#sf6-reasy-inspection) | Y | Y | Y | Y | P | – | – | – | – | – | – | – | – |
| [SF6 MMTRS.221102761 and .250109895, generated family and MDF2.31 row comparison](MDF2_LAYOUT_REGISTRY.md#sf6-mmtrs-families) | Y | P | Y | Y | P | – | – | – | – | – | – | – | – |
| [SF6 MMTR.221102761 and .250109895, generated declarations and direct or per-level MDF2.31 comparisons](MMTR_MEMBER_INSPECTION.md) | Y | P | Y | Y | P | – | – | – | – | – | – | – | – |
| [SF6 MMTR PS 6.6, generated heap and finite SRV array reads including Sample, SampleBias, SampleLevel, SampleGrad, SampleCmp, SampleCmpLevelZero, TextureGather, TextureGatherCmp, CheckAccessFullyMapped, CalculateLOD, optional sampler heap bindings and resource heap index flags](SF6_DXIL.md) | Y | P | Y | P | P | – | – | – | – | – | – | – | – |
| [28 explicit packed MDF2 profiles, generated layout inspection and dependency candidates](MDF2_PACKED_PROFILES.md#profile-matrix) | Y | P | Y | Y | P | – | – | – | – | – | – | – | – |
| [Resistance MDF2.13, packed inspection including explicit empty material names](ORIGINAL_BINARY_VALIDATION.md#resistance-mdf213-inspection) | Y | P | Y | Y | P | – | – | – | – | – | – | – | Y |
| [DMC5 static MESH.1808282334, same-size index edits](MESH_LAYOUT_REGISTRY.md) | Y | Y | Y | Y | P | P | P | – | Y | Y | – | – | – |
| [DMC5 MDF2.10, generated layout inspection and x64 dependency keys](MDF2_LAYOUT_REGISTRY.md#mdf210-layout-inspection) | Y | P | Y | Y | P | – | – | – | – | – | – | – | – |
| [RE2 legacy MDF2.10, ordered layouts and component bits](ORIGINAL_BINARY_VALIDATION.md#re2-legacy-mdf210-layout-reports) | Y | P | Y | Y | P | – | – | – | – | – | – | – | Y |
| [DMC5 MDF2.10, generated material creation](MDF2_LAYOUT_REGISTRY.md#mdf210-creation) | Y | P | Y | Y | P | – | P | P | Y | – | – | – | – |
| [RE2 legacy MDF2.10, ordered material creation](ORIGINAL_BINARY_VALIDATION.md#re2-legacy-mdf210-creation) | Y | P | Y | Y | P | – | P | P | Y | – | – | – | Y |
| [RE3 legacy MDF2.13, ordered material creation](ORIGINAL_BINARY_VALIDATION.md#re3-legacy-mdf213-creation) | Y | P | Y | Y | P | – | P | P | Y | – | – | – | Y |
| [DMC5 MDF2.10, static bindings and existing parameter components](MDF2_LAYOUT_REGISTRY.md#legacy-property-edits) | Y | Y | Y | Y | P | P | P | – | Y | Y | – | – | – |
| [RE2 legacy MDF2.10, existing parameter components](MDF2_LAYOUT_REGISTRY.md#legacy-property-edits) | Y | Y | Y | Y | P | P | P | – | Y | Y | – | – | Y |
| [TEX.8 and 14 additional modern suffixes, generated single-image 2D subsets](TEX_LAYOUT_REGISTRY.md) | Y | Y | Y | Y | P | P | Y | P | Y | Y | – | – | – |
| [DMC5 TEX.11, tight 2D BC1, BC4 and BC7](TEX_LAYOUT_REGISTRY.md) | Y | Y | Y | Y | Y | P | Y | P | Y | Y | – | – | – |
| [RE3 legacy MDF2.13, ordered layout, string pointers, stored hashes and component bits](ORIGINAL_BINARY_VALIDATION.md#re3-legacy-mdf213-layout-reports) | Y | P | Y | Y | P | – | – | – | – | – | – | – | Y |
| [RE3 legacy MDF2.13, standalone inspection of one named row without properties](ORIGINAL_BINARY_VALIDATION.md#propertyless-re3-legacy-materials) | Y | P | Y | Y | P | – | – | – | – | – | – | – | Y |
| [RE3 legacy MDF2.13, existing parameter components](MDF2_LAYOUT_REGISTRY.md#legacy-property-edits) | Y | Y | Y | Y | P | P | P | – | Y | Y | – | – | Y |
| [RE3 static MESH.1902042334 and MDF2.13](../development/RE2_STATIC_MODELS.md) | Y | Y | Y | Y | P | – | – | – | – | – | – | – | Y |
| [TEX.34 tight linear and BC formats, arrays, cubes and volumes](../development/RE2_TEXTURES.md#tex34-arrays-and-companions) | Y | Y | Y | Y | Y | P | Y | P | Y | Y | – | – | Y |
| TEX.10, tight BC1, BC4 and BC7 | Y | Y | Y | Y | Y | P | Y | P | Y | Y | – | P | Y |
| TEX.190820018, tight RGBA8 | Y | Y | Y | Y | Y | P | Y | P | Y | Y | – | – | Y |
| TEX.190820018, BC1, BC4, BC7, unsigned BC6H, RGBA16F | Y | Y | Y | Y | Y | P | Y | P | Y | Y | – | – | P |
| TEX.190820018 cube and volume planes | Y | Y | Y | Y | Y | P | Y | – | Y | Y | – | – | Y |
| TEX.190820018 2D array fixture | Y | Y | Y | Y | Y | P | Y | – | Y | Y | – | – | – |
| [TEX.10, .190820018 and .34 nine-image BC4 array pair inspection](ORIGINAL_BINARY_VALIDATION.md#nine-image-bc4-array-pairs) | Y | Y | Y | Y | – | – | – | – | – | – | – | – | Y |
| [RE3 single-image TEX.190820018 and .34 BC1/BC7 pairs with three leading mips](ORIGINAL_BINARY_VALIDATION.md#single-image-re3-texture-pairs) | Y | Y | Y | Y | – | – | – | – | – | – | – | – | Y |
| [RE3 legacy and RT single-image BC1/BC7 chain comparison, one to three leading mips](ORIGINAL_BINARY_VALIDATION.md#re3-chain-comparison) | Y | Y | Y | Y | Y | – | – | – | – | – | – | – | Y |
| [RE3 RT BC7 UNORM array comparison, 32 or 64 images](ORIGINAL_BINARY_VALIDATION.md#re3-rt-bc7-array-comparison) | Y | Y | Y | Y | Y | – | – | – | – | – | – | – | Y |
| [RE3 RT BC7 UNORM mip overlap, equal counts and doubled dimensions](ORIGINAL_BINARY_VALIDATION.md#re3-rt-mip-overlap) | Y | Y | Y | Y | Y | – | – | – | – | – | – | – | Y |
| [MMTR.2109101635 program and resource directories, DXBC containers and wrapped SPIR-V](../development/RE3_RT_MODELS.md#inspect-a-master-material) | Y | Y | Y | Y | P | – | – | – | – | – | – | – | Y |
| [CHAIN.46 groups and JCNS.19 type 15 outputs](ANIMATION_SHADER_EVIDENCE.md#shader-and-physics-probes) | Y | – | T | T | – | – | – | – | – | – | – | – | Y |
| MMTR.1808160001 and 1905100741 programs | Y | Y | Y | P | P | – | – | – | – | – | – | – | Y |
| [RE3 RT material texture lookup and RTEX.5 allocation fields](../development/RE3_RT_MODELS.md#load-textures-from-an-stm-directory) | Y | Y | Y | Y | P | – | – | – | – | – | – | P | Y |
| RTEX.4 dimensions and fields | Y | Y | Y | – | – | – | – | – | – | – | – | – | Y |
| MOT.78 standalone pose and CPU skinning | Y | Y | Y | Y | P | – | – | – | – | – | – | P | Y |
| MOTLIST.99 embedded motion samples | Y | Y | Y | Y | P | – | – | – | – | – | – | P | Y |
| [RE3 RT MOT.492 and MOTLIST.524 directories, local skeletons and CLIP.43 sequence IDs](../development/RE3_RT_MODELS.md#inspect-rt-motion-directories) | Y | Y | Y | Y | P | – | – | – | – | – | – | – | Y |
| [Standalone RE3 RT MOT.492 samples, pose and CPU skinning](../development/RE3_RT_MODELS.md#sample-a-standalone-motion) | Y | Y | Y | Y | P | – | – | – | – | – | – | P | Y |
| [RE3 RT MOTLIST.524 local and shared slot samples, explicit multipart CPU poses](../development/RE3_RT_MODELS.md#sample-a-list-slot-and-pose-parts) | Y | Y | Y | Y | P | – | – | – | – | – | – | P | Y |
| MOTBANK.3 list paths | Y | Y | Y | P | P | – | – | – | – | – | – | – | Y |
| [MOTBANK.3 bank fields, UVAR and JMAP paths](../development/LEGACY_DIRECTORIES.md#re3-motion-bank-records) | Y | Y | Y | Y | P | – | – | – | – | – | – | – | Y |
| [RE3 MOTBANK.3 to mounted MOTLIST.99 directories](../development/RESOURCE_MOUNTS.md#resolve-re3-motion-banks) | Y | Y | Y | Y | P | – | – | – | – | – | – | P | Y |
| [RE2 CHAIN.21 tables and mesh joint matches](../development/LEGACY_DIRECTORIES.md#re2-chain21-layout-comparison) | Y | Y | Y | P | P | – | – | – | – | – | – | – | Y |
| JCNS.11 type 15, RE2 driver values | Y | Y | Y | Y | P | – | – | – | – | – | – | P | Y |
| GPUC.5 GCLO topology probe | Y | T | T | T | P | – | – | – | – | – | – | – | Y |
| CFIL.3 and .7 strict layouts | Y | Y | Y | Y | P | P | Y | P | Y | Y | – | – | – |
| EFX.1769669 and .2228526 directories | Y | Y | Y | P | P | – | – | – | – | – | – | – | Y |
| [BNK.2 v132 embedded media and direct event paths](ENGINE_COMPONENTS.md#embedded-audio) | Y | T | T | T | P | – | – | – | – | – | – | – | Y |
| Other checked header rules below | Y | Y | Y | – | – | – | – | – | – | – | – | – | – |
| Profile hints and reference-only families below | P | – | – | – | – | – | – | – | – | – | – | – | – |

For the combined private sample results and the remaining cross-game differences, see [asset validation](ASSET_VALIDATION.md).

## Version boundaries

The following groups share the header-only row. [Asset controls](../../tests/cli/asset_table_tests.py) and [behavior controls](../../tests/cli/game_resources_tests.py) exercise the rules. Some require only signature, version and minimum length. Suffixes with a stronger capability above take precedence.

| Family | Header-only suffixes |
|---|---|
| MOT | 65, 458, 495, 603, 613, 932, 973, 983, 993 |
| MOTLIST | 85, 486, 528, 653, 663, 992, 1036, 1047, 1057 |
| MOTPACK | 1001, 1012, 1022 |
| MOTTREE | 4, 5, 10, 13, 14, 19, 21, 22, 28 |
| JCNS | 12, 16, 19, 22, 35, 36, 102 |
| GUI, JNTEXPRGRAPH, RTEX | GUI 270020, JNTEXPRGRAPH 6, RTEX 6 |
| FSM and MOTFSM | FSM 16, MOTFSM 17 |
| BHVT and FSMV2 | BHVT 30, 34, 40, 41 and FSMV2 30, 34, 40, 41, 42 |
| MOTFSM2 | 30, 31, 36, 42, 43, 45 |
| TMLFSM2 | 41053002, 41054003, 41085004, 42089004, 42090004, 42091004 |
| CLIP | 27, 34, 40, 43, 53, 54, 62, 72, 85, 86, 89, 90, 91 |

For any other entry in the [18-game version catalog](../development/FORMAT_PROFILES.md), assume at most a filename hint unless its capability is established separately. The [upstream inventory](UPSTREAM_RECOVERY.md) records evidence and import terms. A reference can be a version hint, layout or external source. P in the reference-only row makes no claim that every requested system has a documented layout.

## Boundaries by system

- **Archives and scene data.** [Mounts](../development/RESOURCE_MOUNTS.md) read selected entries and resolve explicit dictionaries. One original patch verified 116 DEFLATE reads across 52 distinct payloads. Four hashes have no candidate path in the bundled RE3 RT list. [RE3 scene fields](../development/RE3_SCENE_FIELDS.md) preserve unresolved spans. [USER exports](../development/RE3_RANK_EXPORT.md) cover one guarded scalar at a time. MSG, UVS.7, general PFB authoring and UVAR expression execution are open.
- **Historical compatibility.** Only the three [approved manager CRCs](RE2_TABLES.md) extend the RE2 outer table check. ContextSteam type ffd9eaab has pinned CRC b813ddec and observed alternate 72a59ec7. The two payloads differ. GroundFixer type 6b5ed204 has pinned CRC 5e41d29f and observed alternate f1cbc52d. All 15 tested alternate prefabs reached the end with the 11-field walk. This cannot prove field meanings. Neither alternate is enabled.
- **Rendering.** [Texture documents](../development/RE2_TEXTURES.md) replace complete encoded levels. [Single-mip creation](../development/CLI.md#texture-documents) takes tightly packed DXGI bytes and adds profile-specific padding. BC creation requires pre-encoded blocks. Block encoding, DDS interchange, STMESH and morph targets remain open. The [preview](../development/SOFTWARE_RENDERER.md) uses two material slots on the tested prop. Shader definitions, compiled stages, reflection, render states, constants, sampler and light metadata remain distinct from executing MMTR, SDF and RTEX.
- **Motion.** [Three vector IDs](../development/MOT78.md#disputed-vector-parameters) remain unsupported. [Character assembly](../development/CHARACTER_POSES.md) is explicit and pose evaluation is partial. MOTCLIP, UCURVE, FBXSKEL, REFSKEL, blending across clips, retargeting and root-motion extraction remain open.
- **Physics and effects.** [Driver evaluation](../development/LEGACY_DIRECTORIES.md) stops before target composition. [CHAIN.21](../development/LEGACY_DIRECTORIES.md#re2-chain21-layout-comparison) reads directories and compares joint hashes. Chain simulation, CHAIN2, CLSP, RCOL and GPUC require further native work. [CFIL](../development/CFIL.md) needs original inputs. The pinned fastefx.cpp and fastparticles.cpp are references. Emitters, particles, curves, hierarchy execution and GPU simulation remain open.
- **Gameplay, interface and sound.** NAV, TML, DLGTML and behavior execution are open. Sound indexes map sources to events. They do not play BNK, PCK, WEM, WEL or WCC. GUI.340020 and interactive UI and localization remain open.
- **Runtime.** A resource catalog, transform hierarchy and a callable CPU renderer exist. TDB runtime reflection, managed and native object lifetime, live GameObjects, component updates, simulation, input, camera control and a standalone interactive game loop are open.
