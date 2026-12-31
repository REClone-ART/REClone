# Static SF6 material reads in PS 6.6

[Select a single pixel program](../development/CLI.md#trace-sf6-indirect-material-reads) during an [MMTR comparison](MMTR_MEMBER_INSPECTION.md). The native [trace](../../src/render/sf6_dxil.cpp) answers four distinct questions. Which material words does this program extract? Which of those positions correspond to slots in this row or level? What typed handles does it create from them? Which recognized instructions consume those handles?

## From slot to instruction

1. Select the MMTR pixel payload at index 5 from the inspected bytes. Resolve the pixel SRV named `BindlessBuffer` exactly once, with MMTR type 128 and an unambiguous stage register. In DXIL require a single structured SRV at that register in space zero with stride 16. An available name must agree. Stripped resource names are allowed. The instance stream is separate.
2. Resolve a noninterpolated unsigned 32-bit `MATERIALHANDLE` semantic with index zero. Check the logical element ID, relative row and column zero in `loadInput`. Elements can share a physical register. A different element in that register cannot substitute for the selected input.
3. For an aligned material base, follow the logical shift right by four and optional constant row displacement. Require the exact arena binding and a read-only structured annotation with first word 12, 524 or 780 and second word 16. Check the masked four-byte load and extracted lane. The material-relative byte offset is `16 * displacement + element_offset + 4 * lane`.
4. Look up this offset in the selected comparison. At 20 parameter bytes, a texture followed by one GPBF word occupies 20 and 24 directly, or 32 and 36 in a level redirecting both. Redirecting just the GPBF moves its word to 32. The optional descriptor index addresses the comparison list, whose entries retain original MDF ordinals. Shared names and baked words do not imply a slot.
5. Follow the extracted value unchanged into a resource heap handle or through the [bound array rule](#finite-srv-arrays). Preserve both annotation words. DXIL texture kinds 1, 2, 4, 5, 6 and 7 project to MMTR types 1 through 6 respectively for one to four 32-bit integer or float components. The raw read-only pair `(11, 0)` projects to 128. Compare slot class and any known declared type separately from the declaration's name match. A mismatch stays visible.
6. Attribute `textureLoad`, `rawBufferLoad`, `getDimensions`, [`calculateLOD`](#lod-queries), [`sample`](#implicit-mip-sampling), [`sampleBias`](#biased-sampling), [`sampleLevel`](#explicit-mip-sampling), [`sampleGrad`](#explicit-gradients), [`sampleCmp`](#comparison-sampling), [`sampleCmpLevelZero`](#level-zero-comparisons), [`textureGather` and `textureGatherCmp`](#texture-gathers) only through that annotated handle. Check the instruction and shape, including mip, coordinate and offset operands or raw mask and alignment. A query establishes no data load. A handle can have no recognized consumer. A material word can have no handle.
7. For each recognized load, sample or gather, follow [resource access checks](#resource-access-checks) back to the exact instruction result. The trace cannot determine tile residency.

## Finite SRV arrays

The arena and the indexed resource have different roles. For the arena, require a single stride property of 16 and a structured element occupying four 32-bit words. The reader computes widths once in type-table order. It accepts known integer and floating-point fields, vectors, arrays and nested records. Unknown widths leave the arena unresolved. A field at byte four read through lane zero can give the same material offset as lane one of a vector.

For the resource, match the [binding constant][binding] of `createHandleFromBinding` (opcode 217) against the entry's SRV metadata. The four fields are lower register, inclusive upper register, space and class. Require SRV class zero, a one-dimensional array with at least two elements, a count matching the LLVM extent and a checked [upper bound][upper] of `lower + (count - 1)`. The unbounded count marker is `UINT32_MAX`. The reader also declines to attribute a finite interval ending at that value. Overlapping SRV ranges in one space fail the trace. Adjacent ranges and identical ranges in different spaces are distinct.

[DXC adds the lower register][lowering] to the element index. At `t7` in space 3, four buffers occupy registers 7 through 10. Only a single addition of seven to the exact extracted word qualifies. At `t0` accept the word directly or an explicit addition of zero. Preserve the addition's position when present and the constant nonuniform flag in either case. Modified indices, unrelated inputs and use of the word as a byte address do not establish this chain. The static trace leaves the runtime element unknown.

The [SRV properties][srvprops] and both annotation words must agree. Require zero samples for the supported shapes. A raw buffer has a single `i32` field and no typed properties. Texture tag zero gives the component kind (4 signed, 5 unsigned, 9 float). The return type supplies the component count. In the generated DXC profile, a cube has only that field. The other five supported texture shapes include a second structure with one `i32` mip field. An array of `Texture2DArray` descriptors still needs a separate slice coordinate for a load.

When metadata and the binding disagree, a verified arena word can remain visible without an attributed handle. A handle can also exist without a matching MDF descriptor. The [generated controls](../../tests/cli/sf6_bound_arrays.py) exercise both cases, the same word feeding multiple handles, the same register in different spaces and size-only queries. C++ consumers should rebuild for the added `Sf6WordRead::bound_arrays` member. The original `Sf6HeapHandle` tag and the JSON `handles` list remain available.

## Explicit mip sampling

The [generated direct example](../../tests/fixtures/sf6_dxil/generate.py) reads lane 1 at byte 20. The word indexes nine textures at `t7..t15` in space zero. A separate `s0` handle is created before the word is read. In both `221102761` and `250109895`, the trace reports one `sampleLevel` on that texture, two zero coordinates, two zero offsets and LOD zero. The [redirected example](../../tests/cli/sf6_sample_level.py) reads byte 32 and uses texture space 3, sampler `s2` in space 4, offsets `[-8, 7]` and LOD 1.5. Only the selected level supplies the descriptor comparison. A different level can place a buffer at the same byte or leave the read unmatched.

The reader checks the [operation and types][sampletypes] of `dx.op.sampleLevel.f32` before following [the operands][sampleargs]. Argument 0 is opcode 62, 1 and 2 are the texture and sampler handles, 3–6 are float coordinates, 7–9 are integer offsets and 10 is the float LOD. The internal argument list starts at the texture. Resolve both annotated values from the actual call. Other calls may share a sampler, share a texture or use neither. Only a proven heap or bound texture with float component kind 9 and a separately verified ordinary sampler qualifies.

For finite samplers, check [metadata][samplermd] in resource list slot 3. Require ordered IDs, a typed variable, a name that may be stripped, a space, a lower register and a count. Keep the sampler and SRV intervals separate and reject overlaps within each class and space. For opcodes 60–63 require a scalar `SamplerState` or a matching finite one-dimensional array, mode zero, an empty property tail, class 3, exact bounds and annotation words [`(14, 0)`][samplerprops]. A fixed absolute register must lie in the declared interval. For a material index apply the [base-addition rule](#finite-srv-arrays) to the sampler independently and preserve its own nonuniform flag. Neither a shared register number nor matching names establish a link.

| Supported shape | DXIL kind | Active coordinates | Spatial offsets when present | Components per `sampleGrad` vector |
|---|---:|---:|---:|---:|
| 1D | 1 | 1 | 1 | 1 |
| 1D array | 6 | 2 | 1 | 1 |
| 2D | 2 | 2 | 2 | 2 |
| 2D array | 7 | 3 | 2 | 2 |
| 3D | 4 | 3 | 3 | 3 |
| Cube | 5 | 3 | 0 | 3 |

Use the [coordinate counts][samplecoords] and [offset counts][sampleoffsets] separately. An array slice is a coordinate. Cube directions have no offsets. Require defined active coordinates and LOD, and `undef` in unused slots. A present offset vector must contain exactly the spatial components, each a constant in [−8, 7]. [DXC lowers][offsetlower] omitted HLSL offsets to explicit spatial zeroes. Three `undef` operands instead produce an empty list. The [validator][offsetvalid] checks the first operand for absence and can accept an undefined X with a defined Y. REClone omits the operation for either partial vector to avoid discarding evidence.

Preserve [binary32 constants][floatconst] including negative or fractional LOD. Dynamic values remain unknown. Only a direct `i32` to `f32` bitcast of a verified extraction links a coordinate or the LOD to a material word. The trace records the input role and both instruction positions. Arithmetic and unrelated sources produce no such link. See the [JSON fields](../development/CLI.md#trace-sf6-indirect-material-reads). C++ callers should rebuild for the added `Sf6Operation::sample_level` member and update any structured bindings of that aggregate.

## Implicit mip sampling

`dx.op.sample.f32` and `dx.op.sampleLevel.f32` have [identical argument types][samplecalls]. Check the exact symbol and [opcode][samplecodes] together. For `Sample` (60), [argument 10][implicitargs] is an optional minimum LOD clamp. For `SampleLevel` (62) the same position requires a defined LOD. Both use the texture, sampler, coordinate and spatial offset checks above. The validator [checks derivatives][derivative] for `Sample`. Inspection cannot compute those derivatives, the chosen mip or the filtered value.

The [DXIL documentation][clampdefault] gives 0.0 as the default clamp. DXC's [SetClamp][setclamp] supplies `undef` for an omitted operand and [passes it through][lodlower]. In the [generated controls](../../tests/cli/sf6_sample.py), `implicit_direct` and `implicit_zero` both read byte 20, use `t7..t15` and `s0`, and encode two zero offsets. Only the latter encodes a zero clamp. Preserve that distinction with [`clamp_present`](../development/CLI.md#trace-sf6-indirect-material-reads). A defined dynamic clamp has no literal bits. Only a direct bitcast of a verified material word gives it a source. [REasy][reasycalls] groups sampling calls by prefix and identifies the texture handle. This alone cannot distinguish the final operands.

In `implicit_redirect`, the word at byte 32 indexes a texture array in space 3. The call uses offsets `[-8, 7]`, sampler `s2` in space 4 and clamp 1.5. For the same program in three family levels, that byte corresponds to a texture, a GPBF word or no descriptor. Retain the operation in all three traces and report the slot match separately. In `implicit_pair` the same texture is sampled with and without a clamp and with an explicit LOD. Preserve instruction order and each call's sampler. Exclude the unrelated fixed texture. C++ consumers should rebuild for the appended `Sf6Operation::sample` field and handle `Kind::Sample` separately.

## Biased sampling

The [`dx.op.sampleBias.f32` signature][biassig] has twelve arguments. Check [opcode 61][samplecodes] and the exact function type before following the same annotated texture, independent sampler, coordinates and offsets as `sample`. The last two [argument positions][biasargs] have different roles.

| Operation | Argument 10 | Argument 11 |
|---|---|---|
| `sample` (60) | Optional minimum LOD clamp | Absent |
| `sampleBias` (61) | Required bias to the implicit mip | Optional minimum LOD clamp |
| `sampleLevel` (62) | Required explicit LOD | Absent |
| [`sampleCmp` (64)](#comparison-sampling) | Required comparison value | Optional minimum LOD clamp |
| [`sampleCmpLevelZero` (65)](#level-zero-comparisons) | Required comparison value | Absent |

DXC [emits the bias before the clamp][biaslower]. The opcode occupies position zero in this table. REClone removes it when checking the call, so the two floats occupy indices 9 and 10 internally. A literal zero bias still identifies a biased sample. An omitted clamp remains `undef`. No value here gives the actual derivative or selected mip.

Use the [binary32 limits][biaslimits] −16.0 (`0xc1800000`) and 15.99 (`0x417fd70a`), inclusive. DXC [limits immediate HLSL biases][biasliteral] before emission. In `bias_heap`, the source specifies 16 and the trace preserves `0x417fd70a`. The reader never adjusts an encoded literal. It omits the operation for an undefined bias or a literal outside the finite interval, retaining the handle and other calls. A dynamic bias has unknown value and bits. The interval applies only to bias. In `bias_redirect`, bias −0.5 and clamp 32 survive all three descriptor comparisons at byte 32.

This attribution rule is deliberately stricter than [DXC validation][biasvalid]. At the pinned revision, DXV accepted a NaN bias and an uninitialized local lowered to `undef`. The compiler rejected `asfloat` constants one binary32 step past either endpoint. These are compiler observations, independent of which calls REClone attributes to a texture.

The [generated tests](../../tests/cli/sf6_sample_bias.py) exercise all six supported shapes, sampler selection, mixed call order and both suffixes. When one material bitcast supplies several arguments, `material_inputs` reports each role in argument order. In `bias_dynamic` the coordinate and bias share byte 16, while the clamp uses byte 28. Arithmetic does not establish a direct source. See the [JSON fields](../development/CLI.md#trace-sf6-indirect-material-reads).

C++ callers should rebuild and update structured bindings of `Sf6Sample` and `Sf6SampleInput`. Both implicit operations use `Sf6Operation::sample`. Only `Kind::SampleBias` has a bias operand, whose `bias_bits` is empty for a dynamic value. `Sf6SampleInput::operand` distinguishes coordinates, LOD, bias and clamp.

## Explicit gradients

For [opcode 63][samplecodes], `dx.op.sampleGrad.f32` takes [17 arguments][gradtype]. Positions 0–9 have the same types and roles as `sample`. The [accessors][gradargs] and [HLSL lowering][gradlower] place the gradient along screen X in positions 10–12, the gradient along screen Y in 13–15 and the optional minimum LOD clamp in 16. After removing the opcode the reader uses indices 9–11, 12–14 and 15 respectively. This call carries neither a bias nor an explicit LOD.

Use the [DXIL gradient table][gradshape] to determine the active lanes of each vector independently of offset count. In the [generated controls](../../tests/cli/sf6_sample_grad.py), a 2D array uses three coordinates and two lanes per gradient. A cube has no spatial offsets but uses all three lanes of each gradient. The [generic dimensions helper][graddims] returns two for a cube, so using it to size a cube gradient would lose the third component.

Require every active gradient lane to be defined and every [unused lane][gradpad] to be `undef`. This is a conservative attribution rule. The [validator dispatch][gradcheck] checks the handles, coordinates and offsets. DXV accepted four generated 2D programs in which one of the four active gradient components came from an uninitialized local lowered to `undef`. The reader omits such a call and preserves the verified handle and its other operations.

In `grad_direct`, the word at byte 20 selects a texture in `t7..t15`. Its gradients are `[0.25, -0.5]` and `[0.75, 1]`. In `grad_redirect`, byte 32 selects a texture in space 3, with sampler `s2` in space 4, offsets `[-8, 7]` and clamp 1.5. Changing the selected family level can change the slot match without changing those operands. Read the clamp from the final slot because [feature detection][gradclamp] treats zero and omission alike. Preserve literal binary32 bits for the gradients and clamp, including nonfinite values. Bias limits do not apply.

In `grad_dynamic`, one material bitcast supplies coordinate X, `ddx[0]` and the clamp. Another supplies `ddx[1]` and `ddy[0]`. The trace reports each use in argument order, leaving the arithmetic result in `ddy[1]` unattributed. See the [JSON fields](../development/CLI.md#trace-sf6-indirect-material-reads). These operands alone cannot identify the selected mip or filtered value.

C++ callers should rebuild and update structured bindings of `Sf6Sample` for the appended `ddx_bits` and `ddy_bits` vectors. `Kind::SampleGrad` uses `Sf6Operation::sample`. For `Operand::Ddx` and `Operand::Ddy`, `Sf6SampleInput::coordinate` carries the component index within that gradient.

## Comparison sampling

`dx.op.sampleCmp.f32` has the [same twelve argument types][cmptype] as `sampleBias`. Resolve the exact function name and [opcode 64][samplecodes] together. The [instruction][cmpargs] and [lowering][cmplower] put the required comparison value at position 10 and the optional minimum LOD clamp at 11, counting the opcode at zero. [DXC selects][cmpselect] the clamp separately and [emits `undef`][setclamp] when absent. A comparison value of zero is valid. The bias interval does not apply.

Verify the sampler independently of the texture. For [heap samplers](#sampler-descriptor-heaps) the annotation and selector identify the role. For finite samplers check the [binding](#explicit-mip-sampling), [metadata][samplermd] and both [annotation words][samplerprops] against the call. The generated structures each contain one `i32`. Arrays must also match the declared count.

| Operation | Element type | [Sampler mode][cmpkind] | [Properties][cmpflag] |
|---|---|---:|---|
| `sample`, `sampleBias`, `sampleLevel`, `sampleGrad`, `textureGather`, `calculateLOD` | `struct.SamplerState` | 0 | `(14, 0)` |
| `sampleCmp`, `sampleCmpLevelZero`, `textureGatherCmp` | `struct.SamplerComparisonState` | 1 | `(32782, 0)` |

Bit 15 in the first word marks comparison mode for kind 14. The [mixed fixture](../../tests/cli/sf6_sample_cmp.py) uses register `s0` for both kinds in separate spaces. Swapping the annotated sampler can invalidate one operation while preserving the other calls on the same texture. An undefined comparison value also leaves that call unattributed. An inconsistent opcode or operand type fails the requested trace.

The [validator][cmpcheck] checks derivatives for `sampleCmp`. The common comparison checks [exclude 3D textures][sampleclasses]. The reader recognizes 1D, 1D array, 2D, 2D array and cube float textures. A cube has three coordinates and no offsets. DXC also accepts cube arrays, which have no projection in this reader. The trace cannot establish the comparison function, the selected mip or a filtered result.

In `cmp_dynamic`, the word at byte 20 indexes the texture. Byte 24 indexes comparison samplers `s4..s7` in space 5. Direct bitcasts link byte 28 to the comparison value and byte 16 to coordinate X and the clamp. Preserve each role and any literal bits in the [report](../development/CLI.md#trace-sf6-indirect-material-reads). C++ callers should rebuild for the appended `Sf6Sample::compare_value_bits` field and update structured bindings. `Kind::SampleCmp` uses `Sf6Operation::sample` and `Operand::CompareValue` is scalar.

## Level-zero comparisons

[`SampleCmpLevelZero`][zeroHlsl] requests a comparison at mip level zero. Its [DXIL declaration][zeroShape] uses the same shapes and coordinate and offset rules as [`SampleCmp`](#comparison-sampling). Both require a verified comparison sampler. The [validator][zeroCheck] applies the comparison checks to both calls and checks implicit derivatives only for opcode 64. Static inspection cannot determine sampler state beyond the binding evidence, the hardware result or the actual resident mip.

Check [opcode 65][samplecodes], the exact `dx.op.sampleCmpLevelZero.f32` symbol and its [eleven argument types][zeroType]. The [accessors][zeroArgs] and [lowering][zeroLower] put the comparison reference last, at position 10 including the opcode. After removing the opcode the reader uses index 9. There is no separate LOD or clamp operand.

| Similar call | Distinguishing evidence |
|---|---|
| `sample` (60) and `sampleLevel` (62) | [Identical argument types][samplecalls], ordinary sampler, final clamp or LOD |
| `sampleCmp` (64) | [Twelve arguments][cmptype], with a clamp slot after the reference even when unused |
| `textureGatherCmp` (74) | [Identical argument types][gatherCmpType], but position 9 selects a [channel][gatherCmpArgs]. See [texture gathers](#texture-gathers). |
| `sampleCmpLevel` (224) | [Shader model 6.7][cmpLevelVersion] adds a [separate LOD][cmpLevelArgs]. Even literal zero in this slot leaves opcode 224 outside the PS 6.6 reader. |

In [`cmp_zero_pair`](../../tests/fixtures/sf6_dxil/generate.py), the same texture receives a level-zero comparison with reference zero, an implicit comparison with both reference and clamp zero, an ordinary sample, an explicit LOD zero and another level-zero comparison with reference 32. The [native test](../../tests/render/sf6_sampling.cpp) checks these values before JSON conversion. C++ consumers should handle `Kind::SampleCmpLevelZero` in exhaustive switches. The operation uses `Sf6Operation::sample`, with `clamp_present` false and `clamp_bits` empty. The [CLI](../development/CLI.md#trace-sf6-indirect-material-reads) omits all LOD and clamp fields.

The [generated CLI tests](../../tests/cli/sf6_sample_cmp_level_zero.py) cover shared reference inputs, offsets, sampler mismatches and invalid calls. In `cmp_zero_dynamic` the same material word at byte 28 provides the reference for two calls and coordinate X for the second. Preserve each direct bitcast use exactly once. Arithmetic alone establishes no direct source.

In separate compiler probes, DXV accepted a reference lowered to `undef` and a 2D offset with an undefined first component and a defined second component. REClone requires a defined reference and either a complete offset vector or none. It leaves an incomplete call unattributed while preserving its texture and neighboring operations. A mismatched opcode or signature fails the trace.

## Texture gathers

The reader follows [`textureGather`][gatherArgs] (73) and [`textureGatherCmp`][gatherCmpArgs] (74) on annotated heap textures and finite bound arrays. Both operations select a channel. Check the [declaration and return type][gatherTypes], exact intrinsic name and opcode together. A `.f32` call requires component kind 9 and a `.i32` call requires signed kind 4 or unsigned kind 5. Both overloads of opcode 74 take a float reference. The [sampler checks](#comparison-sampling) apply independently to each operation.

| Argument including opcode at zero | `textureGather` | `textureGatherCmp` |
|---|---|---|
| 1, 2 | Texture, ordinary sampler | Texture, comparison sampler |
| 3–6 | Active coordinates, then `undef` | Same |
| 7, 8 | Spatial offset pair or both `undef` | Same |
| 9 | Constant channel 0–3 | Same |
| 10 | Absent | Required comparison reference |

The [channel mapping][gatherChannels] is red, green, blue and alpha in order. Plain `Gather` and `GatherCmp` select red. The selector is independent of the texture's component count. For example, the [integer fixture](../../tests/cli/sf6_gather.py) selects alpha on a signed scalar texture. The trace preserves that selection without predicting the result. A dynamic, undefined or out-of-range channel leaves the call unattributed.

The pinned [index constant][gatherConflict] gives 11 for the reference. The [instruction accessors][gatherCmpArgs], [lowering][gatherLower], eleven-argument declaration and generated calls all put it at 10. After removing the opcode the reader uses index 9. In `gather_pair`, opcode 65 has the same argument types as the float comparison gather. Its third integer after the coordinates is a spatial offset. Only the gather reports a channel. Neither operation carries a clamp or an explicit LOD.

| [Texture shape][gatherShapes] | DXIL kind | MMTR type | Coordinates | Offsets |
|---|---:|---:|---|---|
| 2D | 2 | 2 | X, Y | None or X, Y |
| 2D array | 7 | 6 | X, Y, slice | None or X, Y |
| Cube | 5 | 4 | X, Y, Z | None |

DXC also supports cube arrays, which have no projection in this profile. Require every active coordinate and reject extra components. The [validator][gatherValidation] checks for a missing second offset when the first is present. Generated controls also passed DXV with only the second offset defined. REClone requires a complete pair or none. Incomplete operands or a sampler mismatch leave the verified handle and neighboring operations intact. An inconsistent signature or opcode fails the requested trace.

Gather offsets can be dynamic. Record signed 32-bit literals including the extremes without applying the sample offset bound. Preserve omitted offsets separately from explicit zeros. A direct integer extraction supplies an `offset_inputs` entry. Arithmetic and [numeric conversions][gatherCast] from `f32` to `i32` ([`FPToUI` and `FPToSI`][gatherCastIds]) give dynamic values without a direct source. A direct bitcast to a float coordinate or comparison reference still uses `material_inputs`. In `gather_dynamic`, the word at byte 28 serves both as the Y offset and as the comparison reference of the first call.

A [four-offset expression][gatherMulti] can produce four DXIL calls. Preserve their instruction order and each offset pair. The [native API](../../include/reclone/render/sf6_dxil.hpp) stores these operations in `Sf6Operation::gather`. Rebuild consumers and update exhaustive switches and structured bindings for the two added kinds and trailing member. See the [CLI fields](../development/CLI.md#trace-sf6-indirect-material-reads) and [native tests](../../tests/render/sf6_sampling.cpp).

## Resource access checks

A check asks whether a particular resource access reached mapped tiles. Static inspection identifies the question and its source. The encoded program does not supply the runtime answer.

For the supported PS 6.6 [scalar resource results][statusResult], fields 0 through 3 are data and [field 4][statusLane] is an `i32` status. This applies to both `dx.types.ResRet.f32` and `dx.types.ResRet.i32`. The separate vector return layout with status at index 1 lies outside this profile.

1. Match the exact [intrinsic name][statusOp] and [signature][statusSignature] `i1 @dx.op.checkAccessFullyMapped.i32(i32 71, i32 %status)`. The [instruction][statusArgs] has two arguments including the opcode.
2. Follow the second argument to a direct, single-index `extractvalue` of field 4 from a resource call. The [validator][statusValidation] requires the last field of a resource result. An ordinary integer lane, a dimension, a constant or an arithmetic expression cannot supply it. An invalid check fails the requested trace. Inspection without `--trace-ps` stays available.
3. Group checks by the value ID of the producing call. Attach each group only to its own attributed load, sample or gather. The positions in `Sf6Operation::access_checks` identify the extraction and the check in MMTR-relative bits. Preserve check instruction order, including repeated uses of one extraction and separate extractions from one result. A check on the material arena or a fixed texture does not transfer to a later material access.
4. Only the direct status check establishes the link. The reader accepts [zero extension or unsigned conversion][gatherCastIds] of the boolean result to `i32` or `f32` respectively. A [scalar select][statusSelect] can use it with matching `i32` or `f32` arms. These consumers keep their value IDs. The trace never chooses an arm or evaluates a boolean. Rebuild consumers of the C++ aggregate and update structured bindings for the trailing vector.

The [compiler][statusLower] can emit opcode 71 for a live status output even when the HLSL source does not name `CheckAccessFullyMapped`. The [HLSL intrinsic][statusHlsl] then converts the status to a boolean. In 23 generated pairs, converting the status directly to a float produced the same bytes as checking it first. An unused status can disappear. The [tiled-resources feature flag][statusFlag] also covers LOD clamps. Neither the flag nor a source spelling is sufficient evidence of a check.

The [generated tests](../../tests/cli/sf6_access_status.py) exercise all six sampling modes, both gather kinds, texture loads and raw buffer loads. In `status_multi`, [four gathers][gatherMulti] precede the status extraction. Only the first supplies it. Moving that extraction to the third result moves its check. In `status_mixed`, two material loads have a status check and the intervening material load has none. A separate fixed-texture check stays outside the material trace. The [native tests](../../tests/render/sf6_sampling.cpp) also verify positions in a payload with a nonzero file offset.

## LOD queries

The [opcode][queryId], [signature][queryType] and [operand indices][queryArgs] identify `dx.op.calculateLOD.f32`. Argument 0 is `i32 81`, followed by two handles (texture then sampler), three `f32` coordinate slots and an `i1` flag. The scalar result is `f32` even for signed and unsigned integer textures. It has no status lane. [HLSL lowering][queryLower] sets the flag for `CalculateLevelOfDetail` and clears it for `CalculateLevelOfDetailUnclamped`. The flag selects the query mode. Derivatives and the resulting mip remain unknown.

| Texture | DXIL resource kinds | Required values | Required `undef` |
|---|---|---|---|
| 1D and 1D array | 1, 6 | x | y, z |
| 2D and 2D array | 2, 7 | x, y | z |
| 3D and cube | 4, 5 | x, y, z | None |

The [coordinate count][queryShape] excludes the array slice. The [validator][queryLanes] requires exactly those active slots. Cube arrays (kind 9) also use three coordinates in DXC, but lack a supported MMTR projection here. The [DXIL description][queryDoc] gives a normalized interval. Generated calls with negative coordinates also validate. Preserve finite literals as binary32 bits without normalizing them.

The reader follows the annotated texture to a material word through the resource heap or a finite SRV array. It accepts component tags 4, 5 and 9 and independently verifies an ordinary sampler (properties `(14, 0)`). The [sampler rules][queryValidation] permit comparison samplers in newer shader models. PS 6.6 excludes them. Raw buffers and missing binding evidence yield no attributed query. DXV accepted both `undef` and a dynamic `i1` in textual controls. REClone omits the query unless the flag is constant. Malformed declarations, call types and opcode mismatches fail the requested trace.

In [`lod_mixed`](../../tests/cli/sf6_calculate_lod.py), the first of two queries feeds `sampleLevel`. Match the exact result ID to the earlier query's MMTR bit position, even across intervening calls. An untraced query or a computed mip gets no link. [Native checks](../../tests/render/sf6_sampling.cpp) also cover a nonzero payload offset. Rebuild consumers of `Sf6Operation` and `Sf6SampleLevel` and update structured bindings for their new trailing members.

## Resource heap index flags

`--trace-resource-heap` reports the last `i1` operand of [opcode 218][heapArgs81] on each recognized resource heap handle. Require a direct material word as the index, a literal false heap selector, a literal nonuniform operand and a suitable texture or raw buffer annotation. Check [entry flag 30][heapFlags81] and [SFI0 bit 25][resourceMask82] for the selected program. The [compiler records the heap kind][resourceFlags82] separately from the [nonuniform marking][heapLower81].

| Evidence | Result in `word_reads[].handles[]` |
|---|---|
| Both resource bits present and the option selected | `non_uniform` is exactly `true` or `false` |
| Option off, or a required declaration missing or ambiguous | Preserve the existing handle and omit the field |
| Unknown selector or flag, modified index or unsupported annotation | No handle for that path |
| Malformed call signature or invalid reference | Reject the selected trace |

The [CLI controls](../../tests/cli/sf6_resource_heap.py) distinguish a shared index from a shared creation. In `resource_shared`, DXC emits a single creation at bit 17453 of the pixel payload, then separate texture and buffer annotations at bits 17547 and 17635. Both report `true` even though only one HLSL expression marks the index. Two distinct creations can instead consume the same word with opposite flags. Neither the material slot nor the sampler supplies this value. The [HLSL rule][heapSpec81] concerns indexing across lanes. Static inspection cannot observe runtime divergence.

C++ callers can pass `Sf6TraceOptions{.resource_heap = true}` to [`trace_sf6_dxil`](../../include/reclone/render/sf6_dxil.hpp). Test `Sf6HeapHandle::non_uniform.has_value()` before reading the flag. `Sf6BoundArray::non_uniform` retains the finite binding operand, and its nested handle leaves the optional field empty. Rebuild consumers for the new trailing members. Combine with `.sampler_heap = true` to trace both roles independently.

[resourceFlags82]: https://github.com/microsoft/DirectXShaderCompiler/blob/b6a4228f970e6900a4caaf54e8ba95bf0d22f939/lib/DXIL/DxilShaderFlags.cpp#L699-L714
[resourceMask82]: https://github.com/microsoft/DirectXShaderCompiler/blob/b6a4228f970e6900a4caaf54e8ba95bf0d22f939/include/dxc/DXIL/DxilConstants.h#L2311-L2312

## Sampler descriptor heaps

The default trace still requires a finite sampler. With `--trace-sampler-heap`, the same sample, gather and LOD checks can also use a verified sampler heap binding. The texture must still come from a tracked material word. The sampler can be independent of that word.

1. Follow the sampler argument back through its own annotation. Check [the signature][heapSig81] and [operand order][heapArgs81] of `dx.op.createHandleFromHeap(i32 218, i32 index, i1 samplerHeap, i1 nonUniformIndex)`. Require a literal true selector for a sampler and false for a resource. Preserve the [emitted nonuniform operand][heapLower81] as a boolean. Unknown flags do not establish a binding.
2. Require [kind 14 and the comparison bit][heapProps81] to agree with the consumer. The annotation must be `(32782, 0)` for `sampleCmp`, `sampleCmpLevelZero` and `textureGatherCmp`, or `(14, 0)` for the other supported consumers. A single creation can feed multiple annotations. Check the actual one on each call.
3. Accept the unsigned bits of a literal `i32` or the exact result of a tracked material extraction. A computed index, even an explicit addition of zero, supplies no direct link. A heap has no register base. The [finite array rule](#finite-srv-arrays) still applies independently when the texture uses a bound array.

Check two independent [flag encodings][heapFlags81]. In the selected entry's fifth field, read [property tag 0][heapTag81] once as an `i32` paired with [an `i64` flags value][heapValue81]. In the DXBC directory, accept one [`SFI0` part][heapPart81] with an eight-byte little-endian [feature mask][heapMask81]. Test the relevant bits without requiring unrelated flags to be zero.

| Handle involved in the new operation | Entry bit | SFI0 bit |
|---|---:|---:|
| Sampler heap | 31 | 26 |
| Resource heap texture | 30 | 25 |

A finite texture needs only the sampler pair. With both heaps, require both pairs. Missing or ambiguous feature evidence leaves the operation out. A malformed container or an invalid module reference still fails the trace. In [`heap_samp_dual`](../../tests/cli/sf6_sampler_heap.py), removing the resource flag drops the query and explicit sample on the heap texture while preserving a sample on the bound array. With both pairs present, the query feeds `sampleLevel` and that sample has an access check. In `heap_samp_redirect`, the texture and sampler use byte 32. Only the finite texture has a base addition.

The [HLSL rules][heapSpec81] restrict which heap can supply each type. In separate generated controls, the pinned DXC and DXV accepted three assignments using the wrong heap. DXV accepted textual variants with dynamic or undefined nonuniform flags but rejected all 12 substitutions between the four combinations of feature bits. The trace requires positive evidence for each role even when a tool accepts the input. It cannot verify the root signature, descriptor contents or runtime index range.

C++ callers can pass `Sf6TraceOptions{.sampler_heap = true}` as the fourth argument to [`trace_sf6_dxil`](../../include/reclone/render/sf6_dxil.hpp). The three-argument overload retains finite sampler behavior. Rebuild consumers for the new trailing `Sf6SamplerBinding::heap` member. When present, use its `comparison` and `index` fields, or `material_index` for a dynamic index. Ignore the finite register range in that case.

[heapSig81]: https://github.com/microsoft/DirectXShaderCompiler/blob/b6a4228f970e6900a4caaf54e8ba95bf0d22f939/lib/DXIL/DxilOperations.cpp#L6164-L6170
[heapArgs81]: https://github.com/microsoft/DirectXShaderCompiler/blob/b6a4228f970e6900a4caaf54e8ba95bf0d22f939/include/dxc/DXIL/DxilInstructions.h#L7746-L7794
[heapLower81]: https://github.com/microsoft/DirectXShaderCompiler/blob/b6a4228f970e6900a4caaf54e8ba95bf0d22f939/lib/HLSL/DxilCondenseResources.cpp#L2809-L2828
[heapProps81]: https://github.com/microsoft/DirectXShaderCompiler/blob/b6a4228f970e6900a4caaf54e8ba95bf0d22f939/lib/DXIL/DxilResourceProperties.cpp#L210-L217
[heapFlags81]: https://github.com/microsoft/DirectXShaderCompiler/blob/b6a4228f970e6900a4caaf54e8ba95bf0d22f939/docs/DXIL.rst#L554-L555
[heapTag81]: https://github.com/microsoft/DirectXShaderCompiler/blob/b6a4228f970e6900a4caaf54e8ba95bf0d22f939/include/dxc/DXIL/DxilMetadataHelper.h#L299-L299
[heapValue81]: https://github.com/microsoft/DirectXShaderCompiler/blob/b6a4228f970e6900a4caaf54e8ba95bf0d22f939/lib/DXIL/DxilMetadataHelper.cpp#L1586-L1589
[heapPart81]: https://github.com/microsoft/DirectXShaderCompiler/blob/b6a4228f970e6900a4caaf54e8ba95bf0d22f939/lib/DxilContainer/DxilContainerAssembler.cpp#L2649-L2653
[heapMask81]: https://github.com/microsoft/DirectXShaderCompiler/blob/b6a4228f970e6900a4caaf54e8ba95bf0d22f939/include/dxc/DXIL/DxilConstants.h#L2311-L2312
[heapSpec81]: https://microsoft.github.io/DirectX-Specs/d3d/HLSL_SM_6_6_DynamicResources.html#resourcedescriptorheap-and-samplerdescriptorheap

## Evidence and disagreements

The [SF6 profile][sf6] and [default prefix][prefix] inform the selected path. [REasy's allocation][allocation] distinguishes direct and redirected placement. Its [input recognition][input], [element addressing][element], [lane extraction][lane] and [property decoder][properties] cover more patterns than this reader. The [buffer search][buffer] can recognize an annotation without proving a load. Both the [REasy heap search][heapSearch82] and the [Workbench texture check][heapWorkbench82] accept either literal nonuniform operand for resource handles. [MMTR-Workbench][workbench] can count a word read and has incomplete redirected handling. The tools share ancestry. This review keeps their observations separate and leaves game behavior unverified.

The container and bitcode references are pinned to [DirectXShaderCompiler v1.10.2611][pin]. See the [license and source scope](UPSTREAM_SOURCE_MANIFEST.md#sf6-indirect-material-reads).

| Reader | Pinned evidence |
|---|---|
| [Container and bitstream](../../src/resource/dxil_bitstream.cpp) | [Directory and program structures][container], [extent checks][extent], [abbreviations][abbr] and [record IDs][records] |
| [Module](../../src/resource/dxil_module.cpp) and [types](../../src/resource/dxil_types.cpp) | [Explicit call types][call], [integer constants][integer] and [named metadata][named] |
| [Metadata](../../src/resource/dxil_metadata.cpp) | [Signature elements][sig], [SRV records][srv], [resource flags][flags] and [resource kinds][kinds] |
| [Consumers](../../src/render/sf6_dxil.cpp) | [Texture loads][texture] and [raw buffer loads][raw] |
| Bound arrays | [Binding fields][binding], [count sentinel][upper], [absolute index and flag][lowering], [range and sample checks][intervals] and [size queries][size] |
| Implicit mip | [Opcode][samplecodes], [operands][implicitargs], [unused clamp][setclamp] and [derivative check][derivative] |
| Biased sampling | [Typed operation][biastype], [argument order][biasargs], [lowering][biaslower] and [immediate limits][biaslimits] |
| Explicit mip | [Signature][samplelevel], [sampler fields][samplerfields], [resource classes and component checks][sampleclasses] and [LOD lowering][lodlower] |
| Explicit gradients | [Vector widths][gradshape], [argument order][gradargs], [unused lanes][gradpad] and [validator dispatch][gradcheck] |
| Comparison sampling | [Sampler mode][cmpkind], [annotation bit][cmpflag], [argument order][cmpargs] and [derivative check][cmpcheck] |
| Level-zero comparisons | [Shapes][zeroShape], [argument order][zeroArgs], [lowering][zeroLower] and [comparison checks][zeroCheck] |
| Texture gathers | [Argument types][gatherTypes], [comparison reference][gatherCmpArgs], [four offsets][gatherMulti] and [validator checks][gatherValidation] |
| LOD queries | [Instruction][queryArgs], [lowering][queryLower], [coordinate slots][queryLanes] and [sampler checks][queryValidation] |
| Resource access checks | [Status extraction][statusLower], [loads][statusLoad], [samples][statusHlsl], [gathers][gatherMulti] and [validation][statusValidation] |

[REasy's lookup][lookup] compares the class, space and lower register. Its [texture path][reasytex] handles zero additions. The [Workbench example][wbtex] uses an unbounded range and another material source. Neither establishes the nonzero-base rule above. That rule follows the pinned compiler and generated controls.

## Bounds and interpretation

The 32 MiB MMTR limit still applies. Require a DXBC 1.0 directory with at most 64 contiguous parts in order and one PS 6.6 DXIL 1.6 program. Read bitcode only from that program. Ignore reflection in `STAT`. The container digest and MMTR cache keys remain opaque. The reader accepts a restricted version-one module with a single straight-line entry. It checks record boundaries, operand types, relative value references and relevant metadata. Full DXIL validation is outside this scope.

Local budgets include nesting depth 8, 1,024 blocks, 1,024 abbreviation definitions, 65,536 records, 1,048,576 operands and 4,096 types. Pixel inputs are bounded by 128 elements and 32 four-column registers. At most 1,024 SRVs and 1,024 sampler entries are inspected. Invalid framing and unsupported module forms fail the request. Missing evidence for a sample, gather or LOD query leaves the verified texture handle and its other operations intact.

Unbounded and multidimensional descriptor arrays, modified heap indices, arbitrary control flow, cube arrays, half and normalized sampling, comparison variants beyond opcodes 64, 65 and 74, raw gathers (223), actual tile residency, active permutation choice, execution, editing and retail validation remain open.

## Reproduce the generated controls

The [fixture generator](../../tests/fixtures/sf6_dxil/generate.py) compiles 117 original HLSL programs with `-T ps_6_6 -E main -HV 2021 -O3 -Qstrip_reflect`. The [Windows release][release] archive `dxc_2026_11_26.zip` has SHA-256 `c3a3a2ae487b80907671eb2b141749a875fe316f50de228d1bf20eb96374f113`. The [Linux archive][linuxdxc] `linux_dxc_2026_11_25.x86_x64.tar.gz` has SHA-256 `71ee050836a94a9086dd8dfae37c7aa82e7bec55743f4601c3c38d6fb648f005`. The first command validates each result and compares bytes. Routine [bitstream](../../tests/resource/dxil_bitstream.cpp) and [CLI](../../tests/cli/sf6_dxil.py) tests use the checked-in fixtures without DXC, game data or a GPU.

```sh
python tests/fixtures/sf6_dxil/generate.py PATH_TO_DXC PATH_TO_DXV
ctest --test-dir build -C Release --output-on-failure -R 'sf6_(bitstream|dxil|bound_arrays|sampling|sample.*|gather|access_status|calculate_lod|sampler_heap|resource_heap)_'
```

[heapSearch82]: https://github.com/seifhassine/REasy/blob/51336e71740970d350af1a2827ce82d8bdfaf2da/native/fastdxiltext.cpp#L2201-L2208
[heapWorkbench82]: https://github.com/Monkeysama/MMTR-Workbench/blob/516a7822e715bfe607ae0b663642ea105afce3fd/mmtr_editor/material_textures.py#L72-L82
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
[linuxdxc]: https://github.com/microsoft/DirectXShaderCompiler/releases/download/v1.10.2611/linux_dxc_2026_11_25.x86_x64.tar.gz
[binding]: https://github.com/microsoft/DirectXShaderCompiler/blob/b6a4228f970e6900a4caaf54e8ba95bf0d22f939/lib/DXIL/DxilResourceBinding.cpp#L41-L51
[upper]: https://github.com/microsoft/DirectXShaderCompiler/blob/b6a4228f970e6900a4caaf54e8ba95bf0d22f939/lib/DXIL/DxilResourceBase.cpp#L35-L50
[lowering]: https://github.com/microsoft/DirectXShaderCompiler/blob/b6a4228f970e6900a4caaf54e8ba95bf0d22f939/lib/HLSL/DxilCondenseResources.cpp#L2221-L2255
[srvprops]: https://github.com/microsoft/DirectXShaderCompiler/blob/b6a4228f970e6900a4caaf54e8ba95bf0d22f939/lib/DXIL/DxilMetadataHelper.cpp#L3074-L3125
[intervals]: https://github.com/microsoft/DirectXShaderCompiler/blob/b6a4228f970e6900a4caaf54e8ba95bf0d22f939/lib/DxilValidation/DxilValidation.cpp#L5395-L5445
[size]: https://github.com/microsoft/DirectXShaderCompiler/blob/b6a4228f970e6900a4caaf54e8ba95bf0d22f939/docs/DXIL.rst#L1367-L1397
[lookup]: https://github.com/seifhassine/REasy/blob/51336e71740970d350af1a2827ce82d8bdfaf2da/file_handlers/mmtr/profiles/re_engine_bindless_material.py#L68-L83
[reasytex]: https://github.com/seifhassine/REasy/blob/51336e71740970d350af1a2827ce82d8bdfaf2da/file_handlers/mmtr/profiles/re_engine_bindless_material.py#L433-L471
[wbtex]: https://github.com/Monkeysama/MMTR-Workbench/blob/516a7822e715bfe607ae0b663642ea105afce3fd/tests/test_material_textures.py#L20-L43
[sampletypes]: https://github.com/microsoft/DirectXShaderCompiler/blob/b6a4228f970e6900a4caaf54e8ba95bf0d22f939/lib/DXIL/DxilOperations.cpp#L5055-L5068
[sampleargs]: https://github.com/microsoft/DirectXShaderCompiler/blob/b6a4228f970e6900a4caaf54e8ba95bf0d22f939/include/dxc/DXIL/DxilInstructions.h#L2626-L2676
[samplermd]: https://github.com/microsoft/DirectXShaderCompiler/blob/b6a4228f970e6900a4caaf54e8ba95bf0d22f939/lib/DXIL/DxilMetadataHelper.cpp#L2492-L2528
[samplerprops]: https://github.com/microsoft/DirectXShaderCompiler/blob/b6a4228f970e6900a4caaf54e8ba95bf0d22f939/lib/DXIL/DxilResourceProperties.cpp#L158-L217
[samplecoords]: https://github.com/microsoft/DirectXShaderCompiler/blob/b6a4228f970e6900a4caaf54e8ba95bf0d22f939/lib/DXIL/DxilResource.cpp#L153-L180
[sampleoffsets]: https://github.com/microsoft/DirectXShaderCompiler/blob/b6a4228f970e6900a4caaf54e8ba95bf0d22f939/lib/DXIL/DxilResource.cpp#L240-L267
[offsetlower]: https://github.com/microsoft/DirectXShaderCompiler/blob/b6a4228f970e6900a4caaf54e8ba95bf0d22f939/lib/HLSL/HLOperationLower.cpp#L3262-L3292
[offsetvalid]: https://github.com/microsoft/DirectXShaderCompiler/blob/b6a4228f970e6900a4caaf54e8ba95bf0d22f939/lib/DxilValidation/DxilValidation.cpp#L364-L404
[floatconst]: https://github.com/microsoft/DirectXShaderCompiler/blob/b6a4228f970e6900a4caaf54e8ba95bf0d22f939/lib/Bitcode/Reader/BitcodeReader.cpp#L2538-L2578
[samplelevel]: https://github.com/microsoft/DirectXShaderCompiler/blob/b6a4228f970e6900a4caaf54e8ba95bf0d22f939/docs/DXIL.rst#L1452-L1470
[samplerfields]: https://github.com/microsoft/DirectXShaderCompiler/blob/b6a4228f970e6900a4caaf54e8ba95bf0d22f939/include/dxc/DXIL/DxilMetadataHelper.h#L225-L229
[sampleclasses]: https://github.com/microsoft/DirectXShaderCompiler/blob/b6a4228f970e6900a4caaf54e8ba95bf0d22f939/lib/DxilValidation/DxilValidation.cpp#L416-L484
[lodlower]: https://github.com/microsoft/DirectXShaderCompiler/blob/b6a4228f970e6900a4caaf54e8ba95bf0d22f939/lib/HLSL/HLOperationLower.cpp#L3550-L3574
[samplecodes]: https://github.com/microsoft/DirectXShaderCompiler/blob/b6a4228f970e6900a4caaf54e8ba95bf0d22f939/include/dxc/DXIL/DxilConstants.h#L1032-L1043
[samplecalls]: https://github.com/microsoft/DirectXShaderCompiler/blob/b6a4228f970e6900a4caaf54e8ba95bf0d22f939/lib/DXIL/DxilOperations.cpp#L5026-L5068
[implicitargs]: https://github.com/microsoft/DirectXShaderCompiler/blob/b6a4228f970e6900a4caaf54e8ba95bf0d22f939/include/dxc/DXIL/DxilInstructions.h#L2516-L2565
[clampdefault]: https://github.com/microsoft/DirectXShaderCompiler/blob/b6a4228f970e6900a4caaf54e8ba95bf0d22f939/docs/DXIL.rst#L1269-L1271
[setclamp]: https://github.com/microsoft/DirectXShaderCompiler/blob/b6a4228f970e6900a4caaf54e8ba95bf0d22f939/lib/HLSL/HLOperationLower.cpp#L3313-L3321
[derivative]: https://github.com/microsoft/DirectXShaderCompiler/blob/b6a4228f970e6900a4caaf54e8ba95bf0d22f939/lib/DxilValidation/DxilValidation.cpp#L2435-L2444
[reasycalls]: https://github.com/seifhassine/REasy/blob/51336e71740970d350af1a2827ce82d8bdfaf2da/native/fastdxiltext.cpp#L1398-L1405
[biassig]: https://github.com/microsoft/DirectXShaderCompiler/blob/b6a4228f970e6900a4caaf54e8ba95bf0d22f939/docs/DXIL.rst#L1430-L1450
[biastype]: https://github.com/microsoft/DirectXShaderCompiler/blob/b6a4228f970e6900a4caaf54e8ba95bf0d22f939/lib/DXIL/DxilOperations.cpp#L5040-L5054
[biasargs]: https://github.com/microsoft/DirectXShaderCompiler/blob/b6a4228f970e6900a4caaf54e8ba95bf0d22f939/include/dxc/DXIL/DxilInstructions.h#L2570-L2623
[biaslimits]: https://github.com/microsoft/DirectXShaderCompiler/blob/b6a4228f970e6900a4caaf54e8ba95bf0d22f939/include/dxc/DXIL/DxilConstants.h#L163-L164
[biasliteral]: https://github.com/microsoft/DirectXShaderCompiler/blob/b6a4228f970e6900a4caaf54e8ba95bf0d22f939/lib/HLSL/HLOperationLower.cpp#L3293-L3304
[biaslower]: https://github.com/microsoft/DirectXShaderCompiler/blob/b6a4228f970e6900a4caaf54e8ba95bf0d22f939/lib/HLSL/HLOperationLower.cpp#L3591-L3604
[biasvalid]: https://github.com/microsoft/DirectXShaderCompiler/blob/b6a4228f970e6900a4caaf54e8ba95bf0d22f939/lib/DxilValidation/DxilValidation.cpp#L2475-L2496
[gradtype]: https://github.com/microsoft/DirectXShaderCompiler/blob/b6a4228f970e6900a4caaf54e8ba95bf0d22f939/lib/DXIL/DxilOperations.cpp#L5069-L5088
[gradargs]: https://github.com/microsoft/DirectXShaderCompiler/blob/b6a4228f970e6900a4caaf54e8ba95bf0d22f939/include/dxc/DXIL/DxilInstructions.h#L2680-L2748
[gradlower]: https://github.com/microsoft/DirectXShaderCompiler/blob/b6a4228f970e6900a4caaf54e8ba95bf0d22f939/lib/HLSL/HLOperationLower.cpp#L3575-L3590
[gradshape]: https://github.com/microsoft/DirectXShaderCompiler/blob/b6a4228f970e6900a4caaf54e8ba95bf0d22f939/docs/DXIL.rst#L1473-L1508
[graddims]: https://github.com/microsoft/DirectXShaderCompiler/blob/b6a4228f970e6900a4caaf54e8ba95bf0d22f939/lib/DXIL/DxilResource.cpp#L182-L238
[gradpad]: https://github.com/microsoft/DirectXShaderCompiler/blob/b6a4228f970e6900a4caaf54e8ba95bf0d22f939/lib/HLSL/HLOperationLower.cpp#L3325-L3340
[gradcheck]: https://github.com/microsoft/DirectXShaderCompiler/blob/b6a4228f970e6900a4caaf54e8ba95bf0d22f939/lib/DxilValidation/DxilValidation.cpp#L2519-L2527
[gradclamp]: https://github.com/microsoft/DirectXShaderCompiler/blob/b6a4228f970e6900a4caaf54e8ba95bf0d22f939/lib/DXIL/DxilShaderFlags.cpp#L388-L393
[cmptype]: https://github.com/microsoft/DirectXShaderCompiler/blob/b6a4228f970e6900a4caaf54e8ba95bf0d22f939/lib/DXIL/DxilOperations.cpp#L5089-L5103
[cmpargs]: https://github.com/microsoft/DirectXShaderCompiler/blob/b6a4228f970e6900a4caaf54e8ba95bf0d22f939/include/dxc/DXIL/DxilInstructions.h#L2752-L2781
[cmpkind]: https://github.com/microsoft/DirectXShaderCompiler/blob/b6a4228f970e6900a4caaf54e8ba95bf0d22f939/include/dxc/DXIL/DxilConstants.h#L438-L462
[cmpflag]: https://github.com/microsoft/DirectXShaderCompiler/blob/b6a4228f970e6900a4caaf54e8ba95bf0d22f939/include/dxc/DXIL/DxilResourceProperties.h#L33-L48
[cmpselect]: https://github.com/microsoft/DirectXShaderCompiler/blob/b6a4228f970e6900a4caaf54e8ba95bf0d22f939/lib/HLSL/HLOperationLower.cpp#L3401-L3407
[cmplower]: https://github.com/microsoft/DirectXShaderCompiler/blob/b6a4228f970e6900a4caaf54e8ba95bf0d22f939/lib/HLSL/HLOperationLower.cpp#L3639-L3652
[cmpcheck]: https://github.com/microsoft/DirectXShaderCompiler/blob/b6a4228f970e6900a4caaf54e8ba95bf0d22f939/lib/DxilValidation/DxilValidation.cpp#L2445-L2454
[zeroHlsl]: https://learn.microsoft.com/en-us/windows/win32/direct3dhlsl/dx-graphics-hlsl-to-samplecmplevelzero
[zeroShape]: https://github.com/microsoft/DirectXShaderCompiler/blob/b6a4228f970e6900a4caaf54e8ba95bf0d22f939/docs/DXIL.rst#L1510-L1560
[zeroCheck]: https://github.com/microsoft/DirectXShaderCompiler/blob/b6a4228f970e6900a4caaf54e8ba95bf0d22f939/lib/DxilValidation/DxilValidation.cpp#L2445-L2474
[zeroType]: https://github.com/microsoft/DirectXShaderCompiler/blob/b6a4228f970e6900a4caaf54e8ba95bf0d22f939/lib/DXIL/DxilOperations.cpp#L5104-L5117
[zeroArgs]: https://github.com/microsoft/DirectXShaderCompiler/blob/b6a4228f970e6900a4caaf54e8ba95bf0d22f939/include/dxc/DXIL/DxilInstructions.h#L2809-L2838
[zeroLower]: https://github.com/microsoft/DirectXShaderCompiler/blob/b6a4228f970e6900a4caaf54e8ba95bf0d22f939/lib/HLSL/HLOperationLower.cpp#L3667-L3680
[queryId]: https://github.com/microsoft/DirectXShaderCompiler/blob/b6a4228f970e6900a4caaf54e8ba95bf0d22f939/include/dxc/DXIL/DxilConstants.h#L712-L713
[queryType]: https://github.com/microsoft/DirectXShaderCompiler/blob/b6a4228f970e6900a4caaf54e8ba95bf0d22f939/lib/DXIL/DxilOperations.cpp#L5256-L5265
[queryArgs]: https://github.com/microsoft/DirectXShaderCompiler/blob/b6a4228f970e6900a4caaf54e8ba95bf0d22f939/include/dxc/DXIL/DxilInstructions.h#L3438-L3477
[queryLower]: https://github.com/microsoft/DirectXShaderCompiler/blob/b6a4228f970e6900a4caaf54e8ba95bf0d22f939/lib/HLSL/HLOperationLower.cpp#L3472-L3500
[queryShape]: https://github.com/microsoft/DirectXShaderCompiler/blob/b6a4228f970e6900a4caaf54e8ba95bf0d22f939/lib/DXIL/DxilResource.cpp#L211-L238
[queryLanes]: https://github.com/microsoft/DirectXShaderCompiler/blob/b6a4228f970e6900a4caaf54e8ba95bf0d22f939/lib/DxilValidation/DxilValidation.cpp#L344-L362
[queryValidation]: https://github.com/microsoft/DirectXShaderCompiler/blob/b6a4228f970e6900a4caaf54e8ba95bf0d22f939/lib/DxilValidation/DxilValidation.cpp#L2378-L2418
[queryDoc]: https://github.com/microsoft/DirectXShaderCompiler/blob/b6a4228f970e6900a4caaf54e8ba95bf0d22f939/docs/DXIL.rst#L1634-L1656
[gatherCmpType]: https://github.com/microsoft/DirectXShaderCompiler/blob/b6a4228f970e6900a4caaf54e8ba95bf0d22f939/lib/DXIL/DxilOperations.cpp#L5196-L5209
[gatherCmpArgs]: https://github.com/microsoft/DirectXShaderCompiler/blob/b6a4228f970e6900a4caaf54e8ba95bf0d22f939/include/dxc/DXIL/DxilInstructions.h#L3186-L3237
[gatherArgs]: https://github.com/microsoft/DirectXShaderCompiler/blob/b6a4228f970e6900a4caaf54e8ba95bf0d22f939/include/dxc/DXIL/DxilInstructions.h#L3134-L3182
[gatherTypes]: https://github.com/microsoft/DirectXShaderCompiler/blob/b6a4228f970e6900a4caaf54e8ba95bf0d22f939/lib/DXIL/DxilOperations.cpp#L5183-L5209
[gatherChannels]: https://github.com/microsoft/DirectXShaderCompiler/blob/b6a4228f970e6900a4caaf54e8ba95bf0d22f939/lib/HLSL/HLOperationLower.cpp#L3788-L3809
[gatherConflict]: https://github.com/microsoft/DirectXShaderCompiler/blob/b6a4228f970e6900a4caaf54e8ba95bf0d22f939/include/dxc/DXIL/DxilConstants.h#L1796-L1807
[gatherLower]: https://github.com/microsoft/DirectXShaderCompiler/blob/b6a4228f970e6900a4caaf54e8ba95bf0d22f939/lib/HLSL/HLOperationLower.cpp#L3970-L4018
[gatherShapes]: https://github.com/microsoft/DirectXShaderCompiler/blob/b6a4228f970e6900a4caaf54e8ba95bf0d22f939/docs/DXIL.rst#L1658-L1704
[gatherValidation]: https://github.com/microsoft/DirectXShaderCompiler/blob/b6a4228f970e6900a4caaf54e8ba95bf0d22f939/lib/DxilValidation/DxilValidation.cpp#L486-L538
[gatherMulti]: https://github.com/microsoft/DirectXShaderCompiler/blob/b6a4228f970e6900a4caaf54e8ba95bf0d22f939/lib/HLSL/HLOperationLower.cpp#L3884-L3927
[gatherCast]: https://github.com/microsoft/DirectXShaderCompiler/blob/b6a4228f970e6900a4caaf54e8ba95bf0d22f939/lib/Bitcode/Reader/BitcodeReader.cpp#L613-L630
[gatherCastIds]: https://github.com/microsoft/DirectXShaderCompiler/blob/b6a4228f970e6900a4caaf54e8ba95bf0d22f939/include/llvm/Bitcode/LLVMBitCodes.h#L208-L220
[statusResult]: https://github.com/microsoft/DirectXShaderCompiler/blob/b6a4228f970e6900a4caaf54e8ba95bf0d22f939/lib/DXIL/DxilOperations.cpp#L7611-L7653
[statusLane]: https://github.com/microsoft/DirectXShaderCompiler/blob/b6a4228f970e6900a4caaf54e8ba95bf0d22f939/include/dxc/DXIL/DxilConstants.h#L166-L167
[statusOp]: https://github.com/microsoft/DirectXShaderCompiler/blob/b6a4228f970e6900a4caaf54e8ba95bf0d22f939/lib/DXIL/DxilOperations.cpp#L655-L662
[statusSignature]: https://github.com/microsoft/DirectXShaderCompiler/blob/b6a4228f970e6900a4caaf54e8ba95bf0d22f939/lib/DXIL/DxilOperations.cpp#L5170-L5180
[statusArgs]: https://github.com/microsoft/DirectXShaderCompiler/blob/b6a4228f970e6900a4caaf54e8ba95bf0d22f939/include/dxc/DXIL/DxilInstructions.h#L3074-L3100
[statusValidation]: https://github.com/microsoft/DirectXShaderCompiler/blob/b6a4228f970e6900a4caaf54e8ba95bf0d22f939/lib/DxilValidation/DxilValidation.cpp#L2546-L2566
[statusSelect]: https://github.com/microsoft/DirectXShaderCompiler/blob/b6a4228f970e6900a4caaf54e8ba95bf0d22f939/lib/Bitcode/Reader/BitcodeReader.cpp#L4048-L4072
[statusLower]: https://github.com/microsoft/DirectXShaderCompiler/blob/b6a4228f970e6900a4caaf54e8ba95bf0d22f939/lib/HLSL/HLOperationLower.cpp#L3160-L3176
[statusHlsl]: https://github.com/microsoft/DirectXShaderCompiler/blob/b6a4228f970e6900a4caaf54e8ba95bf0d22f939/lib/HLSL/HLOperationLower.cpp#L3502-L3531
[statusFlag]: https://github.com/microsoft/DirectXShaderCompiler/blob/b6a4228f970e6900a4caaf54e8ba95bf0d22f939/docs/DXIL.rst#L535-L535
[statusLoad]: https://github.com/microsoft/DirectXShaderCompiler/blob/b6a4228f970e6900a4caaf54e8ba95bf0d22f939/lib/HLSL/HLOperationLower.cpp#L4401-L4439
[cmpLevelVersion]: https://github.com/microsoft/DirectXShaderCompiler/blob/b6a4228f970e6900a4caaf54e8ba95bf0d22f939/lib/DXIL/DxilOperations.cpp#L4135-L4141
[cmpLevelArgs]: https://github.com/microsoft/DirectXShaderCompiler/blob/b6a4228f970e6900a4caaf54e8ba95bf0d22f939/include/dxc/DXIL/DxilInstructions.h#L7974-L8004
