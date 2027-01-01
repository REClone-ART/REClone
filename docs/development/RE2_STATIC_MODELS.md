# Inspect a static RE2 or RE3 model and its materials

Choose the command for your legacy profile after [building REClone](../../README.md#requirements). Supply the original numeric suffixes and a matching material file from your own extraction. The names below are placeholders.

```bash
./build/apps/cli/reclone asset inspect model.mesh.1808312334 --material model_mat.mdf2.10 --profile re2-legacy
./build/apps/cli/reclone asset inspect model.mesh.1902042334 --material model_mat.mdf2.13 --profile re3-legacy --vertex 0
./build/apps/cli/reclone asset materials model_mat.mdf2.13 --profile re3-legacy
```

On Windows use `build\apps\cli\Release\reclone.exe` for a multi-configuration build. Use `metadata identify` on either file for a [header-only check](ASSET_TABLES.md#legacy-render-assets). Other supported header versions have separate payload layouts.

## Load material textures

To inspect an MDF2.10 independently of its mesh, use `asset materials`. This preserves MDF row order and works for supported materials from skinned models. Use [`--layout`](CLI.md#inspect-an-mdf210-layout) to inspect stored offsets and component bits. To load texture pixels with either command, pass the extracted `natives/x64` directory explicitly in a separate call. Keep the original subdirectories, including `streaming` when present.

```bash
./build/apps/cli/reclone asset materials model_mat.mdf2.10 --profile re2-legacy
./build/apps/cli/reclone asset materials model_mat.mdf2.10 --profile re2-legacy --layout
./build/apps/cli/reclone asset materials model_mat.mdf2.10 --profile re2-legacy --x64 /path/to/natives/x64
./build/apps/cli/reclone asset inspect model.mesh.1808312334 --material model_mat.mdf2.10 --profile re2-legacy --x64 /path/to/natives/x64
```

With `--x64`, each material's `texture_bindings` maps supported slot names to indices in `decoded_textures`. Follow a draw's `material_slot` to its material, then use the binding index to find the image. Shared keys reuse one image. The [C++ loader](../../include/reclone/render/re2_material_textures.hpp) owns decoded RGBA8 mip buffers. The CLI reports their dimensions and digests.

| MDF slot | Required TEX.10 encoding |
| --- | --- |
| `BaseMetalMap` | BC1 or BC7 sRGB, DXGI 72 or 99 |
| `NormalRoughnessMap` | BC1 or BC7 linear, DXGI 71 or 98 |

The loader resolves canonical keys through the read-only x64 resource catalog. An absent streaming sibling leaves the base chain in use. A present sibling must pass the [streaming checks](RE2_TEXTURES.md#streaming-rules). Missing declared base textures, ambiguous matches, malformed files and incompatible encodings fail the whole request. Slots absent from a material have no binding. When present, the loader also binds TEX.10 files for AlphaTranslucentOcclusionSSSMap, SphereMap, DetailMaskMap, Rain_WetMask and Rec_Rain_WetMask. Missing optional maps, other slots and render targets remain references. Each input texture is limited to 32 MiB. The total selected file budget is 64 MiB per load. A separate 256 MiB decoded RGBA8 limit is checked before allocation.

## How to read the report

- **Geometry.** The [C++ model](../../include/reclone/render/re2_static_model.hpp) retains position triples and local triangle indices. The report summarizes vertex and triangle counts, computed position bounds, and each draw's base vertex, vertex count and material slot. Add the base vertex to each local index. The first index refers to the compact array after removing source alignment words.
- **Materials.** Index the material array by the draw's slot. The [reader](../../src/render/re2_static_model.cpp) follows the mesh's remap table to its string table, then finds the exact case-sensitive name in the MDF. The resulting material includes its original zero-based MDF index, parameter values, texture slots and master material key.
- **Dependencies.** The `listed` object records whether each candidate path occurs in the selected Ekey dictionary. The reader uses `natives/x64/` for RE2 and `natives/stm/` for RE3. It adds the [profile suffixes](../../resources/format_profiles/) for TEX, RTEX and MMTR. A missing entry is reported as false. By default the commands open no referenced files. Presence in the dictionary cannot prove availability or verify texture pixels.

The CLI writes JSON to standard output only after a successful read. It exits with code 1 on an input or compatibility error and 2 for invalid usage. Keep the report private if it contains game resource names or values.

## Vertex attributes

Mesh inspection reports the vertex count, tangent handedness counts and UV bounds under `attributes`. Append `--vertex` and a zero-based global index to inspect one vertex. For example, to read the first vertex, run

```bash
./build/apps/cli/reclone asset inspect model.mesh.1808312334 --material model_mat.mdf2.10 --profile re2-legacy --vertex 0
```

The optional `vertex` object shows the position, normal, tangent, signed packed bytes, handedness, UV0 and any UV1. The top-level `uv_sets` count is 1 or 2. A single set omits `uv1` from both the summary and the selected vertex. C++ callers check `has_uv1` before using the second channel. An index outside the mesh fails. The C++ arrays `positions` and `attributes` use the same index across every draw. To get the vertex for corner `i` of a draw, use `draw.base_vertex + model.indices[draw.first_index + i]`.

- Directions use the [REasy SNORM8 conversion](https://github.com/seifhassine/REasy/blob/51336e71740970d350af1a2827ce82d8bdfaf2da/native/fastmesh.c#L14-L51), `max(-1, value / 127)`. The reader retains the signed four-byte tuples because −128 and −127 both map to −1 and [REE-Lib](../../third_party/references/serialization/REE-Lib/OtherFiles/MeshFile.cs#L492-L518) uses a different midpoint rule. It leaves the decoded lengths unchanged.
- The tangent's fourth byte sets the sign for `cross(normal, tangent)`. Handedness is −1, 0 or +1. Zero means no sign was supplied. The fourth normal byte stays uninterpreted.
- Each UV set contains two little-endian binary16 values per vertex. The reader preserves signed zeros, subnormals and coordinates outside the unit square. It rejects infinities and NaNs, including in unselected vertices. It keeps both axes in file orientation.

## Supported subset

The command accepts regular files up to 128 MiB for MESH and 16 MiB for MDF2. It requires the legacy mesh version pair, one LOD, no auxiliary geometry or bones, and three or four contiguous planes. Positions use 12 bytes, packed normal and tangent pairs use 8, then UV0 and optional UV1 each use 4. Both element counts, the UV count, strides and offsets must agree. Each draw uses 16-bit triangle indices with zero padding to an even word count. The reader checks local ranges, group ownership, finite positions and containment in the stored bounds.

Both MDF2.10 and MDF2.13 must have revision 1, zero options and 1–255 uniquely named materials. Mesh inspection also requires the same number of materials as mesh slots. The supported order is material rows, texture descriptors, property descriptors, strings and value blocks. A textureless row must share the next descriptor cursor. Each material can have 0–256 texture slots and 1–1,024 properties with at most 8,192 descriptors per file. Labels are printable ASCII, stored as narrow mesh strings or UTF-16LE material strings. Each must terminate within 1,024 code units. The reader accepts one to four finite floats per parameter. For MDF2.10, REasy reads a four-byte count while REE-Lib reads two bytes and skips two. For MDF2.13, both read a 16-bit count followed by a 16-bit field. This subset requires that field to be zero. The [material editor](CLI.md#edit-a-legacy-material-parameter) also checks for shared values before writing one existing float to a new file. Use the RE2 or DMC5 profile for MDF2.10 and the RE3 legacy profile for MDF2.13.

| Profile | Texture descriptor bytes | Last 8 bytes of each 24-byte property descriptor |
|---|---:|---|
| RE2 and DMC5 MDF2.10 | 24 | Component count followed by relative byte offset |
| RE3 MDF2.13 | 32 | Relative byte offset followed by component count |

The additional eight texture bytes in this MDF2.13 subset must be zero. The [REE-Lib implementation](../../third_party/references/serialization/REE-Lib/OtherFiles/MdfFile.cs) documents the field order change. The suffix pair selects the reader. Both meshes use internal version 386270720. The shared RE3 and Resistance suffixes alone cannot establish provenance. RE3 inspection resolves names only. Texture mounting with `--x64` and the software preview remain specific to RE2.

## Evidence and limits

Two single-UV originals passed [full vertex, index and material comparisons](../research/ASSET_VALIDATION.md#native-results). The two-UV RE3 static layout has generated coverage only.

A private static model bound four distinct texture pairs to two materials across three draws. All 36 selected mip levels matched an independent decoder. Four additional character material files contained 23 materials and 245 texture descriptors, including 14 render targets. Three materials in one file shared a single color map and a single normal map. These checks cover resource loading. Skinned geometry, shader execution and drawing remain separate work.

A private non-RT RE2 sample contained 18,225 vertices, 45,873 drawable indices, 15,291 triangles, two groups and three draws. One alignment word separated two draws. The two material slots referenced MDF rows in reverse order. An independent binary read agreed on bounds, topology, both material assignments, 64 parameters with 76 scalar values and all 18 texture slots. The 11 distinct texture keys and one master material key were all present in the bundled list.

A separate Python read matched all 18,225 decoded attribute records, including 18,204 positive and 21 negative tangent signs. All 45,873 indices remained unchanged. A local conversion check compared every finite binary16 pattern with Python's `struct` decoder. The signed-byte conversion still needs a rendered comparison to establish the original shader convention.

[Generated tests](../../tests/cli/static_model_tests.py) exercise vertex indexing across draws, both signed endpoints, half-precision boundaries, reordered materials, malformed pointers, nonfinite data, missing and duplicate names, unsupported profiles, path traversal, padding and local index bounds. No private asset is needed for testing. A single measured pair cannot establish compatibility across builds. See [Texture decoding](RE2_TEXTURES.md) for separate pixel checks. Material sampling and visible rendering remain open.
