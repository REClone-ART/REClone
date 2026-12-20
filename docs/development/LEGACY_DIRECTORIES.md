# Effect, material, motion and joint directories

The [native directory readers](../../src/resource/legacy_directories.cpp) check a bounded subset of the supplied formats. They open only the requested input and optional mesh. The result describes structure, resource names and cross-file matches. It does not certify playback, shader behavior, particle simulation or semantic equivalence between game builds.

```sh
reclone asset directory smoke.efx.1769669 --profile re2-legacy
reclone asset directory effect.efx.2228526 --profile re3-legacy
reclone asset directory master.mmtr.1808160001 --profile re2-legacy
reclone asset directory master.mmtr.1905100741 --profile re3-legacy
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
| JCNS.11 | One type-15 multi-remap expression, cone input indices and driver table extents using the [v11 layout](../../resources/metadata/jcns/layouts.json). Compares distinct joint names with a supplied mesh | Other expression families, parent semantics and evaluation |
| MOT.78 | Clip and track headers, frame-index extents, bone indices and standalone hashes using the [motion layout](../../third_party/references/serialization/REE-Lib/RszFile/MotFile.cs) | See [joint sampling](MOT78.md) for decoded tracks. Retargeting remains open |
| MOTLIST.99 | [Motion pointer and index tables](../../third_party/references/serialization/REE-Lib/RszFile/MotlistFile.cs), counts empty and tree slots separately and reads embedded motion directories | Shared skeleton ownership, tree payloads and base-list inheritance |
| MOTBANK.3 | [24-byte records](../../third_party/references/serialization/REE-Lib/RszFile/MotbankFile.cs) and bounded UTF-16LE paths in the ASCII subset | Opening dependencies and selecting animation states |

Private checks covered 25 RE2 and 21 RE3 effects with 438 named entries. The RE2 texture field contained a 44-byte value record followed by a 32-bit UTF-16 length including its terminator. The recovered path matched the legacy RE2 dictionary after adding the native root and version suffix. Four RE2 and ten RE3 master materials had 20,224 program records in total. Three JCNS files contained 602 outputs. Each file's distinct joint names matched its paired mesh (45, 20 and 43 respectively).

Nineteen motion lists contained 366 MOT slots, 50 motion-tree slots and 852 empty slots. The standalone motion had 189 bone names. Only 187 matched the selected mesh. Preserve unmatched tracks until a compatible rig or an explicit mapping is available. All 89 references in 17 motion banks matched the legacy RE3 dictionary. They resolved to 71 distinct list paths. Path coverage does not guarantee local file availability.

## Experimental GPU cloth topology

Run `python tools/check_gpuc.py sample.gpuc.5` from the source checkout. This independent probe has **one distinct sample**. It does not modify the [game profile](../../resources/format_profiles/re2/file_extensions.json) or register a runtime layout. The [later GPUC layouts](../../third_party/references/serialization/REE-Lib/OtherFiles/GpucFile.cs) differ.

The tested GCLO file begins with three counts at byte 4 and a table of 64-bit offsets at byte 80. The observed point stride is 96 bytes. Each 12-byte link candidate consists of two unsigned 16-bit indices and two floats. Three 10-bit indices occupy each triangle word. The 190 triangles had 307 unique edges. These matched exactly the subset of 739 links with a final float of 1.0. All 402 active pairs from the padded groups also occurred in the link table. No group reused a point internally. The physical meanings of the floats, control point fields, collision data and solver behavior remain unverified.
