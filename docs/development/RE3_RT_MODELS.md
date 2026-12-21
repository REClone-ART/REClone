# Inspect RE3 RT character models

Use the [built CLI](../../README.md#requirements) and files from the same extraction. The examples use placeholder names. Commands are read-only. You can inspect the mesh or material file independently, then check whether the pair binds.

```sh
reclone metadata identify body.mesh.2109108288
reclone asset skeleton body.mesh.2109108288 --profile re3-rt --vertex 0
reclone asset materials body.mdf2.21 --profile re3-rt
reclone asset skeleton body.mesh.2109108288 --profile re3-rt --material body.mdf2.21 --vertex 0
```

Header candidates come from the format tables. RE2 RT shares the MESH suffix, and RE2 RT and RE7 RT share the MDF2 suffix. The explicit `re3-rt` profile selects RE3 RT resource names. The deeper checks below cover the [tested subset](../research/ASSET_VALIDATION.md#rt-skeletal-models-and-materials).

## Mesh and skinning

[`read_skinned_model`](../../include/reclone/render/legacy_skeleton.hpp) decodes both legacy suffixes and the RT subset. The existing `read_legacy_skinned_model` entry point still accepts only its original suffixes. The shared [stream reader](../../src/render/mesh_streams.hpp) uses a layout-specific draw stride. Offsets below are byte offsets.

| Structure | Legacy RE2 and RE3 | RE3 RT subset |
|---|---|---|
| Header | 136 bytes, revision 386270720 | 128 bytes, revision 21041600 |
| Main LOD header | 72 bytes, table pointer at +64 | 64 bytes, table pointer at +56 |
| Layout byte at LOD +3 | 1 | 0x12 |
| Draw | 16 bytes | 24 bytes, two zero streaming offsets at +16 and +20 |
| Buffer header | 48 bytes, sizes at +24 | 64 bytes, zero word at +24 spanning eight bytes, sizes at +32 |
| Weight bytes | Eight explicit values | Seven stored weights and a zero tail, final weight derived |

The RT reader accepts one main LOD, flags 3, 16-bit indices, inline geometry, two binary16 UV planes and no auxiliary or streaming sections. It checks ordered groups, local indices, source padding and the final aligned file extent. A `draw_ranges` entry uses a compact `first_index` after removal of draw padding. Add `base_vertex` to the local index to access a vertex. Draws reference `material_slot`. Positions must be inside the model box and sphere. The result also retains the palette boxes in source order. The CLI reports their count. Their coordinate-space interpretation remains open.

The [specific RE2/RE3 RT profile](../../third_party/references/asset_formats/file_handlers/mesh/profiles/re_rt_profile.py) and [REasy decoder](../../third_party/references/asset_formats/file_handlers/mesh/mesh_file.py#L827-L844) describe an implicit eighth influence. The eight joint indices select palette entries. Sum the first seven weight bytes, reject totals above 255 and compute the eighth as `255 - sum`. Require a zero storage tail for this subset. Validate every active joint, including the derived lane. `vertex.weights` reports effective units and `vertex.influences` reports normalized values with resolved bone indices. `nonzero_eighth_weights` counts vertices using a positive remainder.

The [skeleton reader](../../src/render/legacy_skeleton.cpp) verifies parent order, local-to-global composition and inverse bind consistency. `max_bind_error` measures the maximum absolute difference per coordinate after CPU skinning with the stored global matrices. It tests bind-pose reconstruction. Playback and posed tangent frames require additional evidence.

## Material binding

[`read_re3_rt_materials`](../../include/reclone/render/re2_static_model.hpp) accepts revision 1, zero header options, 80-byte rows, 32-byte texture descriptors and 24-byte property descriptors. Both GPBF counts must be zero. Their shared empty-table offset must match the end of the property descriptors and start of string storage. The reader accepts tightly packed table regions, zero texture extensions, terminated ASCII labels in UTF-16LE and one to four finite floats per property. It reports name hashes, shader types and flags as stored. It does not infer a shader's semantics from those values.

`asset materials` returns file order. With `asset skeleton --material`, material names must match exactly and uniquely, with no unused rows. The result is in mesh-slot order and `mdf_index` retains the original row. The [RE3 RT profile](../../resources/format_profiles/re3rt/file_extensions.json) supplies TEX.34, RTEX.5 and MMTR.2109101635 suffixes under `natives/stm/`. `listed` reports membership in the path dictionary. Referenced files are opened only when a texture root is supplied.

## Load textures from an STM directory

Pass the directory corresponding to `natives/stm` in the same extraction. Preserve relative directories, including the optional `streaming` subtree. The catalog searches by normalized virtual path. Files with the same basename elsewhere in the tree are ignored.

```sh
stm=/path/to/natives/stm
reclone asset materials body.mdf2.21 --profile re3-rt --stm "$stm"
reclone asset skeleton body.mesh.2109108288 --profile re3-rt --material body.mdf2.21 --stm "$stm"
```

Without `--stm`, both commands retain the previous reference-only output. With a mount, each material's `texture_bindings` maps its slot names to indices in `texture_resources`. Repeated paths share one entry, even across materials. Mesh inspection preserves mesh-slot order and the original `mdf_index`. The `listed` dictionary remains independent of local availability.

| Resource status | Interpretation |
| --- | --- |
| `resident` | Read the declared TEX.34 and use its mip chain. |
| `streaming` | Verify the corresponding file under `streaming/` against the resident document, then use its higher-resolution chain. `streaming_key` and `shared_levels` identify the comparison. |
| `descriptor` | Read the 64-byte RTEX.5 allocation fields using the [bundled layout](../../resources/metadata/rtex/layouts.json). No pixels are present and no GPU texture is allocated. |
| `missing` | Preserve the slot and report the absent key once in `missing_textures`. This allows partial extractions to be inspected. |

The [native loader](../../include/reclone/render/re3_rt_material_textures.hpp) keeps the selected encoded levels. The CLI reports a decoded SHA-256 for image 0, mip 0, slice 0 of each selected texture, using the same conversion as `tex inspect`. Use [TEX commands](RE2_TEXTURES.md#tex34-arrays-and-companions) for other slices. The mount accepts up to 128 MiB of unique input files per invocation, counting both sides of each pair. The CLI allows 256 MiB of decoded first planes in total.

A streaming companion requires its resident file. An ambiguous key, malformed input or inconsistent pair fails the operation. The reader does not guess alternate extensions, substitute a different material or execute the MMTR shader. See the [original mount comparison](../research/ASSET_VALIDATION.md#rt-material-texture-coverage).

## Inspect RT motion directories

```sh
reclone asset directory moves.motlist.524 --profile re3-rt
reclone asset directory action.mot.492 --profile re3-rt --mesh body.mesh.2109108288
```

For a list, read `slots` in file order. Each slot carries the motion number, offset and kind. Only a motion slot has a zero-based `motion_index` into `motions`. Repeated offsets share one entry. Trees are identified by their MOTTree.13 header. Empty lists are valid. The base path is informational and is never opened.

The [C++ reader](../../include/reclone/resource/re3_rt_motion.hpp) bounds each object at the next distinct offset or the index table. It accepts the observed 72-byte [list rows](../../third_party/references/serialization/REE-Lib/RszFile/MotlistFile.cs) without overrides and printable ASCII names stored in UTF-16LE. The [motion header](../../third_party/references/serialization/REE-Lib/RszFile/MotFile.cs) leads to 12-byte bone clips and 20-byte track records. A clip can select several channels. The reader checks frame-index spans, value offsets and unpack table ranges. The directory command stops before sampling values or executing trees.

Each motion has a `sequences` array. The observed entries give a motion-relative `clip_offset`, `clip_version` 43 and ordered signed `track_ids`. An all-ones ID appears as `-1`. Its runtime meaning and the CLIP node fields remain open. The reader bounds the sequence table, each 112-byte CLIP header and 28-byte track rows within the motion.

For MOT.492 translations with code `0x41`, `0x42` or `0x43`, the reader checks four bytes per key and a 12-byte parameter span against the next referenced offsets. Other channels retain their earlier safeguards. See the [binary comparisons](../research/ANIMATION_SHADER_EVIDENCE.md#motion-directories).

In the tested lists a zero motion size indicates a local skeleton. Other entries end at their aligned skeleton offset. The reader marks them `unresolved` and never reads the next object as a bone table. For local skeletons it checks parent indices and compares each animated joint hash with its indexed bone.

For standalone motion, `--mesh` optionally compares exact joint names and reports parent differences separately. `matched_animated_names` counts animated joints with name matches. Check `unmatched_animated_names` and `parent_mismatches` before using the results. This diagnostic leaves the mesh unchanged.

## Sample a standalone motion

Use one `.mot.492` with a local skeleton. Frame numbers are in the file's time base. The last argument to `--vertex` is a zero-based index in the mesh.

```sh
reclone asset sample action.mot.492 --profile re3-rt --frame 12.5
reclone asset pose action.mot.492 --mesh body.mesh.2109108288 --profile re3-rt --frame 35 --vertex 0
```

`sample` returns one motion in a JSON array, with local XYZ vectors and XYZW quaternions in track order. Frames must be finite and nonnegative. Values past the declared duration clamp to the end. Single keys hold their value. Between keys, vectors interpolate linearly. Rotations use normalized linear interpolation with consistent quaternion signs.

`pose` requires a matching root and matching parent names for shared bones. It applies the supported channels to the mesh bind transforms, composes the hierarchy and skins all vertex positions on the CPU. The output includes the root matrix, counts and optionally the selected vertex before and after skinning. Inspect `partial` before using it. Missing bones are listed in `unmatched_bones` and skipped channels counted in `unmatched_channels`. An unsupported encoding on a matched joint appears in `unresolved` and keeps the bind component. A mismatched parent causes an error.

The [C++ sampler](../../include/reclone/animation/mot492.hpp) accepts full-weight clips with ordered track headers, 8- or 16-bit indices and at most 16 million keys within a 128 MiB input. Timed tracks start at zero and increase strictly. The sampler validates every known key and parameter, including those after the requested frame. Data must fit before the next section. Only exact, same-tag single-key value spans may be shared. For opaque tracks the sampler checks start offsets without assuming a value size.

| Channel | Supported encoding IDs in hexadecimal |
|---|---|
| Translation | `00`, `20–24`, `40–44`, `80` |
| Rotation | `00`, `20–23`, `30`, `40–43`, `50`, `60`, `70`, `80`, `C0` |
| Scale | `00` |

These are the supported layouts from the [motion tables](../../resources/metadata/motion/tracks.json). The [original sample](../research/ANIMATION_SHADER_EVIDENCE.md#standalone-sampling) exercises a subset. The directory's conservative range check still requires 32 bytes remaining in the body for nonzero parameter pointers outside the three raw translation axis cases. The sampler reads only the coefficients for the selected layout. MOTLIST.524 remains directory-only. The [legacy MOT.78 path](MOT78.md) keeps its own rules.

## References

The [REE-Lib mesh layout](../../third_party/references/serialization/REE-Lib/OtherFiles/MeshFile.cs), [Blender mesh reader](https://github.com/NSACloud/RE-Mesh-Editor/blob/622daa75b41ec622c3444ecb44ef31a651692687/modules/mesh/file_re_mesh.py#L298-L313) and [Noesis buffer reader](https://github.com/alphazolam/fmt_RE_MESH-Noesis-Plugin/blob/7950d27bf521f90bf250a9d43239957018d2a294/fmt_RE_MESH.py#L3689-L3705) support the RT layout comparison. The [REE-Lib material reader](../../third_party/references/serialization/REE-Lib/OtherFiles/MdfFile.cs) and [Blender material reader](https://github.com/NSACloud/RE-Mesh-Editor/blob/622daa75b41ec622c3444ecb44ef31a651692687/modules/mdf/file_re_mdf.py) distinguish the extra material fields. No external reader is needed at runtime.
