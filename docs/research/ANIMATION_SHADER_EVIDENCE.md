# RE3 RT motion, shader and physics evidence

The baseline is [4e63a10](https://github.com/REClone-ART/REClone/tree/4e63a10c726842926e5b4af509d65f783b0aab20). The earlier workspace reported surveying 106 repositories and comparing 279 resource files. This review checked selected implementations and five disputed tables. The binary results below were reproduced separately with private originals. The repository contains synthetic fixtures and aggregate observations only.

## Motion directories

The [native directory reader](../development/RE3_RT_MODELS.md#inspect-rt-motion-directories) and a separate little-endian walk agreed across 109 distinct MOTLIST.524 files from 120 inputs. Deduplicate by file contents, then by offset within each list. Keep aliases in the slot table. The resulting 1,243 MOT.492 entries contain 217,596 animated bone clips and 423,422 channel tracks. Summing track key counts gives 9,468,974 records. Hashing each body up to its nonzero declared size or otherwise its skeleton offset gives 910 distinct slices. Identical bodies can have different owners.

Of 59 local skeletons and 1,184 external motions, only the former have verified local ownership. Comparing each external motion with candidates in its own list gave these results.

| Comparison | Motions | Decision |
| --- | ---: | --- |
| Count and every animated joint index/hash agree with a candidate | 806 | Check the first owner, hierarchy and ambiguity below |
| Same count but conflicting hashes | 120 | Reject the apparent match |
| No matching count | 258 | Keep unresolved |

The standalone motion has 189 bones, 186 animated joints and 366 tracks (146 translation, 177 rotation, 43 scale). The 246 single-key and 120 multi-key tracks hold 5,590 keys in total. The header reports 156 frames at 60 FPS. On the body mesh, 184 animated names matched and all 187 common bones agreed on immediate parent names. One of the two missing animated names occurred with the expected parent in another mesh. Its assembly role is unproven.

### Translation parameters and embedded clips

For every track, collect motion-relative header offsets, clip and sequence pointers, track starts, frame, value and parameter offsets and the body end. Sort distinct positions. For each of the following translation codes, all scalar values fit before the parameters and the next referenced byte is exactly 12 bytes after the parameter start.

| Code | Axis | Embedded occurrences |
| --- | --- | ---: |
| `0x41` | X | 515 |
| `0x42` | Y | 1,075 |
| `0x43` | Z | 517 |

The independent standalone control at joint 114 has tag `0x2430F2`, frames 0, 35 and 156 at `0x50ec`, scalar values at `0x50f0`, parameters at `0x50fc` and the next reference at `0x5108`. The reader bounds four bytes per key and three float-sized parameters for these MOT.492 translations. It leaves coefficient use, sampling, scale, quaternion encodings and legacy MOT.78 behavior separate. Requiring 32 bytes here could cross into the next field or reject a valid short tail.

The sequence count at byte 116 and pointer at byte 48 lead to a table of motion-relative offsets. In the observed records the CLIP pointer at +8 points to the record start plus 64. The track pointer is at +16 and count at +28. All 2,864 embedded and two standalone CLIP headers report version 43. The first four bytes in each 28-byte sequence track were all ones for all 5,364 embedded and four standalone IDs. Read that field as signed `-1` and leave its meaning open. The reader does not interpret CLIP properties.

The [generated tests](../../tests/cli/rt_motion.py) exercise short tails, interior overlaps, a different channel with the same tag, signed and positive IDs, invalid pointers, wrong versions and unresolved skeletons. A separate local ASan/UBSan run exercised 32,816 prefix, tail and byte mutations across 121 inputs. It accepted 546, rejected 32,270 and reported no sanitizer diagnostic. Structural acceptance says nothing about pose accuracy.

## Standalone sampling

The [native sampler](../../src/animation/mot492.cpp) and a separate little-endian reader were checked on the standalone motion above. Three constant value buffers were shared by groups of 11, 6 and 2 tracks. Identical constant ranges are legal in this sample. A one-byte displacement into an existing range fails the [generated tests](../../tests/cli/mot492.py).

For joint 114 the Z scalar replaces the third base coordinate. X and Y stay constant through all three keys. Values below are rounded.

| Frame | X | Y | Z |
|---|---|---|---|
| 0 | 0.14052923 | -0.00609851 | -0.02768802 |
| 35 | 0.14052923 | -0.00609851 | -0.02928350 |
| 156 | 0.14052923 | -0.00609851 | -0.02797104 |

For comparison the separate reader used the pinned [REasy Curve calculations](../../third_party/references/asset_formats/file_handlers/motion/keys.py) with the inherited vector and quaternion tables. Compare quaternions after choosing equivalent signs. Across frames 0 through 156 inclusive plus 12.5, 35.5 and 95.5, all 5,590 stored keys agreed exactly. Across 58,560 channel samples the largest absolute component difference was below 6 × 10⁻⁸. The file exercised translation codes `00/20/22/40/43`, rotation codes `20/21/22/30/40/41/42/43/50/60/C0` and scale `00` (hex).

The body mesh has 190 bones and 52,055 vertices. CPU bind skinning reproduced the input positions within 2.4 × 10⁻⁷ model units per coordinate. A separate NumPy calculation read the mesh tables directly, built rotations from quaternion cross products, composed local transforms in parent order and blended inverse-bind transforms using all eight effective weights. Compare at frames 0, 12.5, 35, 78 and 156. The largest differences were below 3.1 × 10⁻⁷ per global matrix element and 4.8 × 10⁻⁷ per vertex coordinate.

All 366 tracks decoded. The mesh used 362 of them. Two channels each on `r_holster_muscle` and `setProp_D_00` had no matching body joint, so the pose is partial. These are offline comparisons for one pairing. The following comparisons extend this test to shared skeletons and attachments. In-game playback remains unverified.

## Shared skeleton and multipart checks

A separate little-endian walk checked 4,055 slots in 109 original MOTLIST.524 files against the [directory and binding results](../development/RE3_RT_MODELS.md#sample-a-list-slot-and-pose-parts). All numbers, switches, offsets, first slots and ownership decisions agreed. Each of the 59 lists with embedded motions had exactly one local skeleton on the first MOT. Each had one root, parent-first order and unique bone hashes.

| Result per distinct offset within a list | Motions | Posed on the three tested meshes |
|---|---:|---:|
| Local skeleton | 59 | 43 |
| Shared skeleton | 806 | 753 |
| Bone count mismatch | 258 | Skipped |
| Animated index and hash conflict | 120 | Skipped |

Sampling the 865 eligible motions at half their declared duration decoded 299,107 channels. The selected body and two attachments accepted 796 poses, including partial ones. The other 69 failed the motion-to-mesh parent check. This test separates skeleton ownership from character compatibility.

The three parts had 190, 260 and 36 bones, with 14 and four shared bones on the attachments. They contributed 52,055, 41,720 and 44,742 vertices. The combined rig had 468 distinct bones. The first attachment omits two intermediate shoulder helpers yet preserves the nearest represented ancestors and shared global binds. A separate mesh containing `setProp_D_00` had parent and bind conflicts. The original standalone pose still has four unapplied channels on the tested assembly.

At frames 0, 12.5, 35, 78 and 156, a separate calculation compared one standalone, one local and one shared motion. It read the original mesh tables, used the pinned REasy curve math and evaluated the hierarchy and all eight effective weights in NumPy. Across all 15 poses the maximum absolute differences were below 6 × 10⁻⁸ per channel component after quaternion sign alignment, 7 × 10⁻⁷ per global matrix element and 1.2 × 10⁻⁶ model units per vertex coordinate. No in-game poses were captured.

[Generated list tests](../../tests/cli/rt_binding.py) cover reversed physical order, aliases, repeated numbers with different switches, conflicts and cross-object range failures. [Character tests](../../tests/render/character_tests.cpp) exercise attachment-only channels, small bind offsets and omitted ancestors. Local ASan and UBSan checks covered the character tests and 11,521 list inputs including every prefix and single-bit change of one generated list, with no diagnostics.

## Metadata revisions

The [five animation and render-target variants](../../resources/metadata/variants.json) from [51336e7](https://github.com/seifhassine/REasy/tree/51336e71740970d350af1a2827ce82d8bdfaf2da/resources/data) can be [queried offline](../development/ASSET_TABLES.md#compare-reasy-revisions) alongside [d061841](https://github.com/seifhassine/REasy/tree/d0618418a05c03bb94f766570e4a5d73adf67c2a/resources/data). Every pair differs after JSON parsing. The older tables remain in place. The comparison uses explicit revisions and has no automatic fallback.

| Table | Difference and compatibility limit |
| --- | --- |
| `motion.versions` | Adds CLIP mappings including 492 → 43 and 23 helper definitions for 492. The mapping agrees with the observed headers. Helpers remain candidates for future posing. |
| `motion.layouts` | Changes sequence IDs from u32 to i32 for mot458 and mot65. Only the mot458 family row used by 492 was checked here. |
| `clip.layouts` | The mot43 node at +16 changes from u32 unique ID to c16 name. Extra record indexes change signedness and the span becomes signed. Keep both interpretations available pending field checks. |
| `skeletons.roles` | Adds bind-relative and reach rules. A role match cannot prove joint identity. |
| `rtex.layouts` | Adds game associations including RE3 → 4 and RE3RT → 5. The version layouts agree. No GPU allocation follows from a version match. |

The [expanded comparison](ENGINE_COMPONENTS.md#offline-metadata) confirms 257 identical files, six formatting-only differences and 16 differences after JSON parsing. All 16 pairs are now available offline.

## Shader and physics probes

Use [check_rt_layouts.py](../../tools/check_rt_layouts.py) on one local input at a time. The tool checks the observed subsets with a 32 MiB input limit. It prints counts and never loads a shader, runs physics or selects a game profile. [Generated records](../../tests/tools/test_rt_layouts.py) check aliases, lengths, entry points, truncation and invalid counts.

```sh
python tools/check_rt_layouts.py mmtr.2109101635 sample.mmtr.2109101635
python tools/check_rt_layouts.py chain.46 sample.chain.46
python tools/check_rt_layouts.py jcns.19 sample.jcns.19
```

- **MMTR.2109101635**. Each of two samples has five targets with 692 rows apiece at stride 264. From each row pair seven pointers at +8 with seven lengths at +184. Across 3,460 rows per file, each file has 613 distinct contiguous ranges through EOF. Targets 0–3 reference 455 DXBC containers in total. Target 4 references 141 wrapped SPIR-V 1.0 modules and 17 signature ranges. Check module byte counts, instruction boundaries, slot-to-execution-model agreement and the trailing entry point against OpEntryPoint. Signature contents remain opaque. A separate content comparison found 461 common payload hashes. The [REasy profile](../../third_party/references/asset_formats/file_handlers/sdf/profiles/re_engine_profiles.py#L301-L311) also selects target 4 for this version. Its aliases cover multiple games. Keep the existing four-target native reader separate.
- **CHAIN.46**. Two samples had 16 and seven groups with 32 and 21 nodes respectively. Group rows use 88 bytes and nodes use 80. The next group's name follows the preceding node range. All 23 terminal names matched the corresponding meshes in a separate comparison.
- **JCNS.19**. Four samples have one type 15 table each. The 72-byte output rows total 355 (180, 145, 18 and 12). Output names at pointers at +16 matched 32 and 26 distinct joints on the corresponding meshes for the first two files. No target composition or constraint solving was tested.

### Native master material checks

The [native directory command](../development/RE3_RT_MODELS.md#inspect-a-master-material) was checked against both original MMTR.2109101635 files. A separate little-endian walk compared every program name, slot reference, range, DXBC chunk count, SPIR-V stage, entry name, instruction count, resource name and stored resource hash. The existing [offline probe](../../tools/check_rt_layouts.py) agreed on the range counts.

| File bytes | Payload references | Distinct ranges | Distinct resource tables | Table references | Referenced resource entries | SPIR-V instructions |
|---:|---:|---:|---:|---:|---:|---:|
| 7,152,012 | 9,390 | 613 | 138 | 9,742 | 39,068 | 64,231 |
| 7,629,251 | 9,390 | 613 | 160 | 9,796 | 46,696 | 69,948 |

Each file had 692 program indices across five targets. Nine resource tables per file each appeared in both the shader-resource and optional-resource slots. Counts of references include these repeated uses. The [REasy layout](../../third_party/references/asset_formats/file_handlers/sdf/profiles/re_engine_profiles.py#L23-L49) gives the offsets and strides. Its [resource reader](../../third_party/references/asset_formats/file_handlers/sdf/sdf_file.py#L1625-L1654) informed the named metadata checks. Neither is required at runtime.

The generated CLI tests include cross-target name changes, alias conflicts, metadata bounds, DXBC chunk errors and SPIR-V entry mismatches. Local ASan and UBSan runs on the generated file, every shorter prefix and every single-bit change covered 25,462 inputs without diagnostics. The signature bytes and unparsed metadata can change without failing these checks.

## Reference selection

The [manifest](../../third_party/references/manifest.json) pins Git blobs and the [source map](animation_shader_sources.json) records SHA-256, imports and omitted upstream paths. The 15 selected [REasy files](../../third_party/references/asset_formats/file_handlers) use the existing [MIT notice](../../resources/metadata/LICENSE.txt). Checks covered the pinned upstream tree, exact blob matches across the baseline including renamed paths, parsed source comparisons where possible and transitive local imports. No new Python package is installed or executed by the engine.

| Group | Reason for inclusion |
| --- | --- |
| `mesh/blender/{skeleton_roles,mapping}` | Compare role selection and joint mapping independently of native binding |
| `sdf/profiles/{__init__,base,enum_tables,re_engine_profiles}` | Identify target counts, aliases, version-specific stage and enum conventions |
| `sdf/{spirv,spirv_ir,spirv_contract,spirv_execution,shader_stage_execution}` | Compare reflection, instructions, interfaces and execution metadata |
| `sdf/{com,hlsl}`, `utils/{app_paths,enum_manager}` | Trace supporting declarations and data lookup used by these modules |

These are offline reading references. Their import graph reaches NumPy, shader graph code and tool acquisition. Graph execution requires fastgraph and Qt, while SPIR-V implementation and tooling reach compiler, validation and download paths. Keep those, the editor package entry points and external grammars outside the selection. Static imports are an audit aid and cannot establish that the copied modules can run alone.

## Independent source comparisons

- [REAssetExplorer readers](https://github.com/DaniGP17/REAssetExplorer/tree/fe25e0f3ae18bf3b9f53238e0132a45203c4f5f3/Core/src/Assets/Readers) (MIT). MotReader and MotlistReader corroborate the newer headers, axis cases and 72-byte list rows. MotReader can read eight unpack floats up to file end. That bound is too broad for the 12-byte controls. SdfReader uses 0x108-byte entries but selects DXIL variant 1. MeshReader associates an internal version seen here with RE7 RT, so it cannot identify the game alone. MdfReader and TexReader support material and mip comparisons. SceneReader relies on RSZ names and PrefabReader skips a v17 reference table. EfxReader, McolReader and WwiseReader offer item, BVH and bank comparisons for other profiles. None establishes full RE3 RT coverage.
- [SkeletalAnimator and FsmMotions](https://github.com/DaniGP17/REAssetExplorer/tree/fe25e0f3ae18bf3b9f53238e0132a45203c4f5f3/Explorer/src) compare hashed channels, parent traversal, bind transforms and selection of populated clips. The [D3D12 viewer](https://github.com/DaniGP17/REAssetExplorer/tree/fe25e0f3ae18bf3b9f53238e0132a45203c4f5f3/Renderer/src) has device, frame and pipeline dependencies. Keep it external pending backend selection.
- [RE2UE format readers](https://github.com/AtomAntzzz/RE2UE/tree/ab3d5c3d4dc9c896113f1ed3198e19bbec0a0be3/Source/RE2UEEditor/Private/Formats) treat the three vector encodings as four-byte keys with three coefficients. Rig binding checks hierarchy and cycles. Tree reading and animation building depend on Unreal. No root license was identified. [RevilLib](https://github.com/PredatorCZ/RevilLib/tree/e17f9718ea571f040a7e1f331c28a4d45a6066b5/src/reng) offers GPL motion_458 and codec comparisons. Both remain external.
- [MMTR Workbench](https://github.com/Monkeysama/MMTR-Workbench/tree/516a7822e715bfe607ae0b663642ea105afce3fd) (MIT) covers DXBC, addresses, texture mapping and material layout validation. Its DXBC checks cannot validate the wrapped fifth target. [REE Content Exporter](https://github.com/gvm1229/REE-Content-Exporter/tree/4e7142ef9424c58519e523cd4fa8fc94502e3f8e) documents quaternion continuity and records a patched editor bridge and a different REE-Lib revision. Neither project was vendored.
