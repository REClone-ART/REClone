# Source references for engine development

REClone builds native code from [src](../../src/) and [apps](../../apps/). The 1,122 files listed in the manifest excluding notices are offline references. CMake does not compile or install them. Ten upstream repositories are credited below. The [selection report](../../docs/research/ENGINE_SOURCE_SELECTION.md) explains what each new file adds, including unresolved format differences.

The [manifest](manifest.json) maps each functional directory to its repository and pinned revision. For each locally stored entry in `files`, append its original relative path to `root` to locate the local file. The value is its Git blob ID. Both REasy snapshots use `shared_license` to reuse the verified copy installed with the metadata. Use `review_path` for the reconstructed project layout described below.

## Where to start

| Responsibility | Read these files first |
| --- | --- |
| File I/O, type parsing and generated serialization | [FileHandler.cs](serialization/REE-Lib/FileHandler.cs), [RszParser.cs](serialization/REE-Lib/RszParser.cs), [ReeLibGenerator.cs](serialization/REE-Lib.Generators/ReeLibGenerator.cs) |
| Resource resolution and containers | [Workspace.cs](serialization/REE-Lib/Data/Workspace.cs), [archive readers](serialization/REE-Lib/Pak/), [RSZ containers](serialization/REE-Lib/RszFile/) |
| Independent RSZ and scene layouts | [RSZ reader and writer](asset_formats/file_handlers/rsz/rsz_file.py), [older scene layout](asset_formats/file_handlers/rsz/scn_19/scn_19_structure.py), [prefab layout](asset_formats/file_handlers/rsz/pfb_16/pfb_structure.py) and [registry patching](asset_formats/utils/type_registry_patcher.py) |
| Conflicting version and type evidence | [Game profiles and boundaries](../../docs/development/FORMAT_PROFILES.md), [separate DD2 schema](schema_variants/resources/data/dumps/rszdd2.json), [Monster Hunter patches](scene_binding/addons/ReachForGodot/game_config/global/rsz_patches.json) |
| Variable tables and embedded containers | [UVarFile.cs](serialization/REE-Lib/RszFile/UVarFile.cs), [UVAR layout](binary_layouts/RE_Engine_UVAR.bt), [RSZFile.cs](serialization/REE-Lib/RszFile/RSZFile.cs) |
| Geometry, materials and textures | [MeshFile.cs](serialization/REE-Lib/OtherFiles/MeshFile.cs), [MdfFile.cs](serialization/REE-Lib/OtherFiles/MdfFile.cs), [TexFile.cs](serialization/REE-Lib/OtherFiles/TexFile.cs) |
| Independent asset layout checks | [mesh_file.py](asset_formats/file_handlers/mesh/mesh_file.py), [tex_file.py](asset_formats/file_handlers/tex/tex_file.py), [mdf_file.py](asset_formats/file_handlers/mdf/mdf_file.py), [dxgi.py](asset_formats/file_handlers/tex/dxgi.py) |
| Mesh and texture selection | [Mesh registry](asset_formats/file_handlers/mesh/profiles/__init__.py), [version pairs](asset_formats/file_handlers/mesh/profiles/base.py), [constants and bounds](asset_formats/file_handlers/mesh/models.py), [game keys](asset_formats/utils/game_keys.py), [texture layouts](asset_formats/file_handlers/tex/profiles.py), [texture flags](asset_formats/file_handlers/tex/flags.py) |
| Scene posing and lit draws | [ScenePoser](asset_formats/file_handlers/motion/scene_poser.py), [SceneLitDrawer](asset_formats/file_handlers/mesh/scene_lit.py) and [shared resource lookups](asset_formats/utils/resource_file_utils.py) |
| Skeleton roles and shader profiles | [Joint mapping](asset_formats/file_handlers/mesh/blender/mapping.py), [SDF target profiles](asset_formats/file_handlers/sdf/profiles/re_engine_profiles.py), [SPIR-V reflection](asset_formats/file_handlers/sdf/spirv.py) and [dependency limits](../../docs/research/ANIMATION_SHADER_EVIDENCE.md) |
| Compressed texture pages | [REasy GDeflate wrapper](asset_formats/file_handlers/tex/gdeflate.py) and [GDeflateNet tile header](compression/GDeflateNet/TileStreamHeader.cs) |
| Draw and material checks | [Geometry constraints](asset_formats/file_handlers/mesh/canonical_contract.py), [index padding and attribute utilities](asset_formats/file_handlers/mesh/contract_utils.py), [descriptor layout](asset_formats/file_handlers/mdf/material_layout.py) |
| Document management, patching and loading | [Editor core](editor/ContentEditor.Core/), [resource handlers](editor/ContentPatcher/ResourceHandlers/), [mesh loader](editor/ContentEditor.App/CustomizedFileLoaders/MeshLoader.cs) |
| Application and scene updates | [MainLoop.cs](editor/ContentEditor.App/MainLoop.cs), [Scene.cs](editor/ContentEditor.App/EngineObjects/Scene.cs), [components](editor/ContentEditor.App/EngineObjects/Components/) |
| Animation and rendering | [Animator.cs](editor/ContentEditor.App/Graphics/Animator.cs), [OpenGLRenderContext.cs](editor/ContentEditor.App/Graphics/OpenGLRenderContext.cs), [shader sources](editor/ContentEditor.App/Shaders/) |
| Runtime type comparison | [API.h](runtime_sdk/include/reframework/API.h), [API.hpp](runtime_sdk/include/reframework/API.hpp), [type layouts](runtime_sdk/shared/sdk/RETypeLayouts.hpp), [type declarations](runtime_sdk/shared/sdk/types/) |

## Origin and scope

| Upstream revision | Scope excluding licenses | Terms |
| --- | --- | --- |
| [CAPCOM-TD-OSS/REDox](https://github.com/CAPCOM-TD-OSS/REDox/tree/8b4cfb27db29fb24168923cccaaf06851cb33300) | 12 token, document and serialization references | [Apache 2.0, Capcom](structured_data/LICENSE) |
| [alphazolam/RE-Engine-010-Templates](https://github.com/alphazolam/RE-Engine-010-Templates/tree/96b84be60ba0792b0fab470b505dbbe39143cd77) | 5 binary templates for MESH, TEX, MDF, UVAR and MOTBANK | [MIT, alphaZomega](binary_layouts/LICENSE) |
| [kagenocookie/ReachForGodot](https://github.com/kagenocookie/ReachForGodot/tree/665d1badcced0b6c45fc35e8713f5490d544504c) | 3 transform, mesh and material binding examples plus one shared patch table | [MIT, shadowcookie](scene_binding/LICENSE) |
| [seifhassine/REasy](https://github.com/seifhassine/REasy/tree/51336e71740970d350af1a2827ce82d8bdfaf2da) | 3 asset readers, 23 mesh registry files, mesh constants, game keys, DXGI, texture profiles, flags, two geometry validation modules, the material descriptor layout, 12 serialization modules, joint constraints, material previews and particle evaluation, the [motion bank reader](asset_formats/file_handlers/motbank/motbank_file.py), [246 additional format, scene and runtime references](../../docs/research/UPSTREAM_RECOVERY.md) and [four scene and texture references](../../docs/research/ENGINE_SOURCE_SELECTION.md#scene-posing-lit-draws-and-compressed-texture-pages) | [MIT, Battlezone](../../resources/metadata/LICENSE.txt) |
| [kagenocookie/REasy](https://github.com/kagenocookie/REasy/tree/d146091c39879384d37e688f0e0259252b31ae90) | Separate DD2 schema for CRC and field comparison | [MIT, Battlezone](../../resources/metadata/LICENSE.txt) |
| [RE-Engine-Lib](https://github.com/kagenocookie/RE-Engine-Lib/tree/b207aebb3fd29b5c39096ca69ff5691bc8bdd2f9) | Complete library including 167 C# and project files, the solution, README and two configuration files | [MIT, shadowcookie](serialization/LICENSE) |
| [REE-Content-Editor](https://github.com/kagenocookie/REE-Content-Editor/tree/d665a8e658a0c6f59e0eda9bf4cf19d1bff466d1) | 529 application, core, patcher, shader and project files | [MIT, shadowcookie](editor/LICENSE) |
| [GDeflateNet](https://github.com/neptuwunium/GDeflateNet/tree/4e3918f6f6b508210d812b87684528a2c83b93a9) | 5 managed wrapper and project files for the editor | [MIT](compression/LICENSE) |
| [REFramework](https://github.com/praydog/REFramework/tree/19a0010086fe5a9d03288cfa69e88e1ccfe96ef5) | 69 selected API, SDK, type and resource files | [MIT, praydog](runtime_sdk/LICENSE) |
| [kananlib](https://github.com/cursey/kananlib/tree/2fa8346776be7117e9530ba88d3a6e474e18c0f6) | 7 utility headers required by SDK includes | [Boost 1.0](sdk_support/LICENSE) |

The editor pins both RE-Engine-Lib and GDeflateNet as submodules. Its project files expect those directory names. The [SDK build definition](https://github.com/praydog/REFramework/blob/19a0010086fe5a9d03288cfa69e88e1ccfe96ef5/CMakeLists.txt) specifies the kananlib revision. Keep these relationships when refreshing the snapshot.

The selected REasy files include the mesh registration dependencies. Running the upstream readers still needs binary helpers, material and enum modules, and native extensions. Some use Python 3.15 lazy imports. REClone only reads their source text in tests. No REasy installation is required.

## Verify or reconstruct offline

From the repository root, run the tests and optionally create a source tree for review. The second command needs a new destination. It verifies the original bytes, copies the files into their expected relative locations and leaves tracked files untouched. No network access or IDE is needed.

```bash
python3 -m unittest discover -s tests/tools -p test_engine_references.py
python3 tools/stage_references.py validation/references
```

The tests check the ten C# project files and their local project links, quoted SDK and shader includes, and SDK imports under `sdk/`, `utility/` and `reframework/`. Source review has no dependency on a running game.

These checks do not build the upstream applications. The editor still needs its external packages, configuration assets, compiled platform shaders and native libraries. The SDK still relies on the platform SDK, GLM, spdlog, hde64 and bddisasm. Runtime layout observations require separate verification before use in a disk format. Keep private game files outside Git.

### Constraint, material and effect references

The [JCNS reader](asset_formats/file_handlers/jcns/decode.py) and [evaluator](asset_formats/file_handlers/jcns/evaluate.py) show how layout records become a constraint program. Compare them with [fastjcns](asset_formats/native/fastjcns.cpp) and the [versioned layouts](../../resources/metadata/jcns). For surface evaluation, [fastsurface](asset_formats/native/fastsurface.cpp) handles graph data and [fastmatpreview](asset_formats/native/fastmatpreview.cpp) handles preview commands. [fastefx](asset_formats/native/fastefx.cpp) covers effect lifetimes and [fastparticles](asset_formats/native/fastparticles.cpp) covers particle simulation. These Python extension sources depend on external host interfaces. The native REClone targets do not compile or install them.
