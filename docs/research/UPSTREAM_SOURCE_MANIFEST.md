# Focused source manifest

Use [layout_sources.json](layout_sources.json) for exact file identities and [material_metadata.json](material_metadata.json) for local dataset blobs. The project keeps [legacy pins](upstream_inventory.json) and [component pins](component_inventory.json). Consult notices at each exact revision and in nested dependencies. License hints reflect repository metadata. Treat every implementation here as an independent layout study.

| Repository | Revision | License hint |
|---|---|---|
| [seifhassine/REasy](https://github.com/seifhassine/REasy/tree/51336e71740970d350af1a2827ce82d8bdfaf2da) | `51336e71740970d350af1a2827ce82d8bdfaf2da` | MIT |
| [kagenocookie/RE-Engine-Lib](https://github.com/kagenocookie/RE-Engine-Lib/tree/b207aebb3fd29b5c39096ca69ff5691bc8bdd2f9) | `b207aebb3fd29b5c39096ca69ff5691bc8bdd2f9` | MIT |
| [NSACloud/RE-Mesh-Editor](https://github.com/NSACloud/RE-Mesh-Editor/tree/622daa75b41ec622c3444ecb44ef31a651692687) | `622daa75b41ec622c3444ecb44ef31a651692687` | GPL-3.0 |
| [maxhorng/sf6-mod-viewer](https://github.com/maxhorng/sf6-mod-viewer/tree/6a0280d6f69c360ed0401ee225f430b2270f2fa3) | `6a0280d6f69c360ed0401ee225f430b2270f2fa3` | [GPL-3.0](https://github.com/maxhorng/sf6-mod-viewer/blob/6a0280d6f69c360ed0401ee225f430b2270f2fa3/LICENSE) |
| [Monkeysama/MMTR-Workbench](https://github.com/Monkeysama/MMTR-Workbench/tree/516a7822e715bfe607ae0b663642ea105afce3fd) | `516a7822e715bfe607ae0b663642ea105afce3fd` | [MIT](https://github.com/Monkeysama/MMTR-Workbench/blob/516a7822e715bfe607ae0b663642ea105afce3fd/LICENSE) |
| [alphazolam/fmt_RE_MESH-Noesis-Plugin](https://github.com/alphazolam/fmt_RE_MESH-Noesis-Plugin/tree/7950d27bf521f90bf250a9d43239957018d2a294) | `7950d27bf521f90bf250a9d43239957018d2a294` | Review |
| [alphazolam/RE-Engine-010-Templates](https://github.com/alphazolam/RE-Engine-010-Templates/tree/96b84be60ba0792b0fab470b505dbbe39143cd77) | `96b84be60ba0792b0fab470b505dbbe39143cd77` | MIT |
| [kagenocookie/REE-Lib-Resources](https://github.com/kagenocookie/REE-Lib-Resources/tree/3f14ace91dff014b3767f124e5c67212e35c02e1) | `3f14ace91dff014b3767f124e5c67212e35c02e1` | MIT |
| [Ekey/REE.PAK.Tool](https://github.com/Ekey/REE.PAK.Tool/tree/d22c15314e84eecd31480acfe692092c48043ac0) | `d22c15314e84eecd31480acfe692092c48043ac0` | Review |
| [eigeen/re-tex](https://github.com/eigeen/re-tex/tree/e229551538915aa98227562268694c7735cfe55c) | `e229551538915aa98227562268694c7735cfe55c` | GPL-3.0 |
| [PredatorCZ/RevilLib](https://github.com/PredatorCZ/RevilLib/tree/e17f9718ea571f040a7e1f331c28a4d45a6066b5) | `e17f9718ea571f040a7e1f331c28a4d45a6066b5` | GPL-3.0 |
| [Backporter/PS4-RE-TEX](https://github.com/Backporter/PS4-RE-TEX/tree/88111d15d9209fb838fb98c200653011c61f106c) | `88111d15d9209fb838fb98c200653011c61f106c` | Review |
| [SlickAmogus/REToolCustom](https://github.com/SlickAmogus/REToolCustom/tree/fe4f2379dc9149cd8f78982ff7bf2ed0fe314d4e) | `fe4f2379dc9149cd8f78982ff7bf2ed0fe314d4e` | Review |
| [Dimcirui/REE-JCNS-Editor](https://github.com/Dimcirui/REE-JCNS-Editor/tree/5bf8bba31d3eae9f222cc04666f97564e43d61a3) | `5bf8bba31d3eae9f222cc04666f97564e43d61a3` | Review |
| [Dimcirui/REE-JCNS-Template](https://github.com/Dimcirui/REE-JCNS-Template/tree/a2e0456c733c4e29638946ac919103efdd3bf25b) | `a2e0456c733c4e29638946ac919103efdd3bf25b` | MIT |
| [XenonBaruku/REE-JCNS-Template](https://github.com/XenonBaruku/REE-JCNS-Template/tree/39b744467cfb1333f3a0f427d46db97b21a2339d) | `39b744467cfb1333f3a0f427d46db97b21a2339d` | MIT |
| [NSACloud/RE-Chain-Editor](https://github.com/NSACloud/RE-Chain-Editor/tree/54ed5d41a6360511b4b314c80e9b459032b32688) | `54ed5d41a6360511b4b314c80e9b459032b32688` | GPL-3.0 |

## DMC5 decision

REasy file_handlers/mesh/profiles/dmc5_profile.py records the internal and external pair, trailing eight bytes, legacy buffer arithmetic and even-aligned index ranges. REE-Lib/OtherFiles/MeshFile.cs lines 2000–2004 separate RE7 from DMC5, RE2 and RE3. REasy file_handlers/tex/profiles.py and REE-Lib/OtherFiles/TexFile.cs line 197 select legacy TEX.11. The Noesis fmt_RE_MESH.py table supplies a cross-check for the x64 root and the physical suffixes. The pinned project tables resolve texture and master material versions. This evidence justifies strict synthetic exercises. Keep original validation and in-game acceptance unclaimed. Continue development with generated fixtures.

Ekey/REE.PAK.Tool at the revision above supplies Projects/DMC5_STM_Release.list, Git blob `2746fb321157b0de499f2d4adfa5190b0c83e669`. Its size and SHA-256 are pinned by [the existing path catalog](../../resources/metadata/ekey.json). Keep the dictionary optional.

The [SF6 Viewer layout study](MDF2_LAYOUT_REGISTRY.md#sf6-viewer-inspection) uses the pinned reader and writer as research references. The viewer credits RE Mesh Editor and Workbench credits REasy. No implementation code from these sources is included in the inspector. Keep the optional SF6 dictionary private. Its catalog entry pins Git blob `3ab0134304f4a6e5081bd6d19741c189be2a7735`, byte length and SHA-256.

The [SF6 REasy study](MDF2_LAYOUT_REGISTRY.md#sf6-reasy-inspection) uses the existing MIT [REasy revision](https://github.com/seifhassine/REasy/tree/51336e71740970d350af1a2827ce82d8bdfaf2da). [File identities](layout_sources.json) cover packed serialization, descriptor validation and MMTRS references. The writer and validator belong to the same project. Related forks and the Workbench reader do not supply independent retail evidence. The native checks and fixtures were implemented independently.

The [packed material inventory](MDF2_PACKED_PROFILES.md#sources-and-counting-rules) records 119 lists at the primary revisions and eleven historical snapshots. The [version comparisons](MDF2_PACKED_PROFILES.md#version-conflicts) distinguish older DD2 and Onimusha builds from their updates. The [MMTRS family study](MDF2_LAYOUT_REGISTRY.md#sf6-mmtrs-families) extends the same REasy pin with the family loader, exact duplicate-copy rules and level counts. Path inventories establish associations only. Generated fixtures and independently written checks exercise the readers without redistributing the additional lists.

## SF6 indirect material reads

The [PS 6.6 field study](SF6_DXIL.md) compares the existing REasy and MMTR-Workbench pins with [Microsoft DirectXShaderCompiler](https://github.com/microsoft/DirectXShaderCompiler/tree/b6a4228f970e6900a4caaf54e8ba95bf0d22f939) at `b6a4228f970e6900a4caaf54e8ba95bf0d22f939`. The [license file](https://github.com/microsoft/DirectXShaderCompiler/blob/b6a4228f970e6900a4caaf54e8ba95bf0d22f939/LICENSE.TXT) contains the LLVM University of Illinois/NCSA license and additional notices. This targeted source review adds no compiler dependency. The fixture generator compiles original HLSL using the release identified in the field study.

The [bound array evidence](SF6_DXIL.md#finite-srv-arrays) uses the same compiler revision. It follows register range construction, the unbounded count marker, the lowering of an element index to an absolute register and the validator's interval rules. The texture wrapper shapes come from generated PS 6.6 programs. They apply to the pinned compiler profile. REasy and Workbench supply comparison cases with different index and material conventions.

The [explicit mip study](SF6_DXIL.md#explicit-mip-sampling) uses the same DXC pin and license. It compares the opcode definition with the emitted call, separate sampler metadata, handle annotations, coordinate and offset counts, and literal encodings. The compiler and its validator share one lineage. Nine additional generated programs exercise this subset without game data or a graphics driver.

The [implicit mip study](SF6_DXIL.md#implicit-mip-sampling) compares the same DXC revision's instruction definitions, lowering, documentation and validator against ten more generated programs. The pinned MIT REasy reader identifies the sampling family. The exact distinction between an unused clamp and a literal zero comes from DXC and its output. Neither source establishes which mip a game uses.

The [biased sampling study](SF6_DXIL.md#biased-sampling) checks opcode 61, the two trailing float operands and the immediate bias limits at the same DXC revision. Seven additional generated programs exercise the native reader. Compiler and validator probes distinguish the emitted bias from an HLSL literal outside the allowed interval. The study adds no upstream code or game assets.

The [explicit gradient study](SF6_DXIL.md#explicit-gradients) checks opcode 63 at the same DXC revision. It compares the DXIL shape table, instruction accessors, lowering and validator with seven new generated reader fixtures. Separate compiler probes distinguish array slices from spatial components, confirm three lanes for cube gradients and show that DXV accepts some undefined active lanes. The reader requires complete gradients. The same source and license scope applies.

The [comparison sampling study](SF6_DXIL.md#comparison-sampling) uses the same pinned DXC source and notices. It checks opcode 64, argument order, sampler type and mode, both annotation words and validator restrictions against eight new generated reader fixtures. DXC accepts cube arrays and rejects 3D comparison sampling. The reader's existing texture projection excludes cube arrays. The compiler and DXV provide evidence from one toolchain.

The [level-zero comparison study](SF6_DXIL.md#level-zero-comparisons) checks opcode 65 at the same DXC revision under the same license. Eight additional PS 6.6 fixtures exercise the native reader. The instruction table, lowering and generated calls identify the final float as the comparison value. Microsoft’s [HLSL reference](https://learn.microsoft.com/en-us/windows/win32/direct3dhlsl/dx-graphics-hlsl-to-samplecmplevelzero) describes the level-zero request. Separate controls distinguish the similar declaration types of opcodes 60, 62 and 74 and the later explicit-LOD comparison in shader model 6.7.

The [texture gather study](SF6_DXIL.md#texture-gathers) uses the same pinned DXC source and notices. Eleven new PS 6.6 fixtures exercise opcodes 73 and 74. The generated instruction accessors, lowering and compiled calls place the comparison reference at argument 10, conflicting with a constant that lists 11. The reader distinguishes direct integer offsets, numeric conversions and bitcast float operands. Compiler and validator controls establish the encoded forms only.

The [resource access study](SF6_DXIL.md#resource-access-checks) checks opcode 71 against the same pinned DXC source and notices. Eleven new PS 6.6 fixtures exercise the scalar resource return layouts, direct status extraction, consumer order and integer, float and select uses. A separate compiler study reproduced 144 generated outcomes. It found 120 checks across 119 programs. The other 25 programs included a clamp-only sample with the tiled-resources feature flag and no check. The compiler and DXV belong to the same toolchain.

The [LOD query study](SF6_DXIL.md#lod-queries) uses the same pinned Microsoft DXC revision and notices. Nine original PS 6.6 fixtures test opcode 81, spatial coordinates, sampler provenance and direct use of a query result as a mip. The compiler emits a constant mode. DXV also accepts some nonconstant modes, so the reader requires a known flag for attribution. No compiler sources or SDK binaries are bundled.

The [sampler heap study](SF6_DXIL.md#sampler-descriptor-heaps) uses the same pinned DXC source and notices. Four new PS 6.6 fixtures complement eight existing heap sampler controls. Separate compiler probes covered 111 HLSL programs, 35 textual DXIL inputs and 12 container feature substitutions. DXC and DXV accepted three assignments that conflict with the [HLSL heap rules](https://microsoft.github.io/DirectX-Specs/d3d/HLSL_SM_6_6_DynamicResources.html#resourcedescriptorheap-and-samplerdescriptorheap). The reader checks the selector and annotation on each handle independently. Only original generated fixtures accompany the reader.

## SF6 member declarations

The [MMTR study](MMTR_MEMBER_INSPECTION.md) extends the same SF6 source group in [layout_sources.json](layout_sources.json). It records the program reader, writer, hash bytes, cache extents and descriptor comparison. The [REasy notice](https://github.com/seifhassine/REasy/blob/51336e71740970d350af1a2827ce82d8bdfaf2da/LICENSE.txt) and [Workbench notice](https://github.com/Monkeysama/MMTR-Workbench/blob/516a7822e715bfe607ae0b663642ea105afce3fd/LICENSE) are MIT. Workbench and the [REasy fork](https://github.com/kagenocookie/REasy/blob/d146091c39879384d37e688f0e0259252b31ae90/file_handlers/mmtr/material_family.py#L63-L85) share upstream work. Keep ancestry visible when counting independent evidence.

The December 2026 follow-up kept the 210 repository pins and examined 110 additional repository identities. Of those, GitHub identified 105 forks and five separate projects. Eight forks had an immediate parent other than the network root. Fifteen of the 210 default branch tips differed from the pins. Compare those tips separately. The 125 additional or changed trees contained 41 Git links to 15 dependency revisions. The following differences affect the choice of material profile.

| Source at the compared revision | Consequence for SF6 |
|---|---|
| [RE-Mesh-Editor-BlendShape](https://github.com/Dimcirui/RE-Mesh-Editor-BlendShape/blob/568d4de2a2f73f16da7cdcc3cde6d3f08ac54a75/modules/mdf/file_re_mdf.py#L500-L534) and [a REasy fork](https://github.com/FarshadGrayson/REasy/blob/a40e143c14058aeb79edba8f5adb5542fc60d209/file_handlers/mdf/mdf_file.py#L122-L142) | The .31 row places the bake field before the shader. Matching offsets leave the redirect convention to be checked separately. |
| [Earlier RE-Engine-Lib](https://github.com/kagenocookie/RE-Engine-Lib/blob/b75e95ce1ce78db4bdfbe4aa89d90fb42f2ebf21/REE-Lib/OtherFiles/MdfFile.cs#L79-L136) and [ree-pak-gui](https://github.com/eigeen/ree-pak-gui/blob/41e04848cd55fec335dd89b7326fe15f2734d9a4/crates/ree-formats/src/mdf.rs#L163-L200) | Their field gates imply 80 bytes at .31. The extra 20 bytes begin at .32. |
| [Later RE-Engine-Lib](https://github.com/kagenocookie/RE-Engine-Lib/blob/7ee847c8663e00223fb72a8435a72eae3f7383d4/REE-Lib/OtherFiles/MdfFile.cs#L62-L122) and its [index list reader](https://github.com/kagenocookie/RE-Engine-Lib/blob/7ee847c8663e00223fb72a8435a72eae3f7383d4/REE-Lib/OtherFiles/MdfFile.cs#L373-L411) | A 100-byte row at .31 places the shader first. A nonzero final pointer selects eight offsets. Keep this interpretation separate from the packed per-level pairs. |
| [ree-mmtr-downgrader](https://github.com/ricochhet/ree-mmtr-downgrader/blob/bb1ca70730b152832217486d0ec38ec64347e889/mmtr.go#L11-L37) | The 272-byte row with four or five sets provides no mapping to the SF6 external revisions. |

These are source comparisons. The additional observations do not replace the audited pins or confer rights to redistribute source or assets. Compare the changed Git blobs against the exact shared ancestor or recorded fork pin before reopening semantic work.
