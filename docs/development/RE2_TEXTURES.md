# Decode RE2 and RE3 textures

Use the [build instructions](../../README.md#requirements) and files from your own extraction. For TEX.34 use the [document commands](#tex34-arrays-and-companions). The following legacy commands are read-only. Either file can be inspected on its own. The suffix must agree with the header and both files must have the same version.

```bash
./build/apps/cli/reclone metadata texture sample.tex.10
./build/apps/cli/reclone metadata texture sample.tex.10 --streaming streaming/sample.tex.10
./build/apps/cli/reclone metadata texture sample.tex.190820018 --streaming streaming/sample.tex.190820018
```

The [C++ reader](../../src/render/re2_texture.cpp) returns one tightly packed RGBA8 buffer per mip, largest first. Use `read_legacy_texture` with version 10 or 190820018. The existing `read_re2_texture` API still requires version 10. The CLI reports dimensions and the SHA-256 of each decoded buffer. It writes no images. RE3 DXGI 28 stores uncompressed RGBA8. DXGI 71/72 use BC1 and 98/99 use BC7. Formats 72 and 99 retain sRGB encoding in RGB. BC1 preserves transparent pixels. DXGI 80 uses unsigned BC4 and expands to (R, 0, 0, 255). The material slot determines how the channels are used.

## Streaming rules

The observed base files advertise a streaming sibling with bit 0 set. Each matching higher-resolution file clears bit 0 and contains a complete chain with one or two extra levels at the front. The API checks the format and texture type, then compares the dimensions and stored bytes of **every shared level** at the corresponding offset in the longer chain. It selects the complete larger chain. Concatenation would duplicate the smaller levels. The first file's flag is reported as `streaming_flag`. Only a successful two-file comparison sets `paired`.

Supported inputs are legacy TEX.10 and TEX.190820018 files with a single 2D image, depth 1, no cube marker, swizzle word 0xffffffff, dimensions up to 4096 and tightly packed rows. Block sizes are 8 bytes for BC1/BC4 and 16 bytes for BC7. RE3 RGBA8 uses 4 bytes per pixel. TEX.10 accepts only flags 0 and 1. TEX.190820018 also permits the [texture type](../../third_party/references/asset_formats/file_handlers/tex/flags.py) in bits 7 through 11. The type must agree across both files in a pair. The CLI caps each input at 32 MiB. The reader validates the 32-byte header, all 16-byte mip records, pitch, file extent and BC7 mode bits. Mip chains may end before 1×1. Other variants need separate evidence.

## Source selection and compatibility

The [REasy texture reader](../../third_party/references/asset_formats/file_handlers/tex/tex_file.py), [DXGI table](../../third_party/references/asset_formats/file_handlers/tex/dxgi.py) and [REE-Lib texture implementation](../../third_party/references/serialization/REE-Lib/OtherFiles/TexFile.cs) already describe the container. [REasy's decoder adapter](https://github.com/seifhassine/REasy/blob/51336e71740970d350af1a2827ce82d8bdfaf2da/file_handlers/tex/texture_decoder.py) delegates BC7 decoding to a separate package. The editor uses a .NET texture dependency. For native offline decoding REClone uses only [bcdec.h](../../third_party/texture_decoding/bcdec.h) from [iOrange/bcdec](https://github.com/iOrange/bcdec/tree/80859ed3b7afb1c527a2a99d70c61457bea72d0c) under the [MIT option](../../third_party/texture_decoding/LICENSE). The [pin](../../third_party/texture_decoding/manifest.json) records the source and notice Git IDs. The notice is installed under `bin/licenses/texture_decoding/`. No upstream example images or executables are bundled.

Four private pairs covered two color/metal maps and two normal/roughness maps. Each pair contained a 1024² texture with eight levels and a 2048² texture with nine. Decoded RGBA hashes for all 68 stored levels matched an independent Pillow BC7 read. These include repeated levels across the pairs. [Generated tests](../../tests/cli/texture_tests.py) cover edge blocks, alpha, both encodings, mismatched siblings, invalid layouts and truncation without private data.

### Master material evidence

A separate private MMTR.1808160001 sample matched the [RE2 MDF2.10 association](https://github.com/seifhassine/REasy/blob/51336e71740970d350af1a2827ce82d8bdfaf2da/file_handlers/mmtr/profiles/re_engine_profiles.py#L258-L265), [SDF profile](https://github.com/seifhassine/REasy/blob/51336e71740970d350af1a2827ce82d8bdfaf2da/file_handlers/sdf/profiles/re_engine_profiles.py#L283-L289) and [uniform header](https://github.com/seifhassine/REasy/blob/51336e71740970d350af1a2827ce82d8bdfaf2da/file_handlers/sdf/sdf_file.py#L193-L243). Four targets each declared 272 program records of 264 bytes. All 1,088 name pointers resolved to terminated strings between the table end and shader data. The four targets repeated the same name offsets. This was an offline structural check. The texture reader does not load or execute shaders.

The [static model reader](RE2_STATIC_MODELS.md#vertex-attributes) supplies both UV sets and tangent frames. The [material loader](RE2_STATIC_MODELS.md#load-material-textures) binds both pairs of maps. The [software preview](SOFTWARE_RENDERER.md) exercises the bound maps. Full game shader equivalence remains open. Keep game inputs and generated images out of Git.

Independent checks covered 51 distinct TEX.10 files, 372 stored mip levels and ten streaming pairs. BC4 red and BC7 RGBA agreed with Pillow exactly. BC1 alpha agreed exactly and RGB rounding differed by at most one level per channel.

For TEX.190820018 the same checks covered 20 distinct inputs with 84 stored levels and two streaming pairs. Raw RGBA8 bytes matched the two uncompressed inputs. The decoder rejected nine other inputs as expected. Four 2D BC6H files, two BC6H cubemaps, one floating-point lookup table and two volume textures require separate handling to preserve their precision or dimensions.

## Editable legacy texture documents

For the cross-game 2D subset and padded storage options, see the [TEX registry](../research/TEX_LAYOUT_REGISTRY.md) and [creation examples](CLI.md#texture-documents). The separate [TEX document API](../../include/reclone/render/tex_document.hpp) preserves the encoded levels. The original 2D material loader retains its narrower RGBA8 contract. The document writer rebuilds the header, mip table and payload and never recompresses blocks. A replacement is one complete encoded level, including all its slices. The CLI writes to new paths and reopens staged outputs before publication.

```sh
reclone tex inspect input.tex.190820018 0 0 0
reclone tex copy input.tex.10 output.tex.10
reclone tex create-rgba8 pixels.rgba 64 32 new.tex.190820018
reclone tex replace new.tex.190820018 0 edited.rgba updated.tex.190820018
```

Indices are zero-based in image, mip and depth order. Replace uses a flat image-major mip index. A legacy mip record stores the size of one slice. Multiply by the current depth, halving depth at each level down to one, to locate the next payload. The [REasy reader](../../third_party/references/asset_formats/file_handlers/tex/tex_file.py) and [REE-Lib reader](../../third_party/references/serialization/REE-Lib/OtherFiles/TexFile.cs) informed the layout. The [mesh editor](https://github.com/NSACloud/RE-Mesh-Editor/blob/622daa75b41ec622c3444ecb44ef31a651692687/modules/tex/file_re_tex.py) provides an independent header comparison.

The earlier ten failures were a separate RE2 batch of six DXGI 71, one 72 and three 80 maps. Two hair maps shared a name but had different mip counts. All ten now decode. The nine RE3 inputs comprise 16 BC6H planes including twelve cubemap faces, a binary16 lookup table, 32 RGBA8 sRGB volume slices and 96 BC1 volume slices across two mips. The document reader decoded all 145 planes. The float table matched Python binary16 expansion and the uncompressed volume matched source slices exactly. HDR output uses floating point without clamping. A subsequent independent Mesa llvmpipe check uploaded each BC6H plane as GL_COMPRESSED_RGB_BPTC_UNSIGNED_FLOAT and read GL_RGBA floats. All 16 float32 buffer digests matched, covering 635,360 pixels and a maximum value of 3.640625. This checks the observed unsigned BC6H blocks only.

All 51 distinct legacy RE2 and 29 RE3 TEX samples reopened byte-identically. These two legacy versions accept tightly packed payloads only. Generated tests cover a two-image array, exact RGBA8 creation against an independent packing, replacement, cubemaps, volumes, malformed extents and output refusal. Array interoperability and in-game acceptance of newly created textures remain unverified.

## TEX.34 arrays and companions

```sh
reclone metadata identify water.tex.34
reclone tex inspect water.tex.34 0 0 0
reclone tex copy water.tex.34 preserved.tex.34
reclone tex replace water.tex.34 0 level.blocks edited.tex.34
reclone tex pair base.tex.34 streaming/base.tex.34
```

Header detection reports RE2RT and RE3RT as candidates. The 40-byte header includes a zero extension at bytes 32–39 for this reader. [REasy](../../third_party/references/asset_formats/file_handlers/tex/tex_file.py) treats the count word as 12 image bits and 4 mip bits. [REE-Lib](../../third_party/references/serialization/REE-Lib/OtherFiles/TexFile.cs), [RE Mesh Editor](https://github.com/NSACloud/RE-Mesh-Editor/blob/622daa75b41ec622c3444ecb44ef31a651692687/modules/tex/file_re_tex.py) and [REME](https://github.com/TrueShadow01/REME-RE-Engine-Blender-Addon/blob/51fa11ad974270a7ec6cff617d5972dc24e5f60c/modules/tex/file_re_tex.py) use image count and directory bytes. REClone accepts the common range where byte 14 gives 1–255 images and byte 15 is a nonzero multiple of 16. The document limit is 13 mip levels per image.

The supported subset uses tight rows, dimensions up to 4096 by 4096, depth up to 256, a linear swizzle word of `0xffffffff` and only flag bits 0 and 7–11. Each 16-byte record specifies an absolute 64-bit offset, 32-bit pitch and 32-bit byte length per slice. All records must cover the image-major payload exactly through EOF. The input limit is 128 MiB per file. DXGI 71 and 72 share the eight-byte BC1 block layout. The reader and writer preserve the distinction between UNORM (71) and UNORM sRGB (72). DXGI 83, 98 and 99 select BC5 UNORM, BC7 UNORM and BC7 sRGB respectively. BC5 outputs RG with blue 0 and alpha 255. Digests use stored color space. Replacements take an entire level of already encoded blocks at index `image * mips + mip`. The writer preserves other levels.

The [additional RT samples](../research/ASSET_VALIDATION.md#rt-material-texture-coverage) also use RGBA16F (10), RGBA8 (28 and 29), RG8 (49), R8 (61), BC4 UNORM (80) and unsigned BC6H (95). The [DXGI table](../../third_party/references/asset_formats/file_handlers/tex/dxgi.py) identifies the formats. Missing color channels expand to zero and missing alpha to one. RGBA16F and BC6H produce RGBA32F. A cube requires six square faces, marker 4 and format 10 or 95. Volumes require one image and format 10, 29, 72 or 80. Each mip stores all depth slices together. Select a face with the image index or a depth plane with the slice index.

`tex pair` checks two supplied 2D documents or 2D arrays without resolving paths or writing a combined file. Cubes and volumes are excluded from pairing. The general `verify_tex34_pair` operation requires the same image count, format and type bits, bit 0 set only on the first input, one or two additional top mips on the second and identical dimensions and bytes for every shared level in every image. A pair mixing 71 and 72 fails even when the block bytes match. [Four original RT pairs](../research/ASSET_VALIDATION.md#rt-material-texture-coverage) confirmed the flag rule for DXGI 71, 98 and 99. The shared level count includes each image’s resident mips. Paged GDeflate data, BC encoding and in-game acceptance remain open.

With exactly three extra mips, the read-only layout inspector handles [single-image BC1 and BC7 pairs](../research/TEX_LAYOUT_REGISTRY.md#single-image-re3-pairs) and [nine-image BC4 arrays](../research/TEX_LAYOUT_REGISTRY.md#nine-image-bc4-pairs). These are the TEX.34 cases that accept `tex pair LOW HIGH --layout`. The same single-image check is available for TEX.190820018. It does not change the legacy material loader or `verify_tex34_pair`. A mismatch reports a difference between the supplied chains. It cannot establish which file the game uses.

For explicitly identified RE3 files, [`tex compare`](CLI.md#compare-re3-texture-chains) reports per-level differences for single images with one to three extra mips. `compare_re3_tex_pair` returns separate resident and companion directories and comparison statistics. A successful diagnosis grants no permission to use a companion in the loader.

For RE3 RT BC7 UNORM arrays with 32 or 64 images, [`tex compare-array`](CLI.md#compare-re3-rt-bc7-arrays) reports two directories and differences per mip, per image and for the array. `compare_re3_rt_tex_array_pair` validates both leading levels of each companion image. It leaves document verification and runtime loading unchanged.

For [equal-length RE3 RT BC7 chains](CLI.md#compare-re3-rt-mip-overlap), `compare_re3_rt_tex_overlap` requires a single image and exactly doubled companion dimensions. The two directories retain every level. Iterate over the result's `levels` to compare the shared range. The last resident level and the first companion level have no counterpart. A matching overlap cannot establish whole-chain equality.
