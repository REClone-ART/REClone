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

The CLI produced three independently verified outputs per file, each from the original. One kept a scalar unchanged, one replaced it, and one edited component 2 of a four-component property. All 39 outputs matched in full and reopened. All 39 invalid material, property and component selections left no output. Original hashes were unchanged. Game bytes and identifiers remain private. These checks cover [existing property edits](MDF2_LAYOUT_REGISTRY.md#legacy-property-edits) only. They leave document creation, Resistance and RT editing open.

## DMC5 generated tests

Use generated static MESH.1808282334, MDF2.10 and TEX.11 inputs and the explicit DMC5 profile. The optional Ekey dictionary at d22c15314e84eecd31480acfe692092c48043ac0 contains 70,771 x64 paths. Of those, 5,065 end in .mesh.1808282334, 6,031 in .mdf2.10, 19,786 in .tex.11 and 800 in .mmtr.1808168797. This includes 8,440 streaming texture paths. The verified dictionary recognized TEX and MMTR references in a generated material. This establishes path membership only.

The [MDF2.10 tests](../../tests/cli/mdf10_edit.py) use identical generated material bytes under two explicit profiles and check the distinct TEX and MMTR references after editing. The [static asset tests](../../tests/cli/dmc5_cli.py) exercise positions, packed planes, indices, material order and references, encoded levels and localized edits. Keep original comparisons, streaming, skinning, rendering and game execution unverified for this profile. Continue with new generated fixtures and pinned references.
