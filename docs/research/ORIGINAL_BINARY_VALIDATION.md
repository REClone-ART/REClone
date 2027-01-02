# Original validation boundaries

Original-file work is limited to supplied Steam extracts of RE2, RE3 and Resident Evil Resistance. All other games use pinned reference layouts and generated inputs. Missing originals leave the evidence level open and do not block reference-based implementation.

The initial private review checked 121 files with 115 distinct SHA-256 values. A follow-up added eight files with eight new hashes, bringing the two sets to 129 files and 123 distinct hashes. Directory labels and RT identifiers do not establish an exact build. Keep raw samples, private paths, hashes and download URLs outside the repository. The private manifest keeps paths, SHA-256, sizes and available Dropbox revisions.

| Family | Scope of current evidence |
|---|---|
| MESH.2109108288 | 6 single-LOD skinned reads. A second table walk compared every XYZ byte for 230,328 vertices and all 873,369 unpadded indices. 4 further headers passed and the skinned reader rejected their flags. |
| MDF2.21 | 17 native reads. Independent counts matched 118 rows, 1,759 texture references and 4,573 properties. No nonempty GPBF claim. |
| TEX.34 | 16 exact copies and bounded edits, 114 independent pixel checks. Streaming pairs remain separate. |
| MMTR.2109101635 | 3 native directory reads. Python confirmed the target and row structure. No execution. |
| JCNS.19 | 355 of 355 valid name pointers at stride 72 versus 41 at 64. Two corresponding skeletons resolved 26/26 and 32/32 distinct joint names. Four byte-identical writes used the REasy reference. |
| CHAIN.46 | 68 of 71 passed the strict offline probe. One empty directory and two 6,240-byte gaps require further work. A separate bounded walk counted 574 group rows and 1,999 node rows. |

Keep 36 independently attributable RE2 RT samples pending. The requested set comprises 9 meshes, 9 matching material documents, 15 textures including 3 resident/streaming pairs and 3 master materials. A mixed RT folder cannot authorize profile sharing.

## RE3 RT material property edits

On 26 December 2026 the private comparison used a local RE3 Steam installation identified by app 952060 and build 24468913. The full relative paths matched the pinned [RE3 RT list](../../resources/metadata/ekey.json). Of 2,652 unique material paths, four shared entries were excluded because the metadata words disagreed across two shared compressed spans. No PAK validation rules changed. The 2,648 included paths comprise 2,639 base entries and nine additional DLC entries. Eighteen DLC duplicates matched the base bytes and were counted once. The three patch archives supplied no matching replacements. The source checks covered five archive hashes.

| Independent table walk and native read | Count |
|---|---:|
| Material paths / distinct contents | 2,648 / 2,410 |
| Rows / textureless rows | 9,508 / 35 |
| TEX.34 / RTEX.5 references | 59,268 / 308 |
| Scalar / four-component properties | 112,627 / 20,635 |
| Binary32 components | 195,167 |
| Files with first block at 2 modulo 4 | 1,311 |

The independent reader located each word and checked names, row indices, stored name hashes, shader types, flags, master paths, texture slots and component bits against the native reader. For **each of the 195,167 components**, writing its current value yielded the original bytes. Changing the value matched a separate four-byte substitution, reopening recovered the requested bits and restoring the prior bits reproduced the entire original. This included 92,583 edits at packed addresses. Three single-row documents had no properties. They opened for inspection and rejected edits. All 2,648 input hashes remained unchanged.

All 17 mixed-folder material digests also appeared in this Steam set. Their 8,107 components are a repeated comparison. A further 1,012 Steam paths appear in the RE2 RT catalog as well. A matching path does not establish a separate RE2 RT original. Counts of two and three components have generated evidence only.

The CLI checks covered the 17 mixed controls and 32 more distinct Steam payloads, excluding mixed digests. The 49 no-ops, 49 scalar edits and 49 interior vector edits produced exactly the expected bytes. Invalid material, property and component selections left no output in 147 cases, as did attempts on the three propertyless paths. The 199 material reports included 6,851 dependency dictionary checks.

| Mesh binding exercise | Accepted pairs | Reordered pairs | Slots edited, rebound and restored | Displaced slots |
|---|---:|---:|---:|---:|
| RE3 Steam, exact path stems and material names | 18 | 12 | 118 | 92 |
| Mixed controls, exact material names | 12 | 8 | 109 | 88 |

Five pairs occurred in both exercises. In the mixed set, six supported meshes crossed with 17 material documents produced 12 matches and 90 rejections. Of those rejections, 82 had different counts and eight had different names. One supported mesh remained unpaired. Four additional meshes were outside the supported layout. These checks cover binary storage and binding, without testing rendering or game execution.

## File-order material reports

The [layout report](../development/CLI.md#inspect-material-layouts) was compared with an independent little-endian table walk for each RE3 RT input. The comparison covered physical row and descriptor order, offsets, UTF-16 strings, both stored descriptor hashes, shader and flag words, resolved keys, exact list membership and every component bit pattern. Repeating the comparison with the installed Windows Release executable produced the same totals. All input hashes were unchanged.

| RE3 RT set | Paths | Distinct contents | Rows | Texture bindings | Properties | Components | Exact dictionary checks |
|---|---:|---:|---:|---:|---:|---:|---:|
| Steam build 24468913 | 2,648 | 2,410 | 9,508 | 59,576 | 133,262 | 195,167 | 32,468 |
| Separate loose controls, build unverified | 4 | 2 | 10 | 130 | 500 | 602 | 40 |

The Steam row repeats the [edit corpus](#re3-rt-material-property-edits). Its bindings include 59,268 TEX and 308 RTEX references. The loose files correspond to the four excluded names. They passed 602 exact no-op, change, reopen and restore cycles, including 50 edits at packed addresses. These loose copies provide no evidence that the conflicting archive entries can be read safely. Keep both sets separate.

None of the 17 mixed-folder materials establishes independent RE2 RT provenance. Keep the 36 requested RE2 RT samples pending. The RE2 RT, RE7 RT, RE8 and MH Rise Sunbreak [inspection profiles](MDF2_LAYOUT_REGISTRY.md#material-inspection) have generated payload tests only. No game execution was tested.

## GPBF evidence boundary

The [packed pair inspection](MDF2_LAYOUT_REGISTRY.md#gpbf-inspection) change was checked against the same two RE3 RT sets above. All 9,508 Steam rows and all 10 loose rows had two zero counts. The independent layout comparison and all 195,167 Steam and 602 loose component cycles reproduced the prior results. These are regression checks on the existing corpus. No independently attributable RE2 RT materials or nonempty original GPBF records were available.

Separately, a generated comparison across the five profiles matched 136 layout reports with 1,723 materials and 1,528 GPBF pairs. It covered every nonempty distribution of pairs over one through four rows, 255 rows with one pair each and a document at the 8,192-descriptor limit. Both readers rejected a generated 8,193-descriptor input. Keep these checks separate from the original-file totals.

## Legacy texture array pairs

The [legacy pair inspector](TEX_LAYOUT_REGISTRY.md#legacy-array-pairs) was compared with an independent little-endian table walk over four original BC7 UNORM pairs. Each folder supplied one 32-image pair with three resident mips and one 64-image pair with five. Each companion had two additional mips per image.

| Extraction folder | Suffix | Pairs | Shared image levels | Shared bytes |
|---|---|---:|---:|---:|
| RE2 legacy | TEX.10 | 2 | 416 | 1,439,744 |
| Resistance | TEX.190820018 | 2 | 416 | 1,439,744 |

All 832 shared levels matched in dimensions, pitch, extent, offsets and encoded bytes. The CLI summary and detailed rows matched the independent calculation. Input hashes were unchanged. Folder attribution does not establish an exact build or an independent RE3 legacy original result.

At the BC7 milestone, three nine-image BC4 pairs with three extra levels and two TEX.34 BC7 array pairs with unequal shared payloads were rejected. A later check of the newly supplied RE3 legacy main extraction also matched one 64-image BC7 pair across 320 shared levels and 1,396,736 bytes. Its file contents matched the Resistance pair. Both differing RT BC7 pairs remain rejected.

## Nine-image BC4 array pairs

The [read-only inspector](TEX_LAYOUT_REGISTRY.md#nine-image-bc4-pairs) was compared with an independent little-endian table walk. Each resident file had nine 64×64 images with four mips. The corresponding 512×512 images had seven mips, three before the shared chain. All files used DXGI 80, depth 1, marker 0 and swizzle `0xffffffff`.

| Steam extraction | TEX suffix | Resident / companion flags | Leading levels | Matching shared levels | Shared bytes |
|---|---:|---|---:|---:|---:|
| RE2 legacy | 10 | `0x001` / `0x000` | 27 | 36 | 24,480 |
| RE3 legacy | 190820018 | `0x181` / `0x180` | 27 | 36 | 24,480 |
| Resistance | 190820018 | `0x181` / `0x180` | 27 | 36 | 24,480 |
| RE3 RT | 34 | `0x201` / `0x200` | 27 | 36 | 24,480 |

The RE3 legacy and Resistance files are byte-identical. The four folder observations represent three distinct pairs. For each image the three leading levels occupied 131,072, 32,768 and 8,192 bytes. All 108 leading descriptors matched the calculated extents. Both CLI reports agreed with the independent walk, including all 144 shared rows, both offsets, pitch, size and 97,920 shared bytes. The same four pairs failed on the preceding BC7-only implementation. Converted files were excluded and input hashes remained unchanged. This validates inspection only. Exact builds and independent RE2 RT evidence remain open.

## Single-image RE3 texture pairs

An independent directory walk of supplied RE3 Steam extracts found ten single-image pairs with three extra leading mips. The resident and companion sizes were 256² and 2048² with 6 and 9 levels, or 512² and 4096² with 7 and 10 levels. All ended at 8². The [layout inspector](TEX_LAYOUT_REGISTRY.md#single-image-re3-pairs) and both CLI modes were checked against this walk. The preceding implementation rejected all ten.

| RE3 extraction | DXGI | Resident / companion flags | Accepted / checked | Matching / compared levels | Shared bytes compared |
|---|---:|---|---:|---:|---:|
| Legacy TEX.190820018 | 71 | `0x401` / `0x400` | 2/2 | 13/13 | 218,432 |
| Legacy TEX.190820018 | 98 | `0x581` / `0x580` | 1/1 | 6/6 | 87,360 |
| Legacy TEX.190820018 | 99 | `0x501` / `0x500` | 2/2 | 12/12 | 174,720 |
| RT TEX.34 | 71 | `0x481` / `0x480` | 2/2 | 13/13 | 218,432 |
| RT TEX.34 | 98 | `0x601` / `0x600` | 0/1 | 0/6 | 87,360 |
| RT TEX.34 | 99 | `0x581` / `0x580` | 2/2 | 12/12 | 174,720 |

Across the nine accepted pairs, all 56 shared rows agreed on both offsets, dimensions, pitch and size. The shared payloads matched over 873,664 bytes. The independent walk checked 30 leading descriptors across all ten pairs. The RT BC7 UNORM pair differed at every shared level and produced no success report. Its two chains differed at 84,545 of 87,360 decoded pixels. A matching RT BC7 UNORM pair is covered by generated tests only. No cause or runtime preference is established.

The files were read only. The comparison excluded converted inputs and rechecked source digests afterward. Exact builds and independent RE2 RT coverage remain open.

## RE3 chain comparison

The [read-only diagnostic](TEX_LAYOUT_REGISTRY.md#re3-chain-comparison) was checked on 13,417 same-extraction resident and companion pairs. Each was a listed RE3 Steam resource with one 2D image, DXGI 71, 98 or 99, a valid directory and one to three additional companion mips. The test excluded converted exports, arrays, volumes, other formats and zero-gap pairs. Counts are observations across archive layers. Exact game builds remain unverified.

| Profile | Extra mips | Pairs | All shared levels equal | Some differ | All differ | Shared levels |
|---|---:|---:|---:|---:|---:|---:|
| Legacy | 1 | 2,166 | 2,166 | 0 | 0 | 14,998 |
| Legacy | 2 | 4,515 | 4,515 | 0 | 0 | 28,964 |
| Legacy | 3 | 5 | 5 | 0 | 0 | 31 |
| RT | 1 | 2,159 | 1,323 | 21 | 815 | 14,830 |
| RT | 2 | 4,567 | 2,703 | 1 | 1,863 | 29,284 |
| RT | 3 | 5 | 4 | 0 | 1 | 31 |

The native results agreed with a separate little-endian directory walk for 22,519 leading and 88,138 shared levels, covering 5,234,231,104 shared bytes per side. Of 350,526,248 blocks, 73,625,940 differed. All 17,872 differing levels used RT BC7 UNORM. Independent Pillow 13.0.0 decoding and NumPy comparison of those levels agreed on changed pixels, component counts and maximum absolute deltas. There were 1,029,729,680 changed pixels over 5,608,419,968 shared pixels. Equal encoded levels needed no second decode.

Of the 2,687 RT BC7 UNORM pairs labeled `NormalRoughness`, 13 matched, three differed in some levels and 2,671 differed in all levels. The other 27 divergent pairs were labeled `Normal`. For the six-level control above, 5,454 of 5,460 blocks differed. R, G, B and A changed at 49,786, 49,826, 44,039 and 80,771 pixels respectively. The maximum absolute changes were 89, 101, 125 and 215.

A separate cross-build check required a unique native path per side, matching BC7 UNORM type and matching directory shapes after removing the version suffix. Of 2,545 comparable `NormalRoughness` paths, 1,872 had all streaming levels equal between builds and no equal resident levels. Other paths included differing streaming levels. These observations establish neither a cause nor a preferred chain.

The CLI agreed with the independent walk on 26 single-image controls, including all ten three-extra-mip pairs. Both strict command forms retained their earlier results for these and 11 array pairs. Original digests were checked again. The diagnostic performs no edits or rendering.

## RE3 RT BC7 array comparison

The [array diagnostic](TEX_LAYOUT_REGISTRY.md#re3-rt-bc7-array-comparison) was checked against two RE3 RT Steam TEX.34 pairs from the earlier survey. Both used DXGI 98, resident flags `0x601` and companion flags `0x600`. Stored type 12 maps to `NormalRoughness`. Each companion image has two leading mips. Counts below cover only the shared levels.

| Images | Resident to companion | Mips per image | Different levels | Changed BC7 blocks | Changed logical pixels |
|---:|---|---|---:|---:|---:|
| 32 | 8 x 8 to 32 x 32 | 1 to 3 | 32/32 | 128/128 | 2,039/2,048 |
| 64 | 128 x 128 to 512 x 512 | 5 to 7 | 320/320 | 74,750/87,296 | 957,341/1,396,736 |

A separate little-endian directory walk and Pillow 13.0.0 / NumPy 2.3.5 comparison agreed with all 896 descriptors, 352 shared-level comparisons and 96 image summaries. The 192 leading levels occupied 21,012,480 bytes. Each side contributed 1,398,784 shared bytes. Across both pairs, 74,878 of 87,424 blocks and 959,380 of 1,398,784 logical pixels differed. R, G, B and A changed at 498,153, 494,873, 404,347 and 804,220 pixels respectively. The largest absolute changes were 46, 51, 25 and 117.

All four input digests matched before and after the checks. The two strict pair forms and single-image comparison retained their previous rejections. Equal arrays and differently encoded blocks that produce identical pixels are covered by generated tests. These measurements do not identify the exact game build, cause of the differences or runtime chain preference.

## RE3 RT mip overlap

Among 7,324 listed RE3 RT texture pairs, 299 had equal mip counts. The new command rejected the 295 pairs with identical dimensions and one mip per file, including one with a platform tag after the suffix. The other four had twice the width and height in the companion. All four were single-image TEX.34 BC7 UNORM pairs with flags `0x601` and `0x600` and type `NormalRoughness`.

A separate little-endian directory walk matched rows by logical dimensions. In every case resident mip `i` matched companion mip `i + 1` in dimensions, pitch and size. The [diagnostic](TEX_LAYOUT_REGISTRY.md#re3-rt-mip-overlap) agreed with all 32 descriptors, all 12 shared-level reports and independent decoding with Pillow 13.0.0 and NumPy 2.3.5. Every shared level differed in both encoded blocks and decoded pixels.

| Resident to companion | Mips per file | Shared levels | Resident tail | Changed BC7 blocks | Changed logical pixels |
|---|---:|---:|---|---:|---:|
| 512 × 512 to 1024 × 1024 | 2 | 1 | 256 × 256 | 16,215/16,384 | 240,144/262,144 |
| 512 × 512 to 1024 × 1024 | 4 | 3 | 64 × 64 | 21,453/21,504 | 336,104/344,064 |
| 1024 × 1024 to 2048 × 2048 | 2 | 1 | 512 × 512 | 65,008/65,536 | 966,640/1,048,576 |
| 1024 × 1024 to 2048 × 2048 | 8 | 7 | 8 × 8 | 87,094/87,376 | 1,357,927/1,398,016 |

The four unmatched companion levels occupied 10,485,760 bytes and the four resident tails occupied 331,840 bytes. Excluding them, 189,770 of 190,800 blocks and 2,900,815 of 3,052,800 pixels changed. The previous strict pair commands, full-chain comparison and array comparison continued to reject all four pairs.

Each RT path occurred once in the supplied Steam extraction, which had no archive-layer labels. Each corresponding legacy path occurred once in the labeled base extraction after accounting for the version suffix. The legacy resident chains had one fewer mip and matched all 12 shared legacy payloads. Across builds, 12 of 16 companion payloads matched. All four differences were in the four-mip pair. None of the 12 comparable resident payloads matched across builds. Digests for all 16 files matched before and after the checks. Converted exports were excluded. The RT archive layers, exact build, cause of the differences and runtime precedence remain unknown.

## Texture operations

The current exercise reuses the 16 mixed RT files and adds 20 files from an RE3 legacy extraction. The table counts this exercise only. Keep earlier historical studies separate. All source hashes were rechecked after the temporary outputs were removed.

| Input | Files | BC1 mips | BC4 mips | BC7 mips | Pixels |
|---|---:|---:|---:|---:|---:|
| TEX.190820018, RE3 legacy folder | 20 | 33 | 14 | 86 | 20,871,424 |
| TEX.34, mixed folder | 16 | 34 | 0 | 80 | 20,228,352 |
| Total | 36 | 67 | 14 | 166 | 41,099,776 |

All 247 mip descriptors, dimensions and decoded pixel digests matched an independent comparison. BC4 and BC7 used Pillow 13.0.0. BC1 used rational RGB565 interpolation rounded once to the nearest byte. The additional Pillow BC1 comparison differed by up to one RGB unit on the 0–255 scale with identical alpha.

For each file, reparse a byte-identical copy, replace one block in a complete level, reject a short replacement without leaving output, and create a fresh single-mip file from its encoded top level. All 36 passed every operation. A separate little-endian packing verified the new bytes. The exercise proves neither in-game loading nor new block compression.

An RE3 material check found 365 TEX references across 19 materials and 43 distinct keys. Nine input filenames matched a final component, but no complete relative path matched. Keep the references unresolved. Never bind based on a filename alone.

## Legacy RE3 layout

Four privately supplied MESH.1902042334 and MDF2.13 pairs exercised the RE3 legacy profile. Three pairs came from a folder labelled RE3 legacy. One static pair came from a mixed folder and contributes only layout evidence. All four MESH files stored internal version 386270720. All eight inputs were rejected under the DMC5 suffix checks. The evidence applies only to the layouts exercised.

| Input | Independent comparison with the native result |
|---|---|
| Three static meshes | Compared XYZ bytes, packed normal and tangent lanes, expanded half-precision UVs and 23,286 unpadded indices across 11,003 vertices and 10 draws. |
| One skinned mesh | The static reader rejected flags 3. The skeleton reader matched 65,059 vertices, two UV planes, 283,416 indices, 176 bones, 119 palette entries, 528 matrices and all eight index and weight lanes per vertex. One vertex had seven active influences. |
| Four material files | Checked 23 names and master paths, 1,047 properties with 1,854 float values, and 392 texture bindings including RTEX.4 references. No texture payload or shader execution was tested by these bindings. |

The geometry comparison used a separate little-endian table walk. Position and packed lane bytes, expanded UVs and local index words were compared in memory. Active skin weights summed to 255 at each vertex. Exact build attribution, internal version 21011200, Resistance and original DMC5 data remain unverified.

## RE3 legacy parameter edits

The initial checkpoint below is a separate comparison. Do not add its counts to the expanded study.

After generated checks passed, three RE3 legacy-labelled MDF2.13 files from the earlier four-pair comparison were eligible for editing. The mixed-folder file was excluded. An independent little-endian table walk verified 21 materials, 382 texture bindings, 1,031 properties and 1,832 finite components. It identified 112 bytes of value-block padding.

For each file, check a no-op, change one scalar, then change component 2 of a four-component property in a separate copy. All nine outputs matched the independently expected bytes and reopened. Only the selected four bytes could change. Two edits targeted a property name reused in a different material. All nine invalid material, property or component selections failed without output. All three original hashes were unchanged. This establishes an offline edit for these inputs only. Resistance, in-game execution and new-document creation remain unverified.

## Legacy material property edits

A separate run checked 13 distinct supplied documents. The RE3 set excludes the mixed-folder control. The counts apply to this run only. The game labels come from the supplied extracts. Exact builds and in-game acceptance are unverified.

| Profile | Files | Materials | Texture bindings | Properties | Float components | Value padding in bytes | First value base at 2 mod 4 |
|---|---:|---:|---:|---:|---:|---:|---:|
| RE2 legacy MDF2.10 | 5 | 32 | 346 | 892 | 1,111 | 116 | 4 |
| RE3 legacy MDF2.13 | 8 | 88 | 1,499 | 3,979 | 7,072 | 448 | 2 |
| Total | 13 | 120 | 1,845 | 4,871 | 8,183 | 564 | 6 |

An independent little-endian walk checked material order, names, normalized master and texture references, property values and component offsets. For every component, the native editor reproduced the original on a no-op, changed only the requested four-byte word to the expected bits, then restored the exact original bytes. Six documents needed alignment relative to the value region following the UTF-16LE strings.

The CLI produced three independently verified outputs per file, each from the original. One kept a scalar unchanged, one replaced it, and one edited component 2 of a four-component property. All 39 outputs matched in full and reopened. All 39 invalid material, property and component selections left no output. Original hashes were unchanged. Game bytes and identifiers remain private. These checks cover [existing property edits](MDF2_LAYOUT_REGISTRY.md#legacy-property-edits) only. [New MDF2.10 files](#re2-legacy-mdf210-creation) have a separate comparison.

## RE2 legacy MDF2.10 layout reports

The supplied Steam extraction contained **2,789 of 2,808** MDF2.10 paths in the [pinned RE2 legacy list](../../resources/metadata/ekey.json), representing 2,532 distinct byte sequences. The main layer contributed 2,726 paths. Three additional layers contained the same 63 further paths with identical contents across layers. This gives 2,915 physical copies. The other 19 listed paths and the exact Steam build remain unverified. Converted files, links and unlisted paths were excluded.

An independent little-endian walk checked every [layout report](MDF2_LAYOUT_REGISTRY.md#mdf210-layout-inspection) and the ordinary material fields. Ordinary reports were byte-identical to [PR 85](https://github.com/REClone-ART/REClone/commit/6db40902eab0fb7a65db79550ca51547ca22f99f). All dictionary checks matched the pinned list. The totals below count each normalized key once per input for that check. Membership alone does not establish that a texture is available to load.

| Observation | One copy per resource path | All physical copies |
|---|---:|---:|
| Matching layout and ordinary reports | 2,789 | 2,915 |
| Material rows | 9,413 | 9,711 |
| Texture descriptors, including RTEX | 80,759 | 83,503 |
| Properties | 273,673 | 281,939 |
| Binary32 components | 333,979 | 344,297 |
| Dictionary results | 41,116 | 42,948 |
| First value block at 0 / 2 modulo 4 | 1,312 / 1,477 | 1,358 / 1,557 |
| Bytes reproduced in memory | 36,093,930 | 37,199,962 |

Across all copies the independent byte comparison used the observed packing of the reports. The string pool occupied 26,321,802 bytes with 182,530 referenced positions and 285,837 extra copies. Pointers selected the first copy. The component words occupied 1,377,188 bytes, with another 62,220 bytes of zero fill. No reconstructed material was saved.

A separate [edit regression](MDF2_LAYOUT_REGISTRY.md#legacy-property-edits) used one copy per path. All 2,789 no-op writes matched byte for byte. One selected component per material gave 9,413 exact four-byte edits, semantic and layout reopens, and byte-exact restores. The original hashes stayed unchanged.

The largest observed relative offset was 284 bytes. Wider relative offsets, two- and three-component properties and shared value spans rely on generated controls. No propertyless rows were observed. The [creation check](#re2-legacy-mdf210-creation) below uses these observations. In-game behavior remains open.

## RE2 legacy MDF2.10 creation

A separate little-endian decoder read the same [listed original files](#re2-legacy-mdf210-layout-reports). For each input it supplied the [native creator](MDF2_LAYOUT_REGISTRY.md#mdf210-creation) only with ordered names, unversioned paths, shader and flag words, texture bindings and property component bits. No original hash, offset, padding or byte buffer was passed to the creator. Every staged result reopened and matched its source byte for byte. All original input digests matched before and after the checks.

| Observation | One copy per path | All physical copies |
|---|---:|---:|
| Identical new files | 2,789 | 2,915 |
| Bytes compared | 36,093,930 | 37,199,962 |
| Material names | 9,413 | 9,711 |
| Texture slots | 80,759 | 83,503 |
| Properties | 273,673 | 281,939 |
| Component words | 333,979 | 344,297 |
| Extra physical string copies | 280,313 | 285,837 |
| Zero fill bytes | 60,644 | 62,220 |
| First value block at 2 mod 4 | 1,477 | 1,557 |

A separate calculation reproduced all material hashes and both descriptor hashes for every physical copy. Each value block length was its component byte count rounded up to 16. The exact matches apply to this packing in the supplied extraction. DMC5, two- and three-component properties and negative zero have generated evidence only. Arbitrary file reconstruction, shader execution and in-game acceptance remain unverified.

## RE3 legacy MDF2.13 layout reports

The [layout inspector](MDF2_LAYOUT_REGISTRY.md#re3-legacy-layout-inspection) matched an independent little-endian decoder on the same 2,590 listed paths (2,351 distinct byte sequences) used for the [propertyless comparison](#propertyless-re3-legacy-materials). The supplied Steam extraction contained 2,590 of the [pinned RE3 list](../../resources/metadata/ekey.json)'s 2,651 MDF2.13 paths. The other 61 remain unverified. Converted files were excluded.

The decoder followed the raw offsets and compared each ordered descriptor, string, stored hash, shader word, flag word, value range and component bit pattern. The ordinary reports stayed byte-identical to [merged PR 84](https://github.com/REClone-ART/REClone/commit/4d45953f395c7f7eddb76933db91b444622361e6). Original hashes stayed unchanged.

| Observation | Result |
|---|---:|
| Material rows, including three without properties | 9,278 |
| Texture descriptors | 56,179 TEX and 257 RTEX |
| Properties | 105,805 scalars and 19,146 four-component vectors |
| Component bit patterns | 182,389 |
| Dictionary results | 31,624 |
| First value block at 0 / 2 modulo 4 | 1,294 / 1,296 files |

An independent in-memory check reproduced all **19,839,260 bytes** from the reports and the packing rules observed in this collection. The pool contained 13,629,396 bytes. It stored name and master pairs for all materials, then slot and path pairs for all textures, then property names, each group in file order. Pointers selected the first copy. There were 100,791 referenced positions and 155,588 additional copies. The [REasy pool writer](../../third_party/references/asset_formats/utils/binary_handler.py#L243-L257) also retains duplicate copies. Each value block contained the property words in order followed by enough zero bytes to round its length to 16. The 729,556 component bytes had 40,300 padding bytes in total.

These are observations about the supplied files. The check used no native document writer and saved no reconstructed material. Generated tests also cover unsorted value offsets, aliases, two- and three-component properties and nonzero padding. See the separate [creation comparison](#re3-legacy-mdf213-creation) for the later writer. Exact builds and in-game behavior remain unverified.

## RE3 legacy MDF2.13 creation

The [earlier layout survey](#re3-legacy-mdf213-layout-reports) covered 2,590 main archive paths. The current supplied Steam extraction adds 27 DLC copies. Eighteen matched main archive paths and bytes, and nine added paths. Across all layers, 2,617 physical copies represent 2,599 of 2,651 [listed paths](../../resources/metadata/ekey.json) and 2,360 distinct byte sequences. The remaining 52 paths were unavailable. Converted assets were excluded.

An independent little-endian decoder supplied [the creator](MDF2_LAYOUT_REGISTRY.md#mdf213-creation) with ordered names, unversioned paths, shader and flag words, texture bindings and property component bits. It supplied no file buffer, offsets, hashes, lock fields or padding. Every new file matched its original byte for byte. A separate [layout report](../development/CLI.md#inspect-an-re3-legacy-material-layout) on each output agreed with the independent decoder. All input SHA-256 values matched the earlier inventories and the final reread.

| Observation | One copy per path | All physical copies |
|---|---:|---:|
| Exact creations and layout checks | 2,599 | 2,617 |
| Bytes compared | 20,393,292 | 21,143,280 |
| Material rows | 9,369 | 9,498 |
| Texture descriptors | 57,965 | 60,048 |
| Property descriptors | 128,940 | 134,484 |
| Component words | 189,504 | 199,359 |
| Extra physical string copies | 161,448 | 169,515 |
| Zero fill bytes | 40,768 | 41,380 |
| First value block at 2 mod 4 | 1,300 | 1,308 |

The physical copies contained 59,689 TEX and 359 RTEX slots, 112,859 scalar and 21,625 four-component properties. All texture extension bytes and property count upper halves were zero. Thirty-six textureless rows contained properties. The [three standalone rows with neither table](#propertyless-re3-legacy-materials) matched all 698 bytes, including one file ending at 2 mod 4.

Two- and three-component properties, negative zero and identical text at separate propertyless string positions have generated controls. These comparisons establish this packing only. Arbitrary reconstruction, exact build attribution and in-game acceptance remain unverified.

## Propertyless RE3 legacy materials

[Merged PR 83](https://github.com/REClone-ART/REClone/commit/fc2b34aad573c8755eca89ff1718ef8778da808c) rejected three RE3 legacy MDF2.13 files with zero properties, textures and value bytes. These three paths represent two distinct byte sequences. Each has one nonempty name and a valid master path. Both empty directory pointers and the name point to byte 80. The two terminated strings fill the remainder of the file, with the value pointer at EOF. All three now pass [standalone inspection](MDF2_LAYOUT_REGISTRY.md#propertyless-re3-legacy-materials). Attempts to edit them still leave no output.

The comparison used 2,590 RE3 legacy paths from the supplied Steam extraction, representing 2,351 distinct byte sequences. All matched the [pinned path list](../../resources/metadata/ekey.json). An independent little-endian walk matched all CLI reports, including 9,278 rows, 56,436 texture bindings, 124,951 properties and 182,389 binary32 component patterns. It also checked 31,624 dictionary results across reports. All 2,587 reports already available on PR 83 stayed byte-identical.

The native regression included the same RE3 legacy set and 2,726 RE2 legacy files. It compared file order, raw name hashes, shader types, flags, normalized references and component bits. It verified a byte-identical no-op per editable file and one selected component edit, reopen and exact restoration per editable row.

| Profile | Files read | No-op copies | Edits restored | Components checked |
|---|---:|---:|---:|---:|
| RE2 legacy .10 | 2,726 | 2,726 | 9,264 | 328,820 |
| RE3 legacy .13 | 2,590 | 2,587 | 9,275 | 182,389 |

All 5,316 source hashes stayed unchanged. The separate [8,371-file read comparison](#resistance-mdf213-inspection) also passed again, including 2,790 Resistance reports identical to PR 83. The collections overlap. These checks exclude converted assets. The [later creator](#re3-legacy-mdf213-creation) reproduces these three files. Exact builds, mesh binding for the propertyless row and runtime behavior remain unverified.

## Resistance MDF2.13 inspection

The private comparison used 2,790 distinct MDF2.13 paths from the supplied Resistance Steam extraction, representing 2,380 distinct byte sequences. These paths matched 2,790 of the 4,085 MDF2.13 entries in the [pinned Resistance list](MDF2_PACKED_PROFILES.md#profile-matrix). The comparison excluded 65 unlisted Resistance materials and all converted assets. Exact game builds remain unverified.

An independent little-endian decoder checked `asset materials FILE --profile resistance --layout` against each file. All 8,978 rows matched, including name hashes, shader types, flags, table and string offsets, master paths, 50,553 texture bindings, 192,106 properties and 274,768 binary32 component patterns. It also checked both descriptor hashes, raw locks, original path spelling, normalized keys and 31,555 version candidates summed across reports. Dependency availability and rendering remain untested.

[PR 82](https://github.com/REClone-ART/REClone/commit/f8e23feb0cdf6e3f1d7e6bd46c631b5451769046) rejected 14 files with [explicit empty names](MDF2_LAYOUT_REGISTRY.md#resistance-material-names), covering 13 distinct byte sequences. Each had one material. Together these files contained 39 textures, 261 properties and 363 components. One had no texture bindings. All 14 now inspect successfully. The other 2,776 reports stayed byte-identical.

A separate native comparison checked row indices, names, texture slot names and component bits for the same 2,790 files plus 2,915 RE2 legacy, 27 RE3 legacy and 2,639 RE3 RT files. All 8,371 matched and retained their original hashes. The 27 RE3 legacy files exclude the three previously identified propertyless inputs. This run covered reading only. Resistance editing, creation, mesh binding and game execution remain open.

## DMC5 generated tests

Use generated static MESH.1808282334, MDF2.10 and TEX.11 inputs and the explicit DMC5 profile. The optional Ekey dictionary at d22c15314e84eecd31480acfe692092c48043ac0 contains 70,771 x64 paths. Of those, 5,065 end in .mesh.1808282334, 6,031 in .mdf2.10, 19,786 in .tex.11 and 800 in .mmtr.1808168797. This includes 8,440 streaming texture paths. The verified dictionary recognized TEX and MMTR references in a generated material. This establishes path membership only.

The [MDF2.10 tests](../../tests/cli/mdf10_edit.py) use identical generated material bytes under two explicit profiles and check the distinct TEX and MMTR references after editing. The [layout tests](../../tests/cli/mdf10_layout.py) compare the same descriptors, raw words and value bits under both profiles. The [static asset tests](../../tests/cli/dmc5_cli.py) exercise positions, packed planes, indices, material order and references, encoded levels and localized edits. Keep original comparisons, streaming, skinning, rendering and game execution unverified for this profile. Continue with new generated fixtures and pinned references.
