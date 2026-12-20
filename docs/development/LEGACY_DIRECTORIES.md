# Effect, material, motion and joint directories

The [native directory readers](../../src/resource/legacy_directories.cpp) check a bounded subset of the supplied formats. They open only the requested input and optional mesh. The result describes structure, resource names and cross-file matches. It does not certify playback, shader behavior, particle simulation or semantic equivalence between game builds.

```sh
reclone asset directory smoke.efx.1769669 --profile re2-legacy
reclone asset directory effect.efx.2228526 --profile re3-legacy
reclone asset directory master.mmtr.1808160001 --profile re2-legacy
reclone asset directory master.mmtr.1905100741 --profile re3-legacy
reclone asset directory rig.chain.21 --profile re2-legacy --mesh body.mesh.1808312334
reclone asset directory constraints.jcns.11 --profile re2-legacy --mesh body.mesh.1808312334
reclone asset directory motion.mot.78 --profile re3-legacy --mesh body.mesh.1902042334
reclone asset directory moves.motlist.99 --profile re3-legacy
reclone asset directory bank.motbank.3 --profile re3-legacy
```

Choose the [mount and dictionary](RESOURCE_MOUNTS.md) for the actual build. The non-RT RE3 dictionary and RT dictionary both contain MOTBANK.3 paths. The suffix alone cannot identify the release. Preserve full paths when gathering dependencies.

## Evidence and limits

| Reader | What it checks | What remains open |
|---|---|---|
| EFX | The [versioned header and string table](../../third_party/references/serialization/REE-Lib/OtherFiles/EfxFile.cs), entry and action names, RE3 bone name and relation extents, one RE2 type-110 texture field without actions, minimum space for records | Variable attributes, groups, expressions, other field layouts and emitter execution |
| MMTR | Four SDF targets with 264-byte records and shared program-name pointers. Each name terminates before the data section | Shader instructions, material permutations and rendering |
| [CHAIN.21](#re2-chain21-layout-comparison) | Group terminals, node fields, settings, model collisions and optional mesh joint matches | Hit flags, collision subrecords, wind and link behavior, simulation |
| JCNS.11 | One type-15 multi-remap expression, cone input indices and driver table extents using the [v11 layout](../../resources/metadata/jcns/layouts.json). Compares distinct joint names with a supplied mesh | See [joint driver evaluation](#evaluate-re2-joint-drivers) for the supported subset. Other expression families and application remain open |
| MOT.78 | Clip and track headers, frame-index extents, bone indices and standalone hashes using the [motion layout](../../third_party/references/serialization/REE-Lib/RszFile/MotFile.cs) | See [joint sampling](MOT78.md) for decoded tracks. Retargeting remains open |
| MOTLIST.99 | [Motion pointer and index tables](../../third_party/references/serialization/REE-Lib/RszFile/MotlistFile.cs), counts empty and tree slots separately and reads embedded motion directories | Shared skeleton ownership, tree payloads and base-list inheritance |
| MOTBANK.3 | [24-byte records and bounded UTF-16LE paths](#re3-motion-bank-records), including optional UVAR and JMAP dependencies | See [mounted list loading](RESOURCE_MOUNTS.md#resolve-re3-motion-banks). State selection remains open |

Private checks covered 26 RE2 and 22 RE3 effects with 457 named entries. The RE2 texture field contained a 44-byte value record followed by a 32-bit UTF-16 length including its terminator. The recovered path matched the legacy RE2 dictionary after adding the native root and version suffix. Four RE2 and ten RE3 master materials had 20,224 program records in total. Three JCNS files contained 602 outputs. Each file's distinct joint names matched its paired mesh (45, 20 and 43 respectively).

Nineteen motion lists contained 366 MOT slots, 50 motion-tree slots and 852 empty slots. The standalone motion had 189 bone names. Only 187 matched the selected mesh. Preserve unmatched tracks until a compatible rig or an explicit mapping is available. All 89 references in 17 motion banks matched the legacy RE3 dictionary. They resolved to 71 distinct list paths. Path coverage does not guarantee local file availability.

## RE3 motion bank records

The RE3 non-RT `asset directory` command keeps `list_paths` in file order. Each `bank_entries` item adds the bank ID, bank type and complete mask for the corresponding path. Repeated paths may have different IDs. Zero UVAR and JMAP pointers appear as JSON `null`. This command displays paths without opening additional files. Use [resource deps](RESOURCE_MOUNTS.md#resolve-re3-motion-banks) to load matching list directories.

| Little-endian position | Interpretation |
|---|---|
| Header +0, +4 | Version 3 and `mbnk` |
| Header +8 | Eight uninterpreted bytes |
| Header +16, +24, +32 | Absolute 64-bit offsets of the row table, optional UVAR and optional JMAP paths |
| Header +40 | Positive 32-bit row count, limited to 4,096 by REClone |
| Row +0, +8, +12, +16 | Path offset (64 bits), signed bank ID (32), unsigned bank type (32), mask bits (64) |

[REasy](../../third_party/references/asset_formats/file_handlers/motbank/motbank_file.py) and [REE-Lib](../../third_party/references/serialization/REE-Lib/RszFile/MotbankFile.cs) agree on the version 3 widths and names. The [010 template](../../third_party/references/binary_layouts/RE_Engine_motbank.bt) also uses a 24-byte stride and leaves several fields unnamed. The [REasy preview](../../third_party/references/asset_formats/file_handlers/motion/banks.py) uses the low 32 mask bits. REClone reports the entire bit pattern in 16 hexadecimal digits to avoid numeric rounding in JSON clients. The runtime meaning of the upper bits remains open.

The reader accepts nonempty, terminated UTF-16LE paths with at most 1,023 code units before the terminator. It rejects control characters, invalid surrogate pairs, odd offsets, paths in the header or rows and strings that cross into the table. The two optional paths may be absent. A null list pointer is outside the supported subset. The [generated controls](../../tests/cli/directory_tests.py) cover shared strings, upper mask bits, before-table and after-table names, malformed inputs and limits. An [independent comparison](RESOURCE_MOUNTS.md#original-bank-checks) covered every field in 18 original banks. Nonzero JMAP pointers have only generated coverage. No selection policy, playback, editing or serialization is implemented for banks.

## Experimental GPU cloth topology

Run `python tools/check_gpuc.py sample.gpuc.5` from the source checkout. This independent probe has **one distinct sample**. It does not modify the [game profile](../../resources/format_profiles/re2/file_extensions.json) or register a runtime layout. The [later GPUC layouts](../../third_party/references/serialization/REE-Lib/OtherFiles/GpucFile.cs) differ.

The tested GCLO file begins with three counts at byte 4 and a table of 64-bit offsets at byte 80. The observed point stride is 96 bytes. Each 12-byte link candidate consists of two unsigned 16-bit indices and two floats. Three 10-bit indices occupy each triangle word. The 190 triangles had 307 unique edges. These matched exactly the subset of 739 links with a final float of 1.0. All 402 active pairs from the padded groups also occurred in the link table. No group reused a point internally. The physical meanings of the floats, control point fields, collision data and solver behavior remain unverified.

## Evaluate RE2 joint drivers

```sh
reclone asset constraints rig.jcns.11 --mesh body.mesh.1808312334 --profile re2-legacy
reclone asset constraints rig.jcns.11 --mesh body.mesh.1808312334 --profile re2-legacy --delta arm 0 0 0.38268343 0.92387953
```

[The evaluator](../../src/animation/joint_remap.cpp) takes one type-15 multi-remap block and its mesh. The optional CLI argument supplies one **local rotation delta** relative to the joint's bind orientation, in XYZW order. Substitute a real bone name for arm. [The C++ API](../../include/reclone/animation/joint_remap.hpp) accepts multiple deltas. Absent deltas mean identity. A delta should give the current local orientation when composed before the bind rotation in row-vector convention.

The [REasy record definitions](../../resources/metadata/jcns/layouts.json), [RE2 enumerations](../../resources/metadata/enums/re2_enums.json) and [upstream evaluator](../../third_party/references/asset_formats/native/fastjcns.cpp) define the tested subset. For BasePose inputs with the actual parent, common bind and parent rotations cancel in the dot product. Compare the selected offset and delta axes. The cone response falls from one at alignment to zero at the stored half angle. Exactly opposite axes are rejected pending independent controls. Cone drivers accept linear and smooth interpolation. Joint drivers use the local XYZ Euler angle in degrees with linear ranges, including descending ones.

The result gives summed scalar channels before target composition, in metres, radians and scale factors. Only BasePose, LOD zero, identity output offsets, orders XYZ or YXZ and the observed channels are supported. Other modes, extra expression tables, missing joints, mismatched parents and invalid driver extents fail. The CLI reports applied as false. It does not update a pose, enforce an evaluation order between outputs or run a physics solver.

Private validation used the three matching RE2 rigs with 108 cone inputs, 3,907 cone drivers, 65 joint drivers and 602 outputs. Bind controls and one deterministic rotation per distinct input joint on each rig gave 22 evaluations. Independent Python struct reads and SciPy axis rotations, cross-product angles and Euler extraction agreed on 4,621 scalar outputs within 0.00000007. This verifies the selected math and layouts. Game-side output composition remains unverified.

## RE2 CHAIN.21 layout comparison

[REE-Lib](../../third_party/references/serialization/REE-Lib/OtherFiles/ChainFile.cs), the [010 template](https://github.com/alphazolam/REE_Chain-Template/blob/c6950d8204fa305fbb5ce0a652704a7c1d3f210e/REE_Chain.bt) and the [Blender editor](https://github.com/NSACloud/RE-Chain-Editor/blob/54ed5d41a6360511b4b314c80e9b459032b32688/modules/file_re_chain.py) provide comparison points. REE-Lib is a local MIT reference. The MIT template and GPL editor stay external. The [native reader](../../src/resource/chain.cpp) accepts version 21 and the `chan` signature with the explicit RE2 legacy profile. Version 24 has a different settings stride. The CLI limits input to 16 MiB.

| Region | Absolute pointer in header | Count byte | Stride |
|---|---:|---:|---:|
| Model collisions | 24 | 74 | 56 |
| Groups | 40 | 72 | 48 |
| Links | 48 | 76 | 32 |
| Settings | 56 | 73 | 128 |
| Wind settings | 64 | 75 | 184 |

The 104-byte header owns bytes 0–103. A nonempty span must start beyond it and fit without overlapping another span. Empty tables can point at the next region or EOF. A string may share the same starting offset with another string. Names and optional filter paths use terminated UTF-16LE with up to 1,023 code units. A filter path is never opened.

- A group has a terminal name pointer at +0, node array pointer at +8, raw setting ID at +16, node count at +20 and terminal hash at +24. Each 64-byte node exposes its collision radius at +32, constraint joint hash at +52 and mode and shape bytes at +60 and +61.
- Model collision rows expose position and paired position, two joint hashes, radius, interpolation value, shape code and filter flags. The two bytes at +50 must both be zero. References disagree on whether the high byte is padding. Collision subrecords and header extensions at 16 and 32 are outside the reader.
- Settings expose filter paths and IDs. Wind and link tables have bounds checks only, including 8-byte link nodes. Their nonempty layouts and nonzero filter paths have generated coverage.
- The editor starts hit flags at byte 94. The template and REE-Lib leave two additional bytes there. Both original files contain zero throughout this range. The reader returns `header_bytes_94_103` unchanged. The [tests](../../tests/cli/directory_tests.py) use distinct markers, invalid pointers, overlaps, truncation, nonfinite floats and a version 24 control.

With `--mesh`, `matched_names` counts exact terminal names per group. `joint_hashes` reports each distinct nonzero hash from groups, nodes and collisions. It compares case-sensitive ASCII mesh names encoded as UTF-16LE using MurmurHash3 x86_32 with seed 0xffffffff. Only a single matching bone yields a zero-based index. Zero candidates and ambiguous matches both retain a null index. The comparison neither reconstructs node ancestry nor applies forces.

Two original files contained 11 groups, 30 nodes, two settings and three model collisions. Independent little-endian reads agreed on every reported field. All 11 terminal names and hashes and all five nonzero collision joint references matched their paired meshes. The five references use two distinct joints. No simulation or write support is implied.
