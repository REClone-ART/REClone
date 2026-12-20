# Decode legacy RE2 textures

Use the [build instructions](../../README.md#requirements) and files from your own extraction. Both commands are read-only. Either file can be inspected on its own.

```bash
./build/apps/cli/reclone metadata texture sample.tex.10
./build/apps/cli/reclone metadata texture sample.tex.10 --streaming streaming/sample.tex.10
```

The [C++ reader](../../src/render/re2_texture.cpp) returns one tightly packed RGBA8 buffer per mip, largest first. The CLI reports dimensions and the SHA-256 of each decoded buffer. It writes no images. DXGI 71/72 use BC1 and 98/99 use BC7. Formats 72 and 99 retain sRGB encoding in RGB. BC1 preserves transparent pixels. DXGI 80 uses unsigned BC4 and expands to (R, 0, 0, 255). The material slot determines how the channels are used.

## Streaming rules

The observed base files advertise a streaming sibling with flag 1. Each matching higher-resolution file has flag 0 and contains a complete chain with one extra level at the front. The API accepts a pair only when the format, flags, level counts, dimensions and compressed bytes of **every shared level** agree. It selects the complete larger chain. Concatenation would duplicate the smaller levels. The first file's flag is reported as `streaming_flag`. Only a successful two-file comparison sets `paired`.

Supported inputs are legacy TEX.10 files with a single 2D image, depth 1, no cube marker, swizzle word 0xffffffff, flags 0 or 1, dimensions up to 4096 and tightly packed 8-byte BC1/BC4 or 16-byte BC7 blocks. The CLI caps each input at 32 MiB. The reader validates the 32-byte header, all 16-byte mip records, pitch, file extent and BC7 mode bits. Mip chains may end before 1×1. Other variants need separate evidence.

## Source selection and compatibility

The [REasy texture reader](../../third_party/references/asset_formats/file_handlers/tex/tex_file.py), [DXGI table](../../third_party/references/asset_formats/file_handlers/tex/dxgi.py) and [REE-Lib texture implementation](../../third_party/references/serialization/REE-Lib/OtherFiles/TexFile.cs) already describe the container. [REasy's decoder adapter](https://github.com/seifhassine/REasy/blob/51336e71740970d350af1a2827ce82d8bdfaf2da/file_handlers/tex/texture_decoder.py) delegates BC7 decoding to a separate package. The editor uses a .NET texture dependency. For native offline decoding REClone uses only [bcdec.h](../../third_party/texture_decoding/bcdec.h) from [iOrange/bcdec](https://github.com/iOrange/bcdec/tree/80859ed3b7afb1c527a2a99d70c61457bea72d0c) under the [MIT option](../../third_party/texture_decoding/LICENSE). The [pin](../../third_party/texture_decoding/manifest.json) records the source and notice Git IDs. The notice is installed under `bin/licenses/texture_decoding/`. No upstream example images or executables are bundled.

Four private pairs covered two color/metal maps and two normal/roughness maps. Each pair contained a 1024² texture with eight levels and a 2048² texture with nine. Decoded RGBA hashes for all 68 stored levels matched an independent Pillow BC7 read. These include repeated levels across the pairs. [Generated tests](../../tests/cli/texture_tests.py) cover edge blocks, alpha, both encodings, mismatched siblings, invalid layouts and truncation without private data.

### Master material evidence

A separate private MMTR.1808160001 sample matched the [RE2 MDF2.10 association](https://github.com/seifhassine/REasy/blob/51336e71740970d350af1a2827ce82d8bdfaf2da/file_handlers/mmtr/profiles/re_engine_profiles.py#L258-L265), [SDF profile](https://github.com/seifhassine/REasy/blob/51336e71740970d350af1a2827ce82d8bdfaf2da/file_handlers/sdf/profiles/re_engine_profiles.py#L283-L289) and [uniform header](https://github.com/seifhassine/REasy/blob/51336e71740970d350af1a2827ce82d8bdfaf2da/file_handlers/sdf/sdf_file.py#L193-L243). Four targets each declared 272 program records of 264 bytes. All 1,088 name pointers resolved to terminated strings between the table end and shader data. The four targets repeated the same name offsets. This was an offline structural check. The texture reader does not load or execute shaders.

The [static model reader](RE2_STATIC_MODELS.md#vertex-attributes) supplies both UV sets and tangent frames. The [material loader](RE2_STATIC_MODELS.md#load-material-textures) binds both pairs of maps. Rendering checks are still needed to verify the complete sample surface. Keep game inputs and generated images out of Git.

Independent checks covered 51 distinct TEX.10 files, 372 stored mip levels and ten streaming pairs. BC4 red and BC7 RGBA agreed with Pillow exactly. BC1 alpha agreed exactly and RGB rounding differed by at most one level per channel.
