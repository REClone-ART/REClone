# Source references for engine development

REClone builds native code from [src](../../src/) and [apps](../../apps/). The 777 source, shader and project files here are offline references. CMake does not compile or install them. Five upstream license files accompany the sources.

The [manifest](manifest.json) maps each functional directory to its repository and pinned revision. For any entry in `files`, append its original relative path to `root` to locate the local file. The value is its Git blob ID. Use `review_path` for the reconstructed project layout described below.

## Where to start

| Responsibility | Read these files first |
| --- | --- |
| File I/O, type parsing and generated serialization | [FileHandler.cs](serialization/REE-Lib/FileHandler.cs), [RszParser.cs](serialization/REE-Lib/RszParser.cs), [ReeLibGenerator.cs](serialization/REE-Lib.Generators/ReeLibGenerator.cs) |
| Resource resolution and containers | [Workspace.cs](serialization/REE-Lib/Data/Workspace.cs), [archive readers](serialization/REE-Lib/Pak/), [RSZ containers](serialization/REE-Lib/RszFile/) |
| Geometry, materials and textures | [MeshFile.cs](serialization/REE-Lib/OtherFiles/MeshFile.cs), [MdfFile.cs](serialization/REE-Lib/OtherFiles/MdfFile.cs), [TexFile.cs](serialization/REE-Lib/OtherFiles/TexFile.cs) |
| Document management, patching and loading | [Editor core](editor/ContentEditor.Core/), [resource handlers](editor/ContentPatcher/ResourceHandlers/), [mesh loader](editor/ContentEditor.App/CustomizedFileLoaders/MeshLoader.cs) |
| Application and scene updates | [MainLoop.cs](editor/ContentEditor.App/MainLoop.cs), [Scene.cs](editor/ContentEditor.App/EngineObjects/Scene.cs), [components](editor/ContentEditor.App/EngineObjects/Components/) |
| Animation and rendering | [Animator.cs](editor/ContentEditor.App/Graphics/Animator.cs), [OpenGLRenderContext.cs](editor/ContentEditor.App/Graphics/OpenGLRenderContext.cs), [shader sources](editor/ContentEditor.App/Shaders/) |
| Runtime type comparison | [API.h](runtime_sdk/include/reframework/API.h), [API.hpp](runtime_sdk/include/reframework/API.hpp), [type layouts](runtime_sdk/shared/sdk/RETypeLayouts.hpp), [type declarations](runtime_sdk/shared/sdk/types/) |

## Origin and scope

| Upstream revision | Scope excluding licenses | Terms |
| --- | --- | --- |
| [RE-Engine-Lib](https://github.com/kagenocookie/RE-Engine-Lib/tree/b207aebb3fd29b5c39096ca69ff5691bc8bdd2f9) | 167 C# and project files, including tools and generators | [MIT, shadowcookie](serialization/LICENSE) |
| [REE-Content-Editor](https://github.com/kagenocookie/REE-Content-Editor/tree/cf63f539f79663825e94812d216860080e4d9ea6) | 529 application, core, patcher, shader and project files | [MIT, shadowcookie](editor/LICENSE) |
| [GDeflateNet](https://github.com/neptuwunium/GDeflateNet/tree/4e3918f6f6b508210d812b87684528a2c83b93a9) | 5 managed wrapper and project files for the editor | [MIT](compression/LICENSE) |
| [REFramework](https://github.com/praydog/REFramework/tree/19a0010086fe5a9d03288cfa69e88e1ccfe96ef5) | 69 selected API, SDK, type and resource files | [MIT, praydog](runtime_sdk/LICENSE) |
| [kananlib](https://github.com/cursey/kananlib/tree/2fa8346776be7117e9530ba88d3a6e474e18c0f6) | 7 utility headers required by SDK includes | [Boost 1.0](sdk_support/LICENSE) |

The editor pins both RE-Engine-Lib and GDeflateNet as submodules. Its project files expect those directory names. The [SDK build definition](https://github.com/praydog/REFramework/blob/19a0010086fe5a9d03288cfa69e88e1ccfe96ef5/CMakeLists.txt) specifies the kananlib revision. Keep these relationships when refreshing the snapshot.

## Verify or reconstruct offline

From the repository root, run the tests and optionally create a source tree for review. The second command needs a new destination. It verifies the original bytes, copies the files into their expected relative locations and leaves tracked files untouched. No network access or IDE is needed.

```bash
python3 -m unittest discover -s tests/tools -p test_engine_references.py
python3 tools/stage_references.py validation/references
```

The tests check the ten C# project files and their local project links, quoted SDK and shader includes, and SDK imports under `sdk/`, `utility/` and `reframework/`. Source review has no dependency on a running game.

These checks do not build the upstream applications. The editor still needs its external packages, configuration assets, compiled platform shaders and native libraries. The SDK still relies on the platform SDK, GLM, spdlog, hde64 and bddisasm. Runtime layout observations require separate verification before use in a disk format. Keep private game files outside Git.
