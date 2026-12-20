# Choosing references for independent asset loading

REClone already has a native scene graph, archive catalog, binary I/O and a partial RSZ implementation. The next asset reader needs to connect a component to its mesh, material and textures. The initial review selected **19 unique reference files** for comparing layouts and object ownership.

The [GitHub topic](https://github.com/topics/re-engine) search returned 65 repositories including forks. We screened descriptions for standalone asset handling and the projects named in the handoff. We compared all 8,308 blob paths and Git IDs in 35 pinned trees, including 24 topic results and 11 additional sources. We read selected source files and root licenses. This was an inventory comparison, with no claim of a line-by-line code audit or a test of every upstream application.

## Game profiles and serialization

The [current inventory and compatibility limits](../development/FORMAT_PROFILES.md) cover the complete RE-Engine-Lib and REE-Lib-Resources snapshots. A recheck of all 35 default branch heads in the comparison below found changes in two projects. The [editor update](https://github.com/kagenocookie/REE-Content-Editor/compare/cf63f539f79663825e94812d216860080e4d9ea6...d665a8e658a0c6f59e0eda9bf4cf19d1bff466d1) changes disk-path matching and the ImageSharp dependency in two existing reference files. Both are included. The REFramework change affects only a Lua regression test outside our selection. The table below preserves the original review counts.

## Static model compatibility review

The comparison against [REClone after the header reader](https://github.com/REClone-ART/REClone/tree/48033ac497df5b87bcfa56fc782d757193e0a3ac) covered the default branch tips of all 35 projects in the [original inventory](#repository-comparison). Their 8,308 blob paths include documentation, tools and assets. Only REFramework had moved from the recorded pins. Its [new revision](https://github.com/praydog/REFramework/tree/7c142f2dcfbed3d53284af0844d60cb454c9d403) changed a Lua regression test outside the selection. All 836 existing source-manifest entries, including notices, retained their upstream Git IDs. The review compared inventories and read selected implementations. It did not build every upstream project.

### Three additional source files

The private [static model comparison](../development/RE2_STATIC_MODELS.md) exposed two traps. Counting a padding word as a triangle index shifts subsequent draws. Pairing MDF rows with mesh slots by position swaps the two materials. The existing readers explain the binary fields. Three REasy references at the same pin make the constraints easier to check independently.

| File | Question it answers |
| --- | --- |
| [canonical_contract.py](../../third_party/references/asset_formats/file_handlers/mesh/canonical_contract.py) | How do ordered submeshes partition a group's vertex and allocated index ranges? |
| [contract_utils.py](../../third_party/references/asset_formats/file_handlers/mesh/contract_utils.py) | How are alignment words checked separately from indices, and how are vertex elements bounded? |
| [material_layout.py](../../third_party/references/asset_formats/file_handlers/mdf/material_layout.py) | Which descriptor names must be distinct and how is parameter storage sized? |

These modules are offline review material. The [native reader](../../src/render/re2_static_model.cpp) uses REClone's own binary I/O, resource paths and header checks. It has no Python, NumPy or Qt runtime dependency. The upstream [material resolver](https://github.com/seifhassine/REasy/blob/51336e71740970d350af1a2827ce82d8bdfaf2da/file_handlers/mesh/material_resolver.py) also manages preview workers and shader contexts. Only its name-matching behavior is relevant here. The [texture path editor](https://github.com/seifhassine/REasy/blob/51336e71740970d350af1a2827ce82d8bdfaf2da/file_handlers/mdf/texture_paths.py) implements Qt completion.

### Coverage and remaining work

| Area | Evidence and decision |
| --- | --- |
| Binary I/O, serialization and catalogs | The existing REE-Lib snapshot already contains the C# sources. The eight RE_RSZ baselines, eight REasy baselines and fourteen research entries remain separate from the seven installed schemas. Additional RE:Dox document types cannot establish binary compatibility. |
| Resources and archives | All 25 dictionary pins matched Ekey's Git objects. Eight lists are installed and 17 remain optional. Keep the native archive reader and use only the selected game's list. |
| Scenes and prefabs | RE2 table checks and RE3 field decoding have different wire layouts. No new evidence supports applying the RE2 metadata patches, type cache, prefab property guesses or effect definitions globally. Editing still requires round-trip evidence. |
| Geometry and materials | The new reader covers a measured static subset. Multiple LODs, animation weights and auxiliary geometry need samples that exercise them. Keep conversion and authoring tools external. |
| Textures and rendering | Existing texture profiles, channel tables, DXGI identifiers, editor shaders and renderer sources cover the next comparisons. Check actual TEX mip extents, pixel formats and channels before choosing a decoder. A master material path alone does not determine shader behavior. |
| Animation, collision, effects and sound | REE-Lib and the existing motion, joint, collision and sound tables cover format research. Executing tracks, simulating contacts, effect playback and audio decoding are separate capabilities. The Vorbis codebook is outside index lookup. |
| Runtime and editor | The editor snapshot includes application, scene and render sources. Missing C# files in that tree are test code. Godot, Blender, live SDK integrations and compiled UI shaders do not supply a standalone runtime. Frame scheduling, graphics integration and editing remain native development work. |

The [REasy inventory](../../resources/metadata/inventory.json) has 348 entries. Excluding 46 dump-related entries and 22 path lists leaves 264 JSON paths, 15 compressed sound indexes and one Vorbis binary. **All 279 JSON and sound index paths are represented.** This measures coverage, not uniform revision identity. The 73 game tables and 198 asset tables matched their own pinned Git objects after normalizing line endings for six shared JSON files. The installed bytes passed their original SHA-256 checks. No schema, dictionary or metadata replacement was needed.

## Which files answer which questions?

| Question | Existing source | Additional evidence |
| --- | --- | --- |
| Can we separate the editable document from its serialization? | [RSZ reader and writer](../../src/rsz/) | [RE:Dox tokens](../../third_party/references/structured_data/src/REDox/DToken.cs), [document storage](../../third_party/references/structured_data/src/REDox/Document.Internal.cs), [container writer](../../third_party/references/structured_data/src/REDox/Document.TokenWriter.cs) and [converter interfaces](../../third_party/references/structured_data/src/REDox/Serialization/). Keep RSZ offsets, opaque data, duplicate names and byte order under REClone's control. |
| Which geometry layout is plausible? | [MeshFile.cs](../../third_party/references/serialization/REE-Lib/OtherFiles/MeshFile.cs) | [MESH template](../../third_party/references/binary_layouts/RE_Engine_MESH.bt) for an independent view of headers, vertex data and indices. |
| How are texture formats and mip sizes represented? | [TexFile.cs](../../third_party/references/serialization/REE-Lib/OtherFiles/TexFile.cs) | [TEX template](../../third_party/references/binary_layouts/RE_Engine_TEX.bt) and [DXGI table](../../third_party/references/asset_formats/file_handlers/tex/dxgi.py). A tightly packed size alone cannot establish the stored row pitch. |
| How are properties and texture slots related? | [MdfFile.cs](../../third_party/references/serialization/REE-Lib/OtherFiles/MdfFile.cs) | [MDF template](../../third_party/references/binary_layouts/RE_Engine_MDF.bt) and [material conversion](../../third_party/references/scene_binding/addons/ReachForGodot/RszInterop/Converters/MdfConverter.cs). Preserve ordered slots until duplicate handling is verified. |
| Which object owns the transform and mesh? | [REClone scene graph](../../src/scene/scene_graph.cpp) | [Transform](../../third_party/references/scene_binding/addons/ReachForGodot/Components/RETransformComponent.cs) and [mesh component](../../third_party/references/scene_binding/addons/ReachForGodot/Components/REMeshComponent.cs). Check scale order, handedness and field ownership before adopting any conventions. |

## Follow-up comparison of three REasy readers

The following three files extend the initial selection at the same [REasy revision](https://github.com/seifhassine/REasy/tree/51336e71740970d350af1a2827ce82d8bdfaf2da). They add no runtime dependencies. The repository comparison below retains its initial counts.

- [Mesh header](../../third_party/references/asset_formats/file_handlers/mesh/mesh_file.py#L344-L357) reads magic, version, file size and LOD hash in the same order as REE-Lib. The [upstream RE3 profile](https://github.com/seifhassine/REasy/blob/51336e71740970d350af1a2827ce82d8bdfaf2da/file_handlers/mesh/profiles/re3_profile.py) and [Resistance profile](https://github.com/seifhassine/REasy/blob/51336e71740970d350af1a2827ce82d8bdfaf2da/file_handlers/mesh/profiles/resistance_profile.py) even share a version pair. Require separate game evidence.
- [Texture header](../../third_party/references/asset_formats/file_handlers/tex/tex_file.py#L96-L105) puts legacy mip records at byte 32 and reads mip count before image count. The [texture profiles](https://github.com/seifhassine/REasy/blob/51336e71740970d350af1a2827ce82d8bdfaf2da/file_handlers/tex/profiles.py) associate RE3 with the legacy branch.
- [MDF2 property header](../../third_party/references/asset_formats/file_handlers/mdf/mdf_file.py#L435-L446) uses two signed 16-bit fields at versions 13 through 30. REasy calls the second field `component_locked`. REE-Lib labels it `extraValue`. Agreement on storage width does not settle semantics.

## Legacy asset profiles and remaining dependencies

A second inventory pass compared the same 8,308 upstream entries against [REClone before the profile changes](https://github.com/REClone-ART/REClone/tree/29fd0e2567c59224cdba52861fd34edddfd05491). All 808 entries in the nine-project reference manifest matched their pinned Git objects, including notices. The four omitted RE-Engine-Lib files were its solution, README, editor configuration and ignore file. All its C# sources were already present. The comparison table below preserves the initial baseline.

**Selected 29 additional upstream files** across three projects. CMake continues to build REClone's own [C++ reader](../../src/resource/game_profile.cpp). The imported Python files and binary templates are reference text. The RE2 map is read by the offline [table checker](RE2_TABLES.md).

| Need | Selection and reason |
| --- | --- |
| MESH layout selection | The [registry](../../third_party/references/asset_formats/file_handlers/mesh/profiles/__init__.py) imports 22 modules unconditionally. Keeping all 23 files preserves registration order and dependencies, including the RT base used by both RE2 and RE3. [Game keys](../../third_party/references/asset_formats/utils/game_keys.py) normalize aliases. [Models](../../third_party/references/asset_formats/file_handlers/mesh/models.py) defines the signatures and bounding box fields. |
| TEX layout selection | [Profiles](../../third_party/references/asset_formats/file_handlers/tex/profiles.py) distinguish legacy from packed and stored mip counts. [Flags](../../third_party/references/asset_formats/file_handlers/tex/flags.py) shows which bits have meaning per game. RE2 leaves the type field unused. |
| RE2 container checks | The [version map](../../resources/format_profiles/re2/file_extensions.json) identifies the expected suffixes. The [UVAR template](../../third_party/references/binary_layouts/RE_Engine_UVAR.bt) provides an independent layout for comparing variable records and embedded files with REE-Lib. |

The [shared RE3 and Resistance profile](../../third_party/references/asset_formats/file_handlers/mesh/profiles/re3_resistance_profile.py) derives from DMC5. Its primary pair wins over individual game declarations. The [selector](../../third_party/references/asset_formats/file_handlers/mesh/profiles/base.py) can replace an observed mesh version with a single canonical candidate inferred from the suffix. REClone checks the observed word directly. The alternate read-only pair with header `21011200` still needs independent evidence.

The pinned [Ekey lists](https://github.com/Ekey/REE.PAK.Tool/tree/d22c15314e84eecd31480acfe692092c48043ac0/Projects) for RE2, DMC5, RE3 and Resistance confirm the [eight filename rules](../development/ASSET_TABLES.md#legacy-render-assets). RE3 and Resistance share all three suffixes. RE2 and DMC5 share MDF2.10. A path dictionary cannot validate an asset payload. The two optional dictionaries stayed external.

### Files reviewed and left upstream

- RE:Dox [DElement](https://github.com/CAPCOM-TD-OSS/REDox/blob/8b4cfb27db29fb24168923cccaaf06851cb33300/src/REDox/DElement.cs), [ReferenceResolver](https://github.com/CAPCOM-TD-OSS/REDox/blob/8b4cfb27db29fb24168923cccaaf06851cb33300/src/REDox/Serialization/ReferenceResolver.cs) and [SerializerSettings](https://github.com/CAPCOM-TD-OSS/REDox/blob/8b4cfb27db29fb24168923cccaaf06851cb33300/src/REDox/SerializerSettings.cs) support document traversal, object identity and .NET converter selection. None defines the SCN, PFB or RSZ v8 wire layout. Revisit for editable document design.
- ReachForGodot [MeshConverter](https://github.com/kagenocookie/ReachForGodot/blob/665d1badcced0b6c45fc35e8713f5490d544504c/addons/ReachForGodot/RszInterop/Converters/MeshConverter.cs) and [TextureConverter](https://github.com/kagenocookie/ReachForGodot/blob/665d1badcced0b6c45fc35e8713f5490d544504c/addons/ReachForGodot/RszInterop/Converters/TextureConverter.cs) depend on its Blender/Godot integration. They add no standalone C++ decoder.
- REasy binary I/O, enum services, material shader lookup and native extensions would be needed to run upstream code. REClone already has binary I/O and offline tables. The lazy material lookup is outside mesh registration. The RE2 prefab property map, schema patches, effects and type cache are unnecessary for table bounds and CRC checks. The samples provide no evidence for applying patches.
- The selected editor and SDK snapshots already cover scene components, rendering examples and API declarations. No live process integration or additional archive application is required for offline header checks.

## Boundaries for the RE3 non-RT profile

- For **MESH**, the [filename map](../../resources/format_profiles/re3/file_extensions.json) gives `1902042334`. REE-Lib pairs this with header version `386270720`. RE2 and DMC5 share that header value. The template accepts several values. Preserve both numbers and require independent profile evidence.
- Both **TEX** references treat `190820018` as a legacy layout. All 47 named DXGI constants in the selected REasy module agree with the template. This checks identifiers only. Dimensions, mip ranges, padding, channels and actual pixel output still need binary fixtures.
- For **MDF2** at suffix `13` both sources place the parameter offset before the count. The template labels the following four bytes as a single `uint32`. REE-Lib reads two 16-bit fields, `componentCount` and `extraValue`. Preserve all four bytes and defer that interpretation until verified. A zero upper half alone cannot distinguish the layouts. The separate `.lod.3` template also assumes a fixed group layout where REE-Lib uses flags, so it was excluded.

Run `python3 -m unittest discover -s tests/tools -p "test_*references.py"` to repeat the offline comparisons. The tests inspect declarations as text. No template or imported program runs. A useful next test is a matched, private RE3 mesh and material with their referenced textures, checked for valid ranges, index bounds and correct bindings. Keep the samples out of Git.

## Compatibility and duplication

- The [source inventory](../../third_party/references/manifest.json) retains the original filenames, revisions and Git blob IDs. All 19 new source blobs were absent from the baseline. The reference test checks for duplicated source content. The original `ReClass_Internal_RE9.hpp` and `ReClass_Internal_MHWILDS.hpp` contain identical bytes. Both filenames are used by [conditional includes](../../third_party/references/runtime_sdk/shared/sdk/ReClass.hpp). License notices remain attached to their projects.
- The REasy module reuses its [exact MIT license](../../resources/metadata/LICENSE.txt). The staging tool restores the notice beside the module. The Capcom sources retain Apache 2.0 and their original headers. No DOX-to-RSZ wire compatibility is assumed.
- The C# selections are excerpts for source review. RE:Dox depends on its other .NET types and serialization metadata. ReachForGodot uses Godot, its own import framework and a [different REE-Lib pin](https://github.com/kagenocookie/RE-Engine-Lib/tree/92e62b610efa87266f52b85fc86c55ac9cdb29aa). We excluded that second library copy. No .NET, Godot, Blender or 010 Editor installation is needed for REClone.

## Repository comparison

**Files** counts upstream tree blobs. **Matches** counts paths whose Git blob already occurred anywhere in REClone at [the comparison baseline](https://github.com/REClone-ART/REClone/tree/6da22b1fe8b4ddea2340357fc8952cbf842ed841), including license texts. Same content can appear at different paths. Matching a license says nothing about code reuse. **Added** counts selected source files only. Follow each link for the exact revision.

Terms reflect the pinned root license where found. Unconfirmed means the review did not establish redistribution terms. External dependencies can have separate terms. The new references retain upstream attribution and file bytes.

| Pinned repository | Terms | Files | Matches | Added | Decision |
| --- | --- | ---: | ---: | ---: | --- |
| [CAPCOM-TD-OSS/REDox](https://github.com/CAPCOM-TD-OSS/REDox/tree/8b4cfb27db29fb24168923cccaaf06851cb33300) | Apache-2.0 | 432 | 0 | 12 | Select 12 token, document and serialization files. Leave the .NET runtime external. |
| [alphazolam/RE-Engine-010-Templates](https://github.com/alphazolam/RE-Engine-010-Templates/tree/96b84be60ba0792b0fab470b505dbbe39143cd77) | MIT | 19 | 0 | 3 | Select three MESH, TEX and MDF layout templates. LOD requires more evidence. |
| [kagenocookie/ReachForGodot](https://github.com/kagenocookie/ReachForGodot/tree/665d1badcced0b6c45fc35e8713f5490d544504c) | MIT | 595 | 1 | 3 | Select three transform, mesh and material binding examples. Skip Blender and Godot runtime dependencies. |
| [seifhassine/REasy](https://github.com/seifhassine/REasy/tree/51336e71740970d350af1a2827ce82d8bdfaf2da) | MIT | 1,836 | 260 | 1 | Select DXGI constants and block sizing. Keep the existing data catalogs. |
| [Ekey/REE.PAK.Tool](https://github.com/Ekey/REE.PAK.Tool/tree/d22c15314e84eecd31480acfe692092c48043ac0) | Unconfirmed | 161 | 8 | 0 | Keep the verified path profiles. No second archive application. |
| [cerroverb/REFramework-HDR](https://github.com/cerroverb/REFramework-HDR/tree/598f5730a0c001984f5421add98e5392a869162c) | MIT | 1,488 | 60 | 0 | 1,434 paths match the pinned REFramework tree at the same path and blob ID. |
| [cursey/kananlib](https://github.com/cursey/kananlib/tree/2fa8346776be7117e9530ba88d3a6e474e18c0f6) | BSL-1.0 | 96 | 8 | 0 | Already have the SDK include dependencies. |
| [kagenocookie/RE-Engine-Lib](https://github.com/kagenocookie/RE-Engine-Lib/tree/b207aebb3fd29b5c39096ca69ff5691bc8bdd2f9) | MIT | 172 | 168 | 0 | Already have the binary readers, file handlers, resource classes and generators. |
| [kagenocookie/REE-Content-Editor](https://github.com/kagenocookie/REE-Content-Editor/tree/cf63f539f79663825e94812d216860080e4d9ea6) | MIT | 671 | 530 | 0 | Already have the editor, rendering, animation and scene examples. |
| [kagenocookie/REE-Lib-Resources](https://github.com/kagenocookie/REE-Lib-Resources/tree/3f14ace91dff014b3767f124e5c67212e35c02e1) | MIT | 78 | 6 | 0 | All five RE3 files already present. The global catalog points to moving upstream data. |
| [neptuwunium/GDeflateNet](https://github.com/neptuwunium/GDeflateNet/tree/4e3918f6f6b508210d812b87684528a2c83b93a9) | MIT | 19 | 6 | 0 | Already have managed wrapper sources. No platform binaries required for review. |
| [praydog/REFramework](https://github.com/praydog/REFramework/tree/19a0010086fe5a9d03288cfa69e88e1ccfe96ef5) | MIT | 1,509 | 70 | 0 | Already have the selected API and SDK declarations. Live process support is outside scope. |
| [seifhassine/REasy-Wiki](https://github.com/seifhassine/REasy-Wiki/tree/37cecd9d4fb7910f0cf27086c06974532012482d) | MIT | 98 | 1 | 0 | The pinned RE3 guides cover sound. Defer to audio work. |
| [Aclios/AJT-Tools](https://github.com/Aclios/AJT-Tools/tree/86e8ddac0ea26102e88adef5d043051f95daa58a) | MIT | 51 | 0 | 0 | Alternative binary helpers overlap existing readers. |
| [Gabarsolon/re2-hdr10](https://github.com/Gabarsolon/re2-hdr10/tree/ba3a81bff18291fa112afe37aca1650552fc1824) | MIT | 15 | 0 | 0 | Game-specific HDR support is outside the initial geometry pass. |
| [Havens-Night/REEngine-Modding-Documentation](https://github.com/Havens-Night/REEngine-Modding-Documentation/tree/f4da2d63d92fa154e6f1d7bf1cf2cc82ecad3484) | Unconfirmed | 59 | 0 | 0 | Consult channel naming guides when checking game textures. |
| [King-of-the-all-Cookies/henshuusha](https://github.com/King-of-the-all-Cookies/henshuusha/tree/3988f2de84c2ce3fce46f56b3253fe2d7b84db44) | Apache-2.0 | 80 | 0 | 0 | Separate application with bundled tool plugins. |
| [LartTyler/rsz](https://github.com/LartTyler/rsz/tree/3aea6a2c1eaf40e3552a864e8f827d8f8764970b) | GPL-3.0 | 23 | 0 | 0 | Defer the Rust RSZ implementation. Current task targets visual assets. |
| [NLboom0258/re-material-toolkit](https://github.com/NLboom0258/re-material-toolkit/tree/964495e6c866549158e7bdd56b929422fcbe5f5a) | GPL-3.0 | 165 | 0 | 0 | Consult material tests externally. Avoid bundling tool binaries. |
| [NSACloud/RE-Mesh-Editor](https://github.com/NSACloud/RE-Mesh-Editor/tree/622daa75b41ec622c3444ecb44ef31a651692687) | GPL-3.0 | 169 | 0 | 0 | Keep the Blender implementation as an external comparator. |
| [SilverEzredes/Frame-Debugger](https://github.com/SilverEzredes/Frame-Debugger/tree/c85d6fdd043e83cb6781f179a0bcdda569d617ec) | Unconfirmed | 4 | 0 | 0 | Live frame instrumentation is outside standalone asset loading. |
| [SilverEzredes/MDF-Manager](https://github.com/SilverEzredes/MDF-Manager/tree/63815f611d7372f9a9fbe00c51bbfbef7df79c6d) | Unconfirmed | 41 | 0 | 0 | Separate fork with changed material classes. No root license found. |
| [SilverEzredes/MDF-XL](https://github.com/SilverEzredes/MDF-XL/tree/ebfac8420e2a2fe0d9801e25273f55801fa68bce) | Unconfirmed | 4 | 0 | 0 | Lua material tooling and a Wilds database depend on a game runtime. |
| [Silvris/MDF-Manager](https://github.com/Silvris/MDF-Manager/tree/fa24960ee32ad0c4971c5a668b9efd8354647e13) | Unconfirmed | 32 | 0 | 0 | Compare MDFFile.cs externally. No root license found. |
| [Twelve-eight/rise-to-gu](https://github.com/Twelve-eight/rise-to-gu/tree/07b3694b11781d0b21a38423f1647d379ea6f387) | MIT | 85 | 0 | 0 | Rise assets and MT Framework conversion belong to another game profile. |
| [alphazolam/RE_RSZ](https://github.com/alphazolam/RE_RSZ/tree/871a1d5c4c7b81c60c966d73ee63f4c4413ab56e) | MIT | 31 | 0 | 0 | Keep the independent schema catalog. Defer the editor-specific RSZ template and its external DLL. |
| [alphazolam/fmt_RE_MESH-Noesis-Plugin](https://github.com/alphazolam/fmt_RE_MESH-Noesis-Plugin/tree/7950d27bf521f90bf250a9d43239957018d2a294) | Unconfirmed | 5 | 0 | 0 | Consult the Noesis plugin externally for mesh variants. |
| [beeequeue/remsg](https://github.com/beeequeue/remsg/tree/10fc9dd35c38d8101a2f609bad9370752cf6f6da) | MIT | 32 | 0 | 0 | Defer MSG parsing until localization work. |
| [beeequeue/remsg-editor](https://github.com/beeequeue/remsg-editor/tree/23f9217432b9845c4e0adbc72ab3fe559a80c495) | Unconfirmed | 23 | 0 | 0 | Defer the message editor UI. |
| [ca1e/REngine-MSG-Tool](https://github.com/ca1e/REngine-MSG-Tool/tree/365d9801bb736752beef070dab103b20586a0a19) | GPL-3.0 | 12 | 0 | 0 | Defer localization work. |
| [czastack/RszTool](https://github.com/czastack/RszTool/tree/4b6a0f403c99952f12bd0e3f67184c01a9c9dabc) | Unconfirmed | 123 | 0 | 0 | README says MIT but the pinned tree lacks the referenced license. RSZ readers already exist. |
| [eigeen/ree-pak-rs](https://github.com/eigeen/ree-pak-rs/tree/efc189627a9fcfd3a0771f621014653afe60f73e) | MIT | 39 | 0 | 0 | The native catalog already handles the selected plain archive subset. |
| [maxhorng/sf6-mod-viewer](https://github.com/maxhorng/sf6-mod-viewer/tree/410bdf38f0082c0e11cfc68bb5bade6cc539b687) | GPL-3.0 | 90 | 0 | 0 | SF6-specific material and mesh editing is outside the RE3 profile. |
| [nfh994/MHRUnpack](https://github.com/nfh994/MHRUnpack/tree/68baa6fcd32f476a0ec2e3c7bed297eaf2fa4fcb) | Unconfirmed | 42 | 0 | 0 | Separate Monster Hunter archive utility. |
| [praydog/RE-BHVT-Editor](https://github.com/praydog/RE-BHVT-Editor/tree/f1e16efaad83c6add1f51e9faa351ecfb8db6cae) | MIT | 9 | 0 | 0 | Defer runtime behavior-tree editing until the engine has an execution model. |

## Scene posing, lit draws and compressed texture pages

These four offline files come from the [existing REasy revision](https://github.com/seifhassine/REasy/tree/51336e71740970d350af1a2827ce82d8bdfaf2da) under its [MIT license](../../resources/metadata/LICENSE.txt). Their original paths and Git blob IDs are in the [manifest](../../third_party/references/manifest.json).

| Reference | What to compare in REClone |
|---|---|
| [ScenePoser](../../third_party/references/asset_formats/file_handlers/motion/scene_poser.py) | How sampled layers, rig constraints and joint transforms feed a skinned pose. Validate constraint order against controlled transforms before applying JCNS. |
| [SceneLitDrawer](../../third_party/references/asset_formats/file_handlers/mesh/scene_lit.py) | How posed meshes, bounds, visible LODs, material passes and render targets enter a frame. The upstream preview also requires Qt, NumPy and rendering modules. |
| [Resource lookup](../../third_party/references/asset_formats/utils/resource_file_utils.py) | Both modules use this helper. Its comparison key strips the native root and version suffix. Retain the original path and game profile when resolving physical files in REClone. |
| [GDeflate](../../third_party/references/asset_formats/file_handlers/tex/gdeflate.py) | The texture reader uses this wrapper for compressed pages. Compare its eight-byte header and 64 KiB tile size with [GDeflateNet](../../third_party/references/compression/GDeflateNet/). The wrapper requires a separate native codec. |

The [offline tests](../../tests/tools/test_asset_references.py) compare declarations without importing Python modules or loading native libraries. The C++ build and installed dependencies are unchanged.
