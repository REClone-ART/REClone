# Static SF6 material reads in PS 6.6

[Select a single pixel program](../development/CLI.md#trace-sf6-indirect-material-reads) during an [MMTR comparison](MMTR_MEMBER_INSPECTION.md). The native [trace](../../src/render/sf6_dxil.cpp) answers four distinct questions. Which material words does this program extract? Which of those positions correspond to slots in this row or level? What typed handles does it create from them? Which recognized instructions consume those handles?

## From slot to instruction

1. Select the MMTR pixel payload at index 5 from the inspected bytes. Resolve the pixel SRV named `BindlessBuffer` exactly once, with MMTR type 128 and an unambiguous stage register. In DXIL require a single structured SRV at that register in space zero with stride 16. An available name must agree. Stripped resource names are allowed. The instance stream is separate.
2. Resolve a noninterpolated unsigned 32-bit `MATERIALHANDLE` semantic with index zero. Check the logical element ID, relative row and column zero in `loadInput`. Elements can share a physical register. A different element in that register cannot substitute for the selected input.
3. For an aligned material base, follow the logical shift right by four and optional constant row displacement. Require the exact arena binding and a read-only structured annotation with first word 12, 524 or 780 and second word 16. Check the masked four-byte load and extracted lane. The material-relative byte offset is `16 * displacement + element_offset + 4 * lane`.
4. Look up this offset in the selected comparison. At 20 parameter bytes, a texture followed by one GPBF word occupies 20 and 24 directly, or 32 and 36 in a level redirecting both. Redirecting just the GPBF moves its word to 32. The optional descriptor index addresses the comparison list, whose entries retain original MDF ordinals. Shared names and baked words do not imply a slot.
5. Follow the extracted value unchanged into a resource heap handle or through the [bound array rule](#finite-srv-arrays). Preserve both annotation words. DXIL texture kinds 1, 2, 4, 5, 6 and 7 project to MMTR types 1 through 6 respectively for one to four 32-bit integer or float components. The raw read-only pair `(11, 0)` projects to 128. Compare slot class and any known declared type separately from the declaration's name match. A mismatch stays visible.
6. Attribute `textureLoad`, `rawBufferLoad` and `getDimensions` only through that annotated handle. Check the instruction and shape, including mip, coordinate and offset operands or raw mask and alignment. A query establishes no data load. A handle can have no recognized consumer. A material word can have no handle.

## Finite SRV arrays

The arena and the indexed resource have different roles. For the arena, require a single stride property of 16 and a structured element occupying four 32-bit words. The reader computes widths once in type-table order. It accepts known integer and floating-point fields, vectors, arrays and nested records. Unknown widths leave the arena unresolved. A field at byte four read through lane zero can give the same material offset as lane one of a vector.

For the resource, match the [binding constant][binding] of `createHandleFromBinding` (opcode 217) against the entry's SRV metadata. The four fields are lower register, inclusive upper register, space and class. Require SRV class zero, a one-dimensional array with at least two elements, a count matching the LLVM extent and a checked [upper bound][upper] of `lower + (count - 1)`. The unbounded count marker is `UINT32_MAX`. The reader also declines to attribute a finite interval ending at that value. Overlapping SRV ranges in one space fail the trace. Adjacent ranges and identical ranges in different spaces are distinct.

[DXC adds the lower register][lowering] to the element index. At `t7` in space 3, four buffers occupy registers 7 through 10. Only a single addition of seven to the exact extracted word qualifies. At `t0` accept the word directly or an explicit addition of zero. Preserve the addition's position when present and the constant nonuniform flag in either case. Modified indices, unrelated inputs and use of the word as a byte address do not establish this chain. The static trace leaves the runtime element unknown.

The [SRV properties][srvprops] and both annotation words must agree. Require zero samples for the supported shapes. A raw buffer has a single `i32` field and no typed properties. Texture tag zero gives the component kind (4 signed, 5 unsigned, 9 float). The return type supplies the component count. In the generated DXC profile, a cube has only that field. The other five supported texture shapes include a second structure with one `i32` mip field. An array of `Texture2DArray` descriptors still needs a separate slice coordinate for a load.

When metadata and the binding disagree, a verified arena word can remain visible without an attributed handle. A handle can also exist without a matching MDF descriptor. The [generated controls](../../tests/cli/sf6_bound_arrays.py) exercise both cases, the same word feeding multiple handles, the same register in different spaces and size-only queries. C++ consumers should rebuild for the added `Sf6WordRead::bound_arrays` member. The original `Sf6HeapHandle` tag and the JSON `handles` list remain available.

## Evidence and disagreements

The [SF6 profile][sf6] and [default prefix][prefix] inform the selected path. [REasy's allocation][allocation] distinguishes direct and redirected placement. Its [input recognition][input], [element addressing][element], [lane extraction][lane] and [property decoder][properties] cover more patterns than this reader. The [buffer search][buffer] can recognize an annotation without proving a load. [MMTR-Workbench][workbench] can count a word read and has incomplete redirected handling. The tools share ancestry. This review keeps their observations separate and leaves game behavior unverified.

The container and bitcode references are pinned to [DirectXShaderCompiler v1.10.2611][pin]. See the [license and source scope](UPSTREAM_SOURCE_MANIFEST.md#sf6-indirect-material-reads).

| Reader | Pinned evidence |
|---|---|
| [Container and bitstream](../../src/resource/dxil_bitstream.cpp) | [Directory and program structures][container], [extent checks][extent], [abbreviations][abbr] and [record IDs][records] |
| [Module](../../src/resource/dxil_module.cpp) and [types](../../src/resource/dxil_types.cpp) | [Explicit call types][call], [integer constants][integer] and [named metadata][named] |
| [Metadata](../../src/resource/dxil_metadata.cpp) | [Signature elements][sig], [SRV records][srv], [resource flags][flags] and [resource kinds][kinds] |
| [Consumers](../../src/render/sf6_dxil.cpp) | [Texture loads][texture] and [raw buffer loads][raw] |
| Bound arrays | [Binding fields][binding], [count sentinel][upper], [absolute index and flag][lowering], [range and sample checks][intervals] and [size queries][size] |

[REasy's lookup][lookup] compares the class, space and lower register. Its [texture path][reasytex] handles zero additions. The [Workbench example][wbtex] uses an unbounded range and another material source. Neither establishes the nonzero-base rule above. That rule follows the pinned compiler and generated controls.

## Bounds and interpretation

The 32 MiB MMTR limit still applies. Require a DXBC 1.0 directory with at most 64 contiguous parts in order and one PS 6.6 DXIL 1.6 program. Read bitcode only from that program. Ignore reflection in `STAT`. The container digest and MMTR cache keys remain opaque. The reader accepts a restricted version-one module with a single straight-line entry. It checks record boundaries, operand types, relative value references and relevant metadata. Full DXIL validation is outside this scope.

Local budgets include nesting depth 8, 1,024 blocks, 1,024 abbreviation definitions, 65,536 records, 1,048,576 operands and 4,096 types. Pixel inputs are bounded by 128 elements and 32 four-column registers. At most 1,024 SRV entries are inspected. Invalid framing and unsupported module forms fail the request. Unrecognized data flow produces no inferred access. Unbounded and multidimensional descriptor arrays, modified heap indices, arbitrary control flow, sampling, active permutation choice, execution, editing and retail validation remain open.

## Reproduce the generated controls

The [fixture generator](../../tests/fixtures/sf6_dxil/generate.py) compiles 29 original HLSL programs with `-T ps_6_6 -E main -HV 2021 -O3 -Qstrip_reflect`. The [Windows release][release] archive `dxc_2026_11_26.zip` has SHA-256 `c3a3a2ae487b80907671eb2b141749a875fe316f50de228d1bf20eb96374f113`. The first command validates each result and compares bytes. Routine [bitstream](../../tests/resource/dxil_bitstream.cpp) and [CLI](../../tests/cli/sf6_dxil.py) tests use the checked-in fixtures without DXC, game data or a GPU.

```sh
python tests/fixtures/sf6_dxil/generate.py PATH_TO_DXC PATH_TO_DXV
ctest --test-dir build -C Release --output-on-failure -R 'sf6_(bitstream|dxil|bound_arrays)'
```

[sf6]: https://github.com/seifhassine/REasy/blob/51336e71740970d350af1a2827ce82d8bdfaf2da/file_handlers/mmtr/profiles/re_engine_profiles.py#L311-L320
[prefix]: https://github.com/seifhassine/REasy/blob/51336e71740970d350af1a2827ce82d8bdfaf2da/file_handlers/mmtr/profiles/re_engine_profiles.py#L212-L249
[allocation]: https://github.com/seifhassine/REasy/blob/51336e71740970d350af1a2827ce82d8bdfaf2da/file_handlers/mdf/material_layout.py#L49-L72
[input]: https://github.com/seifhassine/REasy/blob/51336e71740970d350af1a2827ce82d8bdfaf2da/file_handlers/mmtr/profiles/re_engine_bindless_material.py#L314-L370
[element]: https://github.com/seifhassine/REasy/blob/51336e71740970d350af1a2827ce82d8bdfaf2da/native/fastdxiltext.cpp#L2643-L2678
[lane]: https://github.com/seifhassine/REasy/blob/51336e71740970d350af1a2827ce82d8bdfaf2da/native/fastdxiltext.cpp#L2758-L2765
[properties]: https://github.com/seifhassine/REasy/blob/51336e71740970d350af1a2827ce82d8bdfaf2da/file_handlers/mmtr/native_resource.py#L97-L124
[buffer]: https://github.com/seifhassine/REasy/blob/51336e71740970d350af1a2827ce82d8bdfaf2da/file_handlers/mmtr/profiles/re_engine_bindless_material.py#L656-L670
[workbench]: https://github.com/Monkeysama/MMTR-Workbench/blob/516a7822e715bfe607ae0b663642ea105afce3fd/mmtr_editor/material_usage.py#L271-L327
[pin]: https://github.com/microsoft/DirectXShaderCompiler/tree/b6a4228f970e6900a4caaf54e8ba95bf0d22f939
[container]: https://github.com/microsoft/DirectXShaderCompiler/blob/b6a4228f970e6900a4caaf54e8ba95bf0d22f939/include/dxc/DxilContainer/DxilContainer.h#L60-L123
[extent]: https://github.com/microsoft/DirectXShaderCompiler/blob/b6a4228f970e6900a4caaf54e8ba95bf0d22f939/lib/DxilContainer/DxilContainer.cpp#L48-L95
[abbr]: https://github.com/microsoft/DirectXShaderCompiler/blob/b6a4228f970e6900a4caaf54e8ba95bf0d22f939/include/llvm/Bitcode/BitCodes.h#L33-L103
[records]: https://github.com/microsoft/DirectXShaderCompiler/blob/b6a4228f970e6900a4caaf54e8ba95bf0d22f939/include/llvm/Bitcode/LLVMBitCodes.h#L25-L183
[call]: https://github.com/microsoft/DirectXShaderCompiler/blob/b6a4228f970e6900a4caaf54e8ba95bf0d22f939/lib/Bitcode/Reader/BitcodeReader.cpp#L4682-L4735
[integer]: https://github.com/microsoft/DirectXShaderCompiler/blob/b6a4228f970e6900a4caaf54e8ba95bf0d22f939/lib/Bitcode/Reader/BitcodeReader.cpp#L2400-L2408
[named]: https://github.com/microsoft/DirectXShaderCompiler/blob/b6a4228f970e6900a4caaf54e8ba95bf0d22f939/lib/Bitcode/Reader/BitcodeReader.cpp#L1988-L2012
[sig]: https://github.com/microsoft/DirectXShaderCompiler/blob/b6a4228f970e6900a4caaf54e8ba95bf0d22f939/lib/DXIL/DxilMetadataHelper.cpp#L585-L629
[srv]: https://github.com/microsoft/DirectXShaderCompiler/blob/b6a4228f970e6900a4caaf54e8ba95bf0d22f939/lib/DXIL/DxilMetadataHelper.cpp#L719-L792
[flags]: https://github.com/microsoft/DirectXShaderCompiler/blob/b6a4228f970e6900a4caaf54e8ba95bf0d22f939/include/dxc/DXIL/DxilResourceProperties.h#L23-L69
[kinds]: https://github.com/microsoft/DirectXShaderCompiler/blob/b6a4228f970e6900a4caaf54e8ba95bf0d22f939/include/dxc/DXIL/DxilConstants.h#L446-L462
[texture]: https://github.com/microsoft/DirectXShaderCompiler/blob/b6a4228f970e6900a4caaf54e8ba95bf0d22f939/docs/DXIL.rst#L1562-L1593
[raw]: https://github.com/microsoft/DirectXShaderCompiler/blob/b6a4228f970e6900a4caaf54e8ba95bf0d22f939/docs/DXIL.rst#L1762-L1785
[release]: https://github.com/microsoft/DirectXShaderCompiler/releases/tag/v1.10.2611
[binding]: https://github.com/microsoft/DirectXShaderCompiler/blob/b6a4228f970e6900a4caaf54e8ba95bf0d22f939/lib/DXIL/DxilResourceBinding.cpp#L41-L51
[upper]: https://github.com/microsoft/DirectXShaderCompiler/blob/b6a4228f970e6900a4caaf54e8ba95bf0d22f939/lib/DXIL/DxilResourceBase.cpp#L35-L50
[lowering]: https://github.com/microsoft/DirectXShaderCompiler/blob/b6a4228f970e6900a4caaf54e8ba95bf0d22f939/lib/HLSL/DxilCondenseResources.cpp#L2221-L2255
[srvprops]: https://github.com/microsoft/DirectXShaderCompiler/blob/b6a4228f970e6900a4caaf54e8ba95bf0d22f939/lib/DXIL/DxilMetadataHelper.cpp#L3074-L3125
[intervals]: https://github.com/microsoft/DirectXShaderCompiler/blob/b6a4228f970e6900a4caaf54e8ba95bf0d22f939/lib/DxilValidation/DxilValidation.cpp#L5395-L5445
[size]: https://github.com/microsoft/DirectXShaderCompiler/blob/b6a4228f970e6900a4caaf54e8ba95bf0d22f939/docs/DXIL.rst#L1367-L1397
[lookup]: https://github.com/seifhassine/REasy/blob/51336e71740970d350af1a2827ce82d8bdfaf2da/file_handlers/mmtr/profiles/re_engine_bindless_material.py#L68-L83
[reasytex]: https://github.com/seifhassine/REasy/blob/51336e71740970d350af1a2827ce82d8bdfaf2da/file_handlers/mmtr/profiles/re_engine_bindless_material.py#L433-L471
[wbtex]: https://github.com/Monkeysama/MMTR-Workbench/blob/516a7822e715bfe607ae0b663642ea105afce3fd/tests/test_material_textures.py#L20-L43
