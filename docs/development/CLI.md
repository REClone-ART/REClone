# Command guide

Start with the [build steps](../../README.md#requirements). Run examples from the repository root. See [offline resources](OFFLINE_METADATA.md) for the bundled options and examples without downloads.

For local assets, see [legacy skeletal meshes](LEGACY_SKINNING.md), [RE3 RT meshes and materials](RE3_RT_MODELS.md), [RT shader directories](RE3_RT_MODELS.md#inspect-a-master-material) and [directory inspection](LEGACY_DIRECTORIES.md). For RE3 RT animation, see [standalone motion](RE3_RT_MODELS.md#sample-a-standalone-motion) and [list slots and multipart poses](RE3_RT_MODELS.md#sample-a-list-slot-and-pose-parts). For motion, rendering and audio lookups, see the [asset inspection guide](ASSET_TABLES.md).

See [static model inspection](RE2_STATIC_MODELS.md) for legacy RE2 and RE3 mesh and material pairs. Use [TEX.34 documents](RE2_TEXTURES.md#tex34-arrays-and-companions) to check arrays, compare companions and replace encoded levels.

### Display help

On Linux

```bash
./build/apps/cli/reclone --help
```

Windows with a single-configuration Ninja build

```powershell
.\build\apps\cli\reclone.exe --help
```

### Compare game formats and verify installed files

```bash
reclone resource formats
reclone resource formats --game re3rt
reclone reference verify --bundled
reclone reference inspect --bundled --game re4 --lookup via.Transform
```

See [format profiles](FORMAT_PROFILES.md) for all 18 keys, unresolved versions, available tables and the limits of binary support.

### Identify game candidates and inspect rendering inputs

```bash
reclone metadata games
reclone metadata config --game RE3
reclone metadata identify --resource-version 1905100741
reclone metadata identify sample.clip.34
reclone metadata render --game RE3 --pass ADeferredSkinning
```

See [game resources](GAME_RESOURCES.md) for header checks, ambiguous versions and game-specific behavior, enum and timeline lookups.

### Inspect material layouts

Select the game that supplied the file. The physical suffix selects a record layout, and the profile selects the dictionary and dependency versions. The following commands read the material document without loading referenced assets.

```sh
reclone asset materials sample.mdf2.19 --profile re8 --layout
reclone asset materials sample.mdf2.21 --profile re2-rt --layout
reclone asset materials sample.mdf2.21 --profile re3-rt --layout
reclone asset materials sample.mdf2.21 --profile re7-rt --layout
reclone asset materials sample.mdf2.23 --profile mhrise --layout
```

Omit `--layout` for the usual material summary. With it, `layout.rows` follows file order, including texture and property descriptors. Match rows by `mdf_index`. Offsets count bytes from the start of the file, except a property's `relative_offset`, which starts at its material's value block. For component `i`, read the little-endian 32-bit word at the property's `value_offset + 4*i` and compare it with `component_bits[i]`. This preserves the sign of zero. The two stored name hashes are reported in order.

Each texture includes the source `path` and the normalized versioned `key`. The summary contains the resolved master key. `listed` reports exact dictionary membership. A missing optional RE8 or MH Rise list yields `null`. An installed list that fails verification causes an error. Each resolved key must fit in 1,024 bytes including its root and version.

For a document with [nonempty GPBF](../research/MDF2_LAYOUT_REGISTRY.md#gpbf-inspection), use `--layout`. Each material can have zero or one packed pair. Every `layout.rows` entry then includes `gpbf_counts` in name and data order and a `gpbf` array. A pair reports its file `offset`, `name_offset`, `name`, two stored `hashes`, `path_offset`, the original `path` and two raw `words`. GPBF paths are reported verbatim without resolving or loading them. If all rows have zero pairs the JSON keeps its previous shape, including `gpbf_offset`.

Use the exact suffix, including `.23` for the Sunbreak profile. A material summary without `--layout`, mesh binding, texture mounts and parameter edits still require empty GPBF directories. Select `--stm DIR` separately on RE3 RT to load textures. Only RE3 RT among these five profiles supports [component edits](RE3_RT_MODELS.md#edit-one-rt-material-component).

### Inspect generated SF6 Viewer materials

```sh
reclone asset materials sample.mdf2.31 --profile sf6-viewer --layout
```

Select this profile only for the [SF6 Viewer convention](../research/MDF2_LAYOUT_REGISTRY.md#sf6-viewer-inspection). The suffix alone cannot identify the writer or the game. Both options are required. The report includes the physical offsets, property bits and raw paths described above. Every row includes `gpbf_counts` and `gpbf`, even when empty. Each 32-byte pair holds a name followed by a path. Multiple pairs are allowed. The complete tables and each value block end on 16-byte boundaries.

Read `shader_type` and `flags` in `materials` alongside `bake_count`, `flags_b`, `shader_lods` and `lod_redirect` in the corresponding layout row. The inspection requires zero bake and LOD fields. The two flag words and shader bits are reported without assigning shader behavior.

Here `master`, texture bindings and texture `key` are normalized **unversioned** Steam paths. Look each up in `key_candidates` for the physical names. The two version tables give TEX.143230113 and TEX.241101895, MMTR.221102761 and MMTR.250109895, and a single RTEX.5. The optional SF6 Steam dictionary checks each candidate separately in `listed`. A missing list gives `null` and a corrupt one fails. A match cannot establish the title update. Mesh binding, mounts, edits and game execution are outside this generated inspection.

### Inspect packed SF6 REasy materials

```sh
reclone asset materials sample.mdf2.31 --profile sf6-reasy --layout
```

Use this profile for the [packed REasy convention](../research/MDF2_LAYOUT_REGISTRY.md#sf6-reasy-inspection). The caller must know the writer. Two .31 files can share a header, and some generated files satisfy both layouts. The CLI never switches profiles on failure.

Each `layout.rows` entry retains raw `bake_count`, `flags_b`, texture `locked` and property `component_locked` fields. `shader_lods` gives the length of `lod_redirects`. For each level, `texture_indices` indexes that row's `textures` array and `gpbf_indices` indexes its `gpbf` array. Use the arrays in file order. A value of `[1, 0]` selects the second descriptor followed by the first. The `offset` field identifies the directory entry. `texture_indices_offset` and `gpbf_indices_offset` point to each list's length word, even for an empty list.

The master path keeps its original `.mmtr` or `.mmtrs` suffix. Both have version candidates 221102761 and 250109895. As with the Viewer profile, dictionary membership is reported separately. The command does not open the master family, select an active LOD, bind resources or write a file.

### Inspect an SF6 master family

```sh
reclone asset mmtrs stm/library/main.mmtrs.221102761 --profile sf6-reasy
reclone asset mmtrs stm/library/main.mmtrs.250109895 --profile sf6-reasy --stm stm
reclone asset mmtrs stm/library/main.mmtrs.250109895 --profile sf6-reasy --stm stm --material sample.mdf2.31 --row 0
```

The [family file](../research/MDF2_LAYOUT_REGISTRY.md#sf6-mmtrs-families) has no internal version. Give it the exact lower-case extension and one of the two numeric suffixes shown. The first command works without a game directory. Each `members` entry retains its zero-based shader level, original path, normalized key, both MMTR candidates and three byte offsets. `pointer_offset` is the location of the pointer, `path_offset` its target and `copy_offset` the start of this level's string. Repeated paths retain their levels.

Point `--stm` at the directory corresponding to `natives/stm`. The family must be inside it. The CLI reports each member's `available` candidates and lists `missing_levels` and `ambiguous_levels` for zero and two matches respectively. Two distinct versions can coexist. Two files that normalize to the same candidate key cause an error. Without a mount these fields are absent. The independent `listed` dictionary result is null when the optional SF6 list is unavailable.

With `--material` and `--row`, select one row in file order. Its normalized master reference must match the full mounted family path and its shader LOD count must match the member count. Each level then includes the corresponding ordered `texture_indices` and `gpbf_indices`. A missing MMTR remains visible even on a successful comparison. The three forms above never open member files.

### Inspect SF6 master materials

```sh
reclone asset mmtr stm/mat/high.mmtr.250109895 --profile sf6-reasy
reclone asset mmtr --profile sf6-reasy --stm stm --material direct.mdf2.31 --row 2
reclone asset mmtr stm/mat/high.mmtr.250109895 --profile sf6-reasy --stm stm --material direct.mdf2.31 --row 2
reclone asset mmtrs stm/library/main.mmtrs.221102761 --profile sf6-reasy --stm stm --material sample.mdf2.31 --row 0 --inspect-members
reclone asset mmtrs stm/library/main.mmtrs.221102761 --profile sf6-reasy --stm stm --material sample.mdf2.31 --row 0 --level 2 --member stm/mat/high.mmtr.250109895
```

The standalone command reads one [MMTR declaration directory](../research/MMTR_MEMBER_INSPECTION.md) with the exact extension `.mmtr.221102761` or `.mmtr.250109895`. Each of three `targets` lists programs in file order. Inspect `declarations` for resource names, stage masks, raw slot bytes and constant-buffer variables. The report includes offsets, sizes and opaque cache keys for the state and shader blocks. It omits bytecode.

Use a trusted, stationary loose-file directory for `--stm`. Mounted keys are normalized for case and separators.

For a **direct master**, select a zero-based packed MDF2.31 row that names a single `.mmtr` and has no shader redirects. Other rows may use families. Omit the member filename to check both versioned `candidates` against the mount. The report lists the `available` keys. With exactly one match, `inspection` is `compared` and `selected` identifies the master. With zero or multiple matches, `inspection` is `missing` or `ambiguous` and the command returns an inventory without reading either payload. Supply the member filename to choose an installed revision explicitly. The full mounted key must match. A duplicate key, wrong directory or malformed selected file fails the command.

For an **MMTRS family**, each member can use either revision independently of the family. With `--inspect-members`, only a unique candidate is opened. Check every level's `inspection` value. A successful command can report `missing` or `ambiguous` alongside `compared`. An explicit `--level` and `--member` pair selects just that zero-based level and requires the complete mounted key. This resolves two available revisions without guessing. Malformed selected files and contradictory declarations fail the command before any JSON is written.

In `comparison`, each descriptor gives its original MDF slot index and byte offset in the material allocation. Direct rows use all texture slots and then all GPU-buffer slots in file order, starting at `material.value_size`. Family levels use the selected redirect order after rounding that size up to 16. The [worked example](../research/MMTR_MEMBER_INSPECTION.md#comparison-with-a-packed-mdf231-row) distinguishes their offsets. `baked_offset` appears once for any nonzero baked count. Parameter offsets are relative to the parameter block. `user_material` includes case variants. `parameter_size_checked` requires an exact `UserMaterial` declaration. Check `extra_parameters` for additional non-overlapping fields. The `match` value distinguishes `exact`, `case_folded`, `ambiguous` and `unobserved`. A shader may access resources indirectly. These reports establish declaration agreement only.

### Trace SF6 indirect material reads

Append `--trace-ps TARGET PROGRAM` to a direct comparison or an explicit family selection. Both indices start at zero and follow the order in `targets`. Select one installed MMTR. Direct selection can omit the member filename when exactly one version is present. For a family, supply both `--level` and `--member`.

```sh
reclone asset mmtr --profile sf6-reasy --stm stm --material direct.mdf2.31 --row 2 --trace-ps 0 0
reclone asset mmtrs stm/library/main.mmtrs.221102761 --profile sf6-reasy --stm stm --material sample.mdf2.31 --row 0 --level 2 --member stm/mat/high.mmtr.250109895 --trace-ps 0 0
```

Read `comparison.pixel_shader` in the selected comparison. `program_offset`, `payload_offset` and `bitcode_offset` are absolute byte positions in the MMTR. Instruction positions ending in `_bit` and `bit_offset` are absolute bit positions in that file. `arena_register` and `material_input` appear when the shader confirms the expected buffer and input respectively.

For each `word_reads` entry, `byte_offset` is relative to the material allocation. If `descriptor` is present, use it to index `comparison.descriptors`. That entry's `kind` and `index` identify the original MDF texture or GPU buffer. Reads of private words can have no matching descriptor.

`handles` lists descriptor heap handles. When the same word indexes a recognized finite SRV array, `bound_arrays` appears alongside it. Each list preserves annotation order. Both report raw `properties`, projected `srv_type`, `matches_slot`, instruction positions and `operations`. The reader distinguishes size queries (`getDimensions`), [LOD queries](../research/SF6_DXIL.md#lod-queries) (`calculateLOD`), direct loads (`textureLoad`, `rawBufferLoad`) and six sampling operations. It also reports [ordinary and comparison gathers](../research/SF6_DXIL.md#texture-gathers) as `textureGather` and `textureGatherCmp`. A sample can use an implicit mip (`sample`), adjust it with a bias (`sampleBias`), specify a mip (`sampleLevel`) or supply gradients (`sampleGrad`). A comparison can request an implicit mip (`sampleCmp`) or level zero (`sampleCmpLevelZero`).

For example, a declaration at `t7` in space 3 with four raw buffers yields `space = 3`, `lower = 7` and `upper = 10`. Both endpoints are inclusive. `non_uniform` is the flag on the handle creation instruction. `index_add_bit` marks the addition of the register base, including an explicit addition of zero. It is absent when a zero-based binding uses the word directly. `element` is always `null` because the shader's runtime index is unknown. A matching slot establishes agreement with the material layout. It cannot identify the resource selected by an invocation.

For [`sample`](../research/SF6_DXIL.md#implicit-mip-sampling), [`sampleBias`](../research/SF6_DXIL.md#biased-sampling), [`sampleLevel`](../research/SF6_DXIL.md#explicit-mip-sampling), [`sampleGrad`](../research/SF6_DXIL.md#explicit-gradients), [`sampleCmp`](../research/SF6_DXIL.md#comparison-sampling), [`sampleCmpLevelZero`](../research/SF6_DXIL.md#level-zero-comparisons), both gather kinds and `calculateLOD`, the containing handle identifies the texture. Read the operation's `sampler` separately. A finite binding has its own `space`, inclusive `lower` and `upper`, `non_uniform` flag, annotation `properties`, `create_bit` and `annotation_bit`. A constant `register` is absolute. For an array indexed by a material word, `register` is `null` and `word_byte_offset`, `extract_bit` and an optional `index_add_bit` identify the source.

After the two `--trace-ps` indices, use either option once or combine both in either order. The same options work for one selected family level.

- `--trace-resource-heap` adds [resource index flags](../research/SF6_DXIL.md#resource-heap-index-flags) to verified texture and raw buffer handles. In `word_reads[].handles[]`, `non_uniform` is the emitted boolean. Both `true` and `false` carry information. The field is absent by default and when either resource heap declaration is missing. Slot matching, finite array flags and the list of operations stay unchanged.
- `--trace-sampler-heap` follows [sampler descriptor heaps](../research/SF6_DXIL.md#sampler-descriptor-heaps). Without it, the trace attributes sampling, gathers and LOD queries only to finite sampler bindings.

```sh
reclone asset mmtr --profile sf6-reasy --stm stm --material direct.mdf2.31 --row 2 --trace-ps 0 0 --trace-resource-heap
reclone asset mmtrs stm/library/main.mmtrs.221102761 --profile sf6-reasy --stm stm --material sample.mdf2.31 --row 0 --level 2 --member stm/mat/high.mmtr.250109895 --trace-ps 0 0 --trace-sampler-heap --trace-resource-heap
```

When `sampler.source` is `"sampler_heap"`, `heap_index` holds an unsigned 32-bit literal or `null`. For `null`, `word_byte_offset` and `extract_bit` identify the material word that supplied the index. The sampler also reports `comparison`, the encoded `non_uniform` flag, `properties`, `create_bit` and `annotation_bit`. Heap samplers have no `register`, `space`, `lower`, `upper` or `index_add_bit`. In the generated `heap_samp_mixed` example, finite `s0`, ordinary heap index 0 and comparison heap index 4294967295 are three distinct bindings. The trace cannot determine which descriptors are installed.

For `calculateLOD`, `clamped` is `true` for `CalculateLevelOfDetail` and `false` for `CalculateLevelOfDetailUnclamped`. The query reports only spatial `coordinates` and their `coordinate_bits`. Dynamic components appear as `null`. Direct material bitcasts can add `material_inputs`. In the generated `lod_redirect` example, the query uses coordinates `[-0.25, 0.5]` and sampler `s2` in space 4. The word at byte 32 matches the texture slot only at level zero.

When `sampleLevel` takes its mip directly from an attributed query, `lod_query_bit` equals that query's `bit_offset` in bits from the start of the MMTR file. Both `lod` and `lod_bits` remain `null`. The link is absent for other mip sources. A query has no texel offsets or access status.

For samples and gathers, `coordinates` includes the array slice where applicable. `offsets` contains signed spatial offsets or an empty list when absent. `coordinate_bits` preserves binary32 literals. Only `sampleLevel` reports `lod` and `lod_bits` for an explicit mip. For `sample`, `sampleBias`, `sampleGrad` and `sampleCmp`, the last operand can place a lower bound on the mip. The selected mip remains unknown.

Only `sampleBias` reports `bias` and `bias_bits`. The bias adjusts the implicit mip before the optional clamp. For example, the generated `bias_direct` trace reports `bias = -0.75`, `bias_bits = 3208642560` and `clamp_present = false`. A dynamic bias has two `null` values. The reader omits a call whose bias is undefined, nonfinite or outside the inclusive binary32 interval [−16.0, 15.99]. The handle and its other operations remain visible.

Only `sampleGrad` reports `ddx` and `ddy`, the texture coordinate gradients along screen X and Y. Read `ddx_bits` and `ddy_bits` for the corresponding binary32 literals. Each vector has one component for 1D, two for 2D and three for 3D or cube textures. An array slice adds a coordinate only. For example, `grad_direct` reports `ddx = [0.25, -0.5]`, `ddy = [0.75, 1]` and `clamp_present = false`.

Both `sampleCmp` and `sampleCmpLevelZero` report `compare_value` and `compare_value_bits`. The generated `cmp_direct` trace uses sampler `s0` with `properties = [32782, 0]`, reference 0.375 (bits 1052770304) and an omitted clamp. A dynamic reference has two `null` values. An undefined reference or an unverified comparison sampler leaves the call out of the texture's operations. The trace cannot determine the comparison function or result.

In `cmp_zero_direct`, the sampler and reference are the same as in `cmp_direct`. The `sampleCmpLevelZero` kind specifies a level-zero request. There are no `lod`, `lod_bits`, `clamp_present`, `clamp` or `clamp_bits` keys on that operation. In `cmp_zero_dynamic`, a bitcast of the material word at byte 28 supplies the reference twice. On the second call it also supplies coordinate X. Each use appears once under `material_inputs` with its own operand role.

For a gather, `channel` selects red (0), green (1), blue (2) or alpha (3). Of the two gather operations, only `textureGatherCmp` includes `compare_value` and `compare_value_bits`. Neither gather has LOD, bias, gradient or clamp fields. Each DXIL call gets its own entry in instruction order. One four-offset HLSL gather can produce four entries.

| Gather `offsets` | Interpretation |
|---|---|
| `[]` | No offsets encoded, including cube gathers |
| `[0, 0]` | Two explicit zero operands |
| `[-20, 63]` | Signed 32-bit literals as encoded |
| `[7, null]` | Literal X and dynamic Y |

A direct integer word used as an offset adds an `offset_inputs` entry with zero-based `component`, `word_byte_offset` and `extract_bit`. For example, the last call in `gather_multi` uses the word at byte 20 for Y. A computed offset remains `null` without a direct source. A word reinterpreted as a float for a coordinate or reference appears separately under `material_inputs`.

A load, sample or gather with a verified [`CheckAccessFullyMapped`](../research/SF6_DXIL.md#resource-access-checks) consumer includes `access_checks`. Each entry gives the bit positions of the lane 4 extraction and the check instruction, measured from the beginning of the MMTR file. The operation's own `bit_offset` points to the resource call.

| Key | What it identifies |
|---|---|
| `access_checks[].extract_bit` | The instruction that extracts the status of this result |
| `access_checks[].check_bit` | The opcode 71 call consuming that extraction |

The array follows check instruction order. Multiple checks can share an extraction. In the generated `status_multi` program, only the first of four gathers has an `access_checks` entry, even though its status is extracted after the fourth call. Operations without a verified check omit the key. Neither presence nor absence tells you whether a tile was resident.

| Encoded clamp for `sample`, `sampleBias`, `sampleGrad` or `sampleCmp` | `clamp_present` | `clamp` | `clamp_bits` |
|---|---|---|---|
| Unused (`undef`) | `false` | `null` | `null` |
| Literal positive zero | `true` | `0` | `0` |
| Literal 1.5 | `true` | `1.5` | `1069547520` |
| Nonfinite literal | `true` | `null` | Raw binary32 bits |
| Dynamic | `true` | `null` | `null` |

For coordinates, gradients, LODs, comparison values and clamps, nonfinite literals retain their bits and dynamic values have `null` for both value and bits. When a direct bitcast establishes the source, `material_inputs` gives the `operand`, `word_byte_offset`, `extract_bit` and `bitcast_bit`. The vector roles `coordinate`, `ddx` and `ddy` also carry a zero-based `component`. The scalar roles are `lod`, `bias`, `compare_value` and `clamp`.

In the generated dynamic examples, coordinate X, the texture index and the sampler index come from bytes 16, 20 and 24. In `bias_dynamic`, byte 16 also supplies the bias. Byte 28 supplies the clamp for `sample` or `sampleBias`, or the explicit mip for `sampleLevel`. In `grad_dynamic`, byte 16 also supplies `ddx[0]` and the clamp. Byte 28 supplies `ddx[1]` and `ddy[0]`. The arithmetic result in `ddy[1]` has no direct source. In `cmp_dynamic`, byte 28 supplies the comparison value and byte 16 also supplies the clamp. None of those word values is inferred.

The [static reader](../research/SF6_DXIL.md) accepts a subset of PS 6.6. An empty list means no recognized chain. It cannot prove a resource is unused. A missing selection, an unsupported program or invalid framing fails the trace. Omit the option for declaration-only inspection.

### Inspect packed materials across games

```sh
reclone asset materials --profiles
reclone asset materials example.mdf2.6 --profile re7 --layout
reclone asset materials example.mdf2.13 --profile resistance --layout
reclone asset materials example.mdf2.40 --profile dd2-old --layout
reclone asset materials example.mdf2.51 --profile onimushawots --layout
reclone asset materials example.mdf2.51 --profile re9 --layout
```

`layout_profiles` lists the 38 choices for `--layout` with game, suffix, row size, dictionary and inspection-only status. These include [RE2 legacy and DMC5](#inspect-an-mdf210-layout) and [RE3 legacy](#inspect-an-re3-legacy-material-layout). Choose the [profile](../research/MDF2_PACKED_PROFILES.md#profile-matrix) using independent source information. The last two examples require different files. Onimusha uses 104 bytes per row and RE9 uses 108, despite sharing the suffix.

The 28 additional profiles require `--layout`. They report the [packed records](../research/MDF2_LAYOUT_REGISTRY.md#packed-profiles-across-games), original strings, hashes, binary32 component bits and physical offsets. RE7 keeps `re7_unknown` and a full 32-bit property offset. From .13 the report includes the raw lock fields. Onimusha .51 exposes `parameter_value_count`. Standard .51 exposes `flags2`.

For [Resistance MDF2.13](../research/MDF2_LAYOUT_REGISTRY.md#resistance-material-names), a single material can store an explicit empty name. The report keeps `"name": ""`, the raw `name_hash` and the original `name_offset`. Identify this row by `mdf_index`. A missing pointer is invalid. The separate `re3-legacy` reader still requires a name.

Use the unversioned `master` and texture keys to look up `key_candidates`. RE7 uses `natives/x64` and the others use `natives/stm`. A null `listed` means no matching dictionary was configured or installed. A false entry means the installed list lacked that exact key. Neither value establishes file presence. These profiles have no semantic load, mount or edit command.

### Create an MDF2.10 material file

Supply an ordered JSON document and a new destination in a trusted directory with hard link support.

```json
{
  "materials": [{
    "name": "Steel",
    "master_path": "Library/Surface.mmtr",
    "shader_type": 0,
    "flags": 0,
    "textures": [{"name": "ColorMap", "path": "Paint/Color.tex"}],
    "properties": [
      {"name": "Tint", "values": [0.25, 0.5, 1, 1]},
      {"name": "Gain", "component_bits": [1065353216]}
    ]
  }]
}
```

```text
reclone asset create-materials fields.json --profile re2-legacy --output new.mdf2.10
reclone asset materials new.mdf2.10 --profile re2-legacy --layout
reclone asset create-materials fields.json --profile dmc5 --output generated.mdf2.10
```

Use the exact keys above. Materials, texture slots and properties retain array order. Use unversioned paths with `.mmtr`, `.tex` or `.rtex` extensions. Each property takes one to four finite components, either decimal `values` converted to binary32 or unsigned `component_bits` for exact bit patterns. Use the latter to preserve negative zero and subnormals. Shader type and flags are raw unsigned 32-bit words. Duplicate keys, extra fields, invalid paths and duplicate names within a table are rejected.

The [creation rules](../research/MDF2_LAYOUT_REGISTRY.md#mdf210-creation) apply independently of the dependency versions selected by each profile. Input must be a regular `.json` file of at most 16 MiB. The tool reports the profile, material count, byte length and successful reopen. It refuses to overwrite an existing destination. Use [set-parameter](#edit-a-legacy-material-parameter) for an edit that preserves existing storage.

### Create an RE3 legacy MDF2.13 material file

Save the [ordered JSON example](#create-an-mdf210-material-file) as `fields.json`. Select the RE3 legacy profile explicitly and use a new path in a trusted directory that supports hard links.

```sh
reclone asset create-materials fields.json --profile re3-legacy --output new.mdf2.13
reclone asset materials new.mdf2.13 --profile re3-legacy --layout
```

The [RE3 writer](../research/MDF2_LAYOUT_REGISTRY.md#mdf213-creation) computes the hashes, offsets and padding. Use `component_bits` to preserve exact finite binary32 words. Supply the original unversioned paths. The layout report also shows their versioned STM keys. Creation refuses existing destinations, unknown fields, caller-supplied locks and any other profile with the `.mdf2.13` suffix, including Resistance.

A single named material may have empty `textures` and `properties` arrays. This creates a standalone document ending immediately after the master path. For example, save this as `empty.json` and substitute it for `fields.json` with another new destination.

```json
{"materials":[{"name":"Steel","master_path":"Library/Surface.mmtr","shader_type":0,"flags":0,"textures":[],"properties":[]}]}
```

All other materials need at least one property. Use [set-parameter](#edit-a-legacy-material-parameter) to change a component in a copy of an existing document while preserving its layout.

### Inspect an MDF2.10 layout

```sh
reclone asset materials sample.mdf2.10 --profile re2-legacy --layout
reclone asset materials generated.mdf2.10 --profile dmc5 --layout
```

Choose the game from the file's origin. Both profiles use [64-byte rows and 24-byte descriptors](../research/MDF2_LAYOUT_REGISTRY.md#mdf210-layout-inspection). RE2 legacy resolves TEX.10 and MMTR.1808160001. DMC5 resolves TEX.11 and MMTR.1808168797. Both use `natives/x64` and RTEX.4. The optional DMC5 dictionary controls `listed` independently of version selection.

Match `layout.rows` to `materials` by `mdf_index`. The report preserves descriptor order, both stored hashes, string pointers and original path spellings. Compare the raw texture `path` with its normalized `key`. Each material also reports its stored `name_hash`, `shader_type` and `flags`.

The length of `component_bits` gives the component count. Add the full 32-bit `relative_offset` to the row's `value_offset` to obtain the property's absolute byte position. Shared values are readable. The [editor](#edit-a-legacy-material-parameter) requires disjoint spans.

Omit `--layout` for the ordinary summary. For [RE2 texture loading](RE2_STATIC_MODELS.md), use `--x64 DIR` in a separate call. DMC5 inspection uses generated fixtures and has no texture mount.

### Inspect an RE3 legacy material layout

```sh
reclone asset materials sample.mdf2.13 --profile re3-legacy --layout
```

Match `materials` to `layout.rows` by `mdf_index`. This option adds the stored `name_hash`, `shader_type` and `flags` to each material. The [layout](../research/MDF2_LAYOUT_REGISTRY.md#re3-legacy-layout-inspection) preserves file order even when the summary maps sort the names differently. Compare the original `master_path` and texture `path` with the normalized, versioned `master` and texture `key`. RE3 legacy resolves MMTR.1905100741, TEX.190820018 and RTEX.4.

Each descriptor carries both stored hashes and its string offsets. For a property, add `relative_offset` to the row's `value_offset` to obtain the property's absolute `value_offset`. Its `component_bits` array holds one unsigned binary32 word per component. Two properties may address the same bytes. The [editor](#edit-a-legacy-material-parameter) rejects overlapping spans. Omit `--layout` for the unchanged summary.

### Inspect a propertyless RE3 legacy material

```sh
reclone asset materials sample.mdf2.13 --profile re3-legacy
```

For the [single named row](../research/MDF2_LAYOUT_REGISTRY.md#propertyless-re3-legacy-materials) with empty tables, the report shows the name, `mdf_index` 0, the versioned `.mmtr.1905100741` master and empty objects for `textures` and `properties`. The usual `listed` field checks the master against the dictionary. Add `--layout` to see both table pointers at byte 80, empty descriptor arrays and zero bytes of values at EOF. You can [create this standalone form](#create-an-re3-legacy-mdf213-material-file). Mesh binding and `set-parameter` reject it. The separate Resistance profile still requires `--layout`.

### Edit a legacy material parameter

Choose the game explicitly. RE2 and DMC5 share a suffix but use different texture and master material versions. The filename alone cannot identify the game. List the material and property names first. These examples change the third component of `Tint` on a generated material named `Steel`.

| Profile | Input and output suffix | Validation |
|---|---|---|
| `re2-legacy` | `.mdf2.10` | Generated and original files |
| `dmc5` | `.mdf2.10` | Generated files only |
| `re3-legacy` | `.mdf2.13` | Generated and original files |

```sh
reclone asset materials source.mdf2.10 --profile re2-legacy
reclone asset set-parameter source.mdf2.10 --profile re2-legacy --material Steel --property Tint --component 2 --value 0.375 --output edited.mdf2.10
reclone asset materials edited.mdf2.10 --profile re2-legacy

reclone asset materials source.mdf2.13 --profile re3-legacy
reclone asset set-parameter source.mdf2.13 --profile re3-legacy --material Steel --property Tint --component 2 --value 0.375 --output edited.mdf2.13
reclone asset materials edited.mdf2.13 --profile re3-legacy
```

Use the option order shown, exact case-sensitive names and a zero-based component. Enter a finite float with a decimal point or exponent as needed. The command stages a new file, compares every byte with the encoded result and verifies the selected float after reopening. Existing destinations are protected. Choose a trusted output directory with hard-link support.

Only the selected four bytes may change. Reusing the exact float preserves the entire input, including signed zero. The [layout checks](../research/MDF2_LAYOUT_REGISTRY.md#legacy-property-edits) reject inconsistent descriptor counts and overlapping parameters, even in a different material. The command cannot add properties, resize the file or change its profile. Resistance remains unsupported. For MDF2.21 use the [separate RE3 RT edit route](RE3_RT_MODELS.md#edit-one-rt-material-component).

### Texture documents

Choose an exact version from the [TEX registry](../research/TEX_LAYOUT_REGISTRY.md). The following example makes its own 5 by 3 pixel RGBA8 input. It exercises padded inline rows, a copy, a replacement and both layouts of a shared version. Use a fresh directory for each run.

```sh
python3 -c "from pathlib import Path; Path('red.rgba').write_bytes(bytes([255,0,0,255])*15); Path('blue.rgba').write_bytes(bytes([0,0,255,255])*15)"
reclone tex create-rgba8 red.rgba 5 3 red.tex.143221013
reclone tex inspect red.tex.143221013
reclone tex copy red.tex.143221013 copy.tex.143221013
reclone tex replace copy.tex.143221013 0 blue.rgba blue.tex.143221013
reclone tex create-level blue.rgba 5 3 28 inline.tex.251111100 --storage inline
reclone tex create-level blue.rgba 5 3 28 stored.tex.251111100 --storage stored
reclone tex inspect stored.tex.251111100 0 0 0 --storage stored
```

`create-level RAW WIDTH HEIGHT DXGI OUT` takes one tightly packed image. For BC formats provide pre-encoded blocks. `create-rgba8` selects DXGI 28. It is unavailable on TEX.8, .10 and .11. Use `--storage inline` or `--storage stored` as the last option on every TEX.251111100 command. Other versions infer storage and reject that option.

`inspect FILE [IMAGE MIP SLICE]` reports decoded pixel digests. `copy FILE OUT` requires identical bytes. `replace FILE INDEX RAW OUT` uses a zero-based, image-major mip index and exactly the tight data for all slices of that level. Replacement preserves physical padding. Outputs must be new paths with the same suffix. Each write reopens the staged file. For companion checks see [TEX.34](RE2_TEXTURES.md#tex34-arrays-and-companions). Header identification alone does not validate the payload.

### Inspect single-image RE3 pairs

```sh
reclone tex pair base.tex.190820018 streaming/base.tex.190820018 --layout
reclone tex pair base.tex.34 streaming/base.tex.34
```

For a single 2D image with **three** additional streaming mips, use matching TEX.190820018 or TEX.34 suffixes and DXGI 71, 98 or 99. Supply the resident file first. The tool checks all descriptors, validates BC7 blocks and compares every shared encoded byte. It rejects a mismatch without printing a partial report. It never writes a file or chooses a texture for rendering.

The summary gives both sets of dimensions, mip counts and flags, plus the shared level and byte counts. With `--layout`, row `m` identifies resident mip `m` and companion mip `m + 3` in image zero. Each row gives the two absolute offsets, dimensions, pitch and size. For one or two extra TEX.34 mips, use the [ordinary verifier](RE2_TEXTURES.md#tex34-arrays-and-companions) without `--layout`.

### Compare RE3 texture chains

Use `tex compare` to investigate differences after a strict pair check fails. Select the profile from the source extraction. The suffix alone cannot identify the game.

```sh
reclone tex compare base.tex.190820018 streaming/base.tex.190820018 --profile re3-legacy
reclone tex compare base.tex.34 streaming/base.tex.34 --profile re3-rt
```

Both inputs must be valid single-image 2D textures with the same format (DXGI 71, 98 or 99). Supply the resident file first. The companion must have one to three extra leading mips. The command checks both [complete chains](../research/TEX_LAYOUT_REGISTRY.md#re3-chain-comparison), including all extra levels. Invalid, incompatible or unsupported inputs return an error with no JSON.

Exit code zero means the comparison completed. Check `encoded_equal` and `decoded_equal` for the shared levels. Different encodings can produce identical pixels. To require exact encoded equality, keep using `tex pair` within its existing scope.

| Report field | Meaning |
|---|---|
| `resident`, `companion` | Raw flags and separate level directories. Each row has logical width and height, byte pitch, absolute file offset and encoded size. |
| `stored_type`, `type_value`, `type_name` | Stored five-bit index and profile interpretation. Unknown or sentinel values keep the raw index and give two null fields. |
| `leading_mips`, `levels` | Extra companion count and one comparison for each resident `mip`. Use `companion_mip` to find the corresponding row in the other directory. |
| `blocks`, `changed_blocks` | Total and differing encoded 4×4 blocks, including partial edge blocks. |
| `pixels`, `changed_pixels` | Logical pixels and pixels differing in at least one channel. |
| `changed_channels`, `max_delta` | Four component counts and four largest absolute byte changes in R, G, B, A order. Each pixel can contribute to multiple component counts. |
| `totals` | Sums over shared levels, except `max_delta`, which takes the largest change per channel. |

Pixels are raw decoded RGBA8. The comparison applies no gamma conversion, normal reconstruction or shader. It leaves both inputs untouched and never selects or combines chains.

### Compare RE3 RT mip overlap

Use this diagnostic when the two RE3 RT textures have the **same mip count** and the companion is **twice as wide and twice as tall**. Supply the resident file first.

```sh
reclone tex compare-overlap base.tex.34 streaming/base.tex.34 --profile re3-rt
```

Both files must be inline TEX.34 with one 2D BC7 UNORM image (DXGI 98), matching type bits and at least two mips. The [layout checks](../research/TEX_LAYOUT_REGISTRY.md#re3-rt-mip-overlap) cover both complete files, including the unmatched levels. Each input is limited to 128 MiB.

For four levels per file, the comparison pairs resident mips 0, 1 and 2 with companion mips 1, 2 and 3. The two remaining mips have no counterpart.

| Report field | Meaning |
|---|---|
| `resident`, `companion` | Each file's flags, mip count and complete directory in file order. The zero-based `unmatched_mip` identifies the last resident mip or the first companion mip. |
| `leading_mips` | The first matching companion index, always 1 for this operation. |
| `overlap.levels` | One comparison per shared level, with explicit `mip` and `companion_mip` indices and the [single-image metrics](#compare-re3-texture-chains). |
| `overlap.encoded_equal`, `overlap.decoded_equal`, `overlap.totals` | Equality and differences over the shared region only. Neither unmatched level contributes. |

Valid differences return exit code zero. Invalid inputs return an error with no JSON. This command never joins or selects the chains. `tex pair`, `tex compare` and `tex compare-array` retain their existing count requirements.

### Compare RE3 RT BC7 arrays

```sh
reclone tex compare-array base.tex.34 streaming/base.tex.34 --profile re3-rt
```

Supply the resident file first. The command accepts RE3 RT TEX.34 arrays of 32 or 64 2D images in BC7 UNORM (DXGI 98). The streaming file must have two extra leading mips **per image**. Both files need the same image count and texture type. Each input is limited to 128 MiB.

- `resident.levels` and `companion.levels` list each file's complete directory in image-major order. Both include zero-based `image` and `mip` indices and absolute file offsets. Each directory has its own `mips` count per image.
- `image_results[i].levels[m]` compares mip `m` in resident image `i` with mip `m + 2` in companion image `i`. The two leading mips are validated but excluded from the differences.
- Use `encoded_equal`, `decoded_equal` and `totals` for each image or for the whole array. Counts add across shared levels. `max_delta` takes the maximum for each raw RGBA8 channel. The [single-image metrics](#compare-re3-texture-chains) use the same units.

Valid differences return exit code zero. Invalid inputs return an error without a partial JSON report. `tex pair` still requires all shared payloads to match. `tex pair --layout` and `tex compare` still exclude these RT arrays. The comparison never edits, joins or selects either file.

### Inspect legacy texture array pairs

Supply the resident file first and the full higher-resolution companion second. Both files need the same suffix.

```sh
reclone tex pair base.tex.10 streaming/base.tex.10
reclone tex pair base.tex.190820018 streaming/base.tex.190820018 --layout
reclone tex pair base.tex.34 streaming/base.tex.34 --layout
```

| Array format | Images | Extra companion mips per image | Supported suffixes |
|---|---:|---:|---|
| [BC7 UNORM](../research/TEX_LAYOUT_REGISTRY.md#legacy-array-pairs) | 32 or 64 | 2 | 10, 190820018 |
| [BC4 UNORM](../research/TEX_LAYOUT_REGISTRY.md#nine-image-bc4-pairs) | 9 | 3 | 10, 190820018, 34 |

The summary gives the dimensions, mip counts, flags, shared level count and total shared bytes. `--layout` adds a row per shared level with zero-based image and mip indices, width, height, pitch, byte size and absolute offsets in both inputs. The command writes no texture and prints a report only after the entire pair passes. For [ordinary TEX.34 pairs](RE2_TEXTURES.md#tex34-arrays-and-companions) with one or two extra mips, omit `--layout`.

### DMC5 static models

Use the explicit `dmc5` profile for a single ordinary static LOD with one or two UV planes. Use generated fixtures for this profile. The examples require matching little-endian files. The current evidence is synthetic. Preserve original suffixes, as RE2 and DMC5 share an internal mesh version and an MDF2 suffix.

```bash
reclone asset materials sample.mdf2.10 --profile dmc5
reclone asset set-parameter sample.mdf2.10 --profile dmc5 --material Steel --property Tint --component 1 --value 0.5 --output changed.mdf2.10
reclone asset inspect sample.mesh.1808282334 --material sample.mdf2.10 --profile dmc5 --vertex 0 --triangle 0
reclone asset set-triangle sample.mesh.1808282334 --material sample.mdf2.10 --profile dmc5 --triangle 0 --indices 0 2 1 --output changed.mesh.1808282334
reclone asset inspect changed.mesh.1808282334 --material sample.mdf2.10 --profile dmc5 --triangle 0
reclone tex inspect sample.tex.11
reclone tex copy sample.tex.11 copy.tex.11
reclone tex replace sample.tex.11 0 encoded-mip.bin updated.tex.11
```

Triangle numbers start at zero across the unpadded index stream. Read the selected triangle's `local_indices` before editing. The three example values require at least three vertices in the draw. Each value must be smaller than that draw's vertex count. The base vertex stays separate. Reusing the existing values is a byte-preserving no-op. The writer changes only those three 16-bit words, validates the result and reopens the staged file. Use a new destination. Opaque bytes stay unmodified. In-game behavior is unverified.

The materials command returns file order. Inspection binds material names in mesh order. The `listed` field is null when the optional DMC5 name list is absent. If the list is installed, REClone verifies it and returns a membership map. A listed name does not establish that the referenced resource is present on disk. A damaged installed list is an error.

TEX.11 currently accepts tight 2D single-image BC1, BC4 and BC7 levels. Replacement takes an encoded level of the same size. Existing output paths, different suffixes and DMC5 streaming pairs are rejected. The [material editor](#edit-a-legacy-material-parameter) supports existing float components. DMC5 skeletons, mounting via `--x64`, rendering and new MDF2 documents remain out of scope. See [the layout registry](../research/MESH_LAYOUT_REGISTRY.md) and [the acceptance checks](../research/ORIGINAL_BINARY_VALIDATION.md).

### Inspect a scene

```bash
reclone scene inspect sample.scn.20 --profile re3-legacy --bundled --json
reclone scene inspect sample.scn.20 --profile re3-legacy --fields
reclone scene inspect sample.scn.20 --profile re3-legacy --graph
reclone resource inspect sample.scn.20 --profile re3-legacy --stm /path/to/stm --scene --fields
```

Use `--bundled` for [class and CRC checks](RE3_SCENES.md). Use `--fields` to run those checks and [read the values stored in the scene](RE3_SCENE_FIELDS.md).

### Inspect the bundled RE3 references

```bash
./build/apps/cli/reclone reference inspect --bundled --profile re3-legacy --lookup via.Transform
```

See the [offline import instructions](RE3_REFERENCES.md) for the ZIP and expected results.

### Inspect a mounted resource

```bash
./build/apps/cli/reclone resource profiles
./build/apps/cli/reclone resource deps path/to/animation.motbank.3 --profile re3-legacy --stm /path/to/natives/stm
./build/apps/cli/reclone resource list --profile re3-legacy --stm /path/to/natives/stm --limit 10
./build/apps/cli/reclone resource inspect escape/userdata/system/gamerankparameterdata.user.2 --profile re3-legacy --stm /path/to/natives/stm
```

See the [resource guide](RESOURCE_MOUNTS.md) for PAK mounting,
candidate names, digest checks, dependency tracing and output restrictions.

### Inspect a standalone USER resource

```bash
./build/apps/cli/reclone user inspect /path/to/file.user.2 --profile re3-legacy --json
```

Omit `--json` for text. Add `--catalog validation` after downloading the
[four RE3 snapshots](RE3_USER.md#compare-the-four-re3-snapshots).
The profile selects USER.2 explicitly. The tool reads the inner RSZ version from the file.
For game-rank files, add `--rank-fields validation/reasy/schemas/rszre3.json`
after [verifying the pinned REasy schema](RE3_RANK_FIELDS.md).

For a new output file, use the [separate export and undo workflow](RE3_RANK_EXPORT.md).
The inspect command never edits the resource.

### Display version

```bash
reclone --version
```

### List schema profiles

```bash
reclone schema profiles
```

### Inspect schema metadata

```bash
reclone schema inspect validation/schemas/rszre2.json
```

### Full REasy inspection

```bash
python3 tools/rsz/download_schemas.py --manifest tools/rsz/reasy_manifest.json --schema re3-legacy
reclone schema inspect validation/reasy/schemas/rszre3.json --format reasy --resolution-details
```

The default format is `re-rsz`. The REasy adapter accepts the
`unspecified` profile only. The RE3 example has 14 unknown field
occurrences. Strict inspection rejects this input as expected.

### Strict inspection

```bash
reclone schema inspect validation/schemas/rszre2.json --strict
```

Strict mode rejects unknown serialized field tokens.

### Explicit schema profile

```bash
reclone schema inspect validation/schemas/rszre2.json --strict --profile re2-legacy-re-rsz-56f45a8 --resolution-details
```

This command displays detailed provisional type
interpretations for the selected RE2 legacy profile.

### Available diagnostic information

- Selected document format, declared parent links and missing targets.
- Registered class count.
- Serialized field count.
- Recognized and unknown field counts.
- Original field metadata.
- Reported-only fields.
- Candidate corrections.
- Conflicting metadata.
- Opaque Data fields.
- Unresolved fields.
- Detailed resolution diagnostics.

The examples using `reclone` assume the executable
is available through PATH or its full build path.

Strict inspection does not certify binary compatibility.

## Research Tools

The research tools use Python's standard library.

Python is not required by the C++ core library.

### Download pinned schemas

```bash
python3 tools/rsz/download_schemas.py
```

Schema files are verified against the manifest before
being published to the local schema directory.

The downloader writes the following files and directory.

```text
validation/schemas/
validation/schema-downloads.json
```

### Audit field types

```bash
python3 tools/rsz/audit_schema_types.py validation/schemas/rszre2.json validation/schema-type-audit.csv
```

The audit groups fields by serialized token, original
engine type, size, alignment and serialization flags.

### Compare schemas

```bash
python3 tools/rsz/compare_schemas.py
```

The default report directory is shown below.

```text
validation/comparison/
```

The comparison produces these reports.

```text
schema-summary.csv
token-matrix.csv
metadata-matrix.csv
metadata-examples.csv
original-type-variations.csv
schema-comparison.json
```

### Validate native C++ schema loading

```bash
python3 tools/rsz/validate_schema_loader.py --cli build/apps/cli/reclone --require-complete-recognition
```

The validator verifies schema integrity, invokes the
compiled REClone CLI, checks regression statistics and
generates per-schema inspection reports.

The default report directory is shown below.

```text
validation/loader/
```

To check just one schema, pass its identifier.

```bash
python3 tools/rsz/validate_schema_loader.py --cli build/apps/cli/reclone --schema re4
```

On Windows, provide the appropriate executable path.
