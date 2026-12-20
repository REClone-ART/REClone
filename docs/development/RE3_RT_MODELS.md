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

`asset materials` returns file order. With `asset skeleton --material`, material names must match exactly and uniquely, with no unused rows. The result is in mesh-slot order and `mdf_index` retains the original row. The [RE3 RT profile](../../resources/format_profiles/re3rt/file_extensions.json) supplies TEX.34, RTEX.5 and MMTR.2109101635 suffixes under `natives/stm/`. `listed` reports membership in the path dictionary. No referenced resources are opened. Use [TEX.34 inspection](RE2_TEXTURES.md#tex34-arrays-and-companions) on an explicit file for pixel checks.

## References

The [REE-Lib mesh layout](../../third_party/references/serialization/REE-Lib/OtherFiles/MeshFile.cs), [Blender mesh reader](https://github.com/NSACloud/RE-Mesh-Editor/blob/622daa75b41ec622c3444ecb44ef31a651692687/modules/mesh/file_re_mesh.py#L298-L313) and [Noesis buffer reader](https://github.com/alphazolam/fmt_RE_MESH-Noesis-Plugin/blob/7950d27bf521f90bf250a9d43239957018d2a294/fmt_RE_MESH.py#L3689-L3705) support the RT layout comparison. The [REE-Lib material reader](../../third_party/references/serialization/REE-Lib/OtherFiles/MdfFile.cs) and [Blender material reader](https://github.com/NSACloud/RE-Mesh-Editor/blob/622daa75b41ec622c3444ecb44ef31a651692687/modules/mdf/file_re_mdf.py) distinguish the extra material fields. No external reader is needed at runtime.
