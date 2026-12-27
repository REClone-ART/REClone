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

Record newly observed upstream commits separately. Compare the changed Git blobs against the exact shared ancestor or recorded fork pin before reopening semantic work. Do not silently advance a target.
