# Inspect a static RE2 model and its materials

Run this command after [building REClone](../../README.md#requirements). Supply the original numeric suffixes and a matching material file from your own extraction. The names below are placeholders.

```bash
./build/apps/cli/reclone asset inspect model.mesh.1808312334 --material model_mat.mdf2.10 --profile re2-legacy
```

On Windows use `build\apps\cli\Release\reclone.exe` for a multi-configuration build. Use `metadata identify` on either file for a [header-only check](ASSET_TABLES.md#legacy-render-assets). Other supported header versions have separate payload layouts.

## How to read the report

- **Geometry.** The [C++ model](../../include/reclone/render/re2_static_model.hpp) retains position triples and local triangle indices. The report summarizes vertex and triangle counts, computed position bounds, and each draw's base vertex, vertex count and material slot. Add the base vertex to each local index. The first index refers to the compact array after removing source alignment words.
- **Materials.** Index the material array by the draw's slot. The [reader](../../src/render/re2_static_model.cpp) follows the mesh's remap table to its string table, then finds the exact case-sensitive name in the MDF. The resulting material includes its original zero-based MDF index, parameter values, texture slots and master material key.
- **Dependencies.** The `listed` object records whether each candidate path occurs in the verified RE2 Ekey dictionary. The reader normalizes paths under `natives/x64/` and adds the [legacy suffixes](../../resources/format_profiles/re2/file_extensions.json) for TEX and MMTR. A missing entry is reported as false. No referenced file is opened. Presence in the dictionary cannot prove availability or verify texture pixels.

The CLI writes JSON to standard output only after a successful read. It exits with code 1 on an input or compatibility error and 2 for invalid usage. Keep the report private if it contains game resource names or values.

## Supported subset

The command accepts regular files up to 128 MiB for MESH and 16 MiB for MDF2. It requires the legacy mesh version pair, one LOD, no auxiliary geometry or bones, and four contiguous attribute planes with strides of 12, 8, 4 and 4 bytes. It checks the plane layout and reads positions. Packed normals, tangents and UVs remain uninterpreted. Each draw uses 16-bit triangle indices with zero padding to an even word count. The reader checks local ranges, group ownership, finite positions and containment in the stored bounds.

MDF2.10 must have revision 1, zero options and the same number of unique materials as mesh slots. The supported order is material rows, texture descriptors, property descriptors, strings and value blocks. Each material must have 1–256 texture slots and 1–1,024 properties with at most 8,192 descriptors per file. Labels are printable ASCII, stored as narrow mesh strings or UTF-16LE material strings. Each must terminate within 1,024 code units. The reader accepts one to four finite floats per parameter. REasy reads a four-byte count. REE-Lib reads two bytes and skips the next two. For this subset the upper half must be zero.

## Evidence and limits

A private non-RT RE2 sample contained 18,225 vertices, 45,873 drawable indices, 15,291 triangles, two groups and three draws. One alignment word separated two draws. The two material slots referenced MDF rows in reverse order. An independent binary read agreed on bounds, topology, both material assignments, 64 parameters with 76 scalar values and all 18 texture slots. The 11 distinct texture keys and one master material key were all present in the bundled list.

[Generated tests](../../tests/cli/static_model_tests.py) exercise reordered materials, malformed pointers, nonfinite data, missing and duplicate names, unsupported profiles, path traversal, padding and local index bounds. No private asset is needed for testing. A single measured pair cannot establish compatibility across builds. Pixel decoding, shader behavior and visible rendering still need independent validation.
