# REClone

[![C++ CI](https://github.com/REClone-ART/REClone/actions/workflows/ci.yml/badge.svg?branch=main)](https://github.com/REClone-ART/REClone/actions/workflows/ci.yml)
[![Multi-game validation](https://github.com/REClone-ART/REClone/actions/workflows/multi-schema-validation.yml/badge.svg)](https://github.com/REClone-ART/REClone/actions/workflows/multi-schema-validation.yml)
[![License](https://img.shields.io/badge/license-MIT-blue.svg)](LICENSE)

REClone is an independent **C++20 game engine in development** inspired by RE Engine. The goal is to load, edit, render and run 3D scenes. Today the engine core reads resources and scene data and renders static model previews from the command line. **Resident Evil 3 Remake, non-RT** is the best-tested format profile.

## Try it without a game installation

### Requirements

Use a C++20 compiler, CMake 3.20 or newer and a build tool. On Linux, install the OpenSSL development headers. Python 3 runs the integration and research tests. CMake can fetch missing JSON and compression dependencies during the build. The built CLI reads the bundled metadata offline.

From the repository root in Ubuntu or WSL, run the following commands. No IDE is required.

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DRECLONE_BUILD_TESTS=ON
cmake --build build --parallel 3
ctest --test-dir build --output-on-failure
python3 -m unittest discover -s tests/tools
./build/apps/cli/reclone metadata inspect --game RE3 --class via.Transform
```

On Windows with a configured C++20 toolchain and Ninja, use `-G Ninja` at configuration and run `.\build\apps\cli\reclone.exe`. A multi-configuration build places it under `Release` when built with `--config Release`.

For a MinGW Release build, run `ctest --test-dir build -C Release --output-on-failure` to include the isolated startup test. The default static build links the MinGW runtimes into the CLI so it can start outside the compiler shell. Run `cmake --install build --config Release --prefix dist` and keep `dist/bin/resources` beside the executable for offline lookups.

The example prints the RE3 schema identity, the ordered fields of `via.Transform` and scene metadata. The rotation and scale defaults are suggestions for new instances. To read values stored in an RE3 scene, use the bundled schema with a local file or [generate a sample scene](docs/development/RE3_SCENE_FIELDS.md#try-a-generated-scene).

```bash
./build/apps/cli/reclone scene inspect sample.scn.20 --profile re3-legacy --graph
./build/apps/cli/reclone metadata config --game RE3
./build/apps/cli/reclone resource profiles
./build/apps/cli/reclone resource formats
```

## What works

| Task | Scope | Guide |
| --- | --- | --- |
| Compare game file versions | 18 profiles, 1,487 filename hints, 105 unresolved entries and verified game metadata | [Format profiles](docs/development/FORMAT_PROFILES.md) |
| Inspect local metadata | Seven bundled schemas, scene field labels, prefab hints and versioned wrinkle references | [Offline resources](docs/development/OFFLINE_METADATA.md) |
| Check DMC5 static assets | Inspect MESH.1808282334 with MDF2.10, edit one triangle in a new file and check TEX.11 on synthetic fixtures | [DMC5 CLI](docs/development/CLI.md#dmc5-static-models) |
| Create RE3 legacy materials | Build a new MDF2.13 from ordered JSON fields, including a standalone material with empty descriptor tables. | [RE3 creation](docs/development/CLI.md#create-an-re3-legacy-mdf213-material-file) |
| Create RE2 legacy and DMC5 materials | Build a new MDF2.10 from ordered JSON fields and reopen it. DMC5 uses generated controls. | [Create materials](docs/development/CLI.md#create-an-mdf210-material-file) |
| Inspect RE2 legacy and DMC5 materials | Read MDF2.10 descriptor order, string offsets, hashes and component bits. Choose the game to resolve x64 dependency versions. | [MDF2.10 layout](docs/development/CLI.md#inspect-an-mdf210-layout) |
| Inspect RE3 legacy materials | Inspect MDF2.13 descriptor order, string offsets, hashes and component bits, including a named material with empty tables. | [Layout report](docs/development/CLI.md#inspect-an-re3-legacy-material-layout) |
| Edit legacy material properties | Change one float on a verified copy of RE2 MDF2.10 or RE3 MDF2.13. DMC5 MDF2.10 has generated tests. | [Material edits](docs/development/CLI.md#edit-a-legacy-material-parameter) |
| Inspect material layouts | Read MDF2.19 for RE8, .21 for RE2 RT, RE3 RT and RE7 RT, and .23 for MH Rise Sunbreak. Compare offsets, raw paths, exact component bits and up to one packed GPBF pair per material. | [Layout report](docs/development/CLI.md#inspect-material-layouts) |
| Inspect generated SF6 Viewer materials | Check MDF2.31 shader words, aligned GPBF pairs and version candidates for texture and master paths. | [SF6 Viewer layout](docs/development/CLI.md#inspect-generated-sf6-viewer-materials) |
| Inspect generated SF6 materials saved in the REasy layout | Check packed MDF2.31 tables, raw locks, per-level texture and GPBF indices and MMTRS version candidates. | [REasy layout](docs/development/CLI.md#inspect-packed-sf6-reasy-materials) |
| Compare an SF6 master family with a material | Inspect ordered MMTRS members, check which files exist under an STM root and compare a row's shader LOD lists. | [SF6 master families](docs/development/CLI.md#inspect-an-sf6-master-family) |
| Inspect an SF6 master material | Read MMTR declarations for three targets. Check parameter spans and texture and buffer slots for a direct master or a redirected family level. | [SF6 member inspection](docs/development/CLI.md#inspect-sf6-master-materials) |
| Trace SF6 material reads | Follow a word into the descriptor heap or a bound array. Inspect loads, size queries, clamped and unclamped LOD queries, samples and texture gathers in one PS 6.6 program. Check gather channels, offsets and comparison references. Trace access checks to the exact operation. Add `--trace-resource-heap` for texture and raw buffer index flags or `--trace-sampler-heap` to follow sampler heap indices. Both options can be combined. | [Static shader inspection](docs/development/CLI.md#trace-sf6-indirect-material-reads) |
| Inspect packed materials across games | Choose from 28 additional read-only profiles and inspect raw fields and dependency candidates. Resistance MDF2.13 preserves explicitly empty single-material names. | [Packed MDF2 layouts](docs/development/CLI.md#inspect-packed-materials-across-games) |
| Edit RE3 RT material properties | Change one existing MDF2.21 component with empty GPBF directories. Reopen the copy by material name or bind it to a mesh. | [RT material edits](docs/development/RE3_RT_MODELS.md#edit-one-rt-material-component) |
| Read, edit and create TEX | Inspect 19 versioned subsets, preserve row padding, replace an encoded level or build a single-mip texture | [Commands](docs/development/CLI.md#texture-documents) · [Limits](docs/research/TEX_LAYOUT_REGISTRY.md) |
| Decode legacy RE2 and RE3 2D textures | BC1, BC4, BC7 and RE3 RGBA8 mip levels, streaming pair verification and RGBA digests | [Texture loading](docs/development/RE2_TEXTURES.md) |
| Inspect RE3 streaming pairs | Compare single-image BC1 and BC7 textures with three extra streaming mips in legacy and RT files | [Pair layouts](docs/development/CLI.md#inspect-single-image-re3-pairs) |
| Diagnose RE3 texture differences | Compare resident and companion directories, encoded blocks and RGBA8 pixels for one to three extra mips | [Read-only comparison](docs/development/CLI.md#compare-re3-texture-chains) |
| Compare RE3 RT BC7 arrays | Check both full directories and report differences per image and mip for 32 or 64 images | [Array diagnostics](docs/development/CLI.md#compare-re3-rt-bc7-arrays) |
| Compare overlapping RE3 RT BC7 mips | Align equal-length single-image chains with doubled dimensions and identify both unmatched levels | [Mip overlap](docs/development/CLI.md#compare-re3-rt-mip-overlap) |
| Identify game candidates and inspect game data | Behavior and timeline headers, 21 enum profiles, 20 render input profiles and authoring rules | [Game resources](docs/development/GAME_RESOURCES.md) |
| Edit collision filters | CFIL.3 byte indices and CFIL.7 GUID tables with staged, verified writes | [CFIL](docs/development/CFIL.md) |
| Inspect RE2 physics chains | Read CHAIN.21 groups, nodes and model collisions and compare joint hashes with a mesh | [Physics chains](docs/development/LEGACY_DIRECTORIES.md#re2-chain21-layout-comparison) |
| Evaluate RE2 joint drivers | JCNS.11 cone and rotation drivers, before pose application | [Joint remaps](docs/development/LEGACY_DIRECTORIES.md#evaluate-re2-joint-drivers) |
| Pose and assemble skeletal meshes | RE3 standalone joint binding, RE2 multipart LOD selection and CPU skinning | [Character evaluation](docs/development/CHARACTER_POSES.md) |
| Sample MOT.78 | Joint channels, fractional frames and per-track unsupported results | [Sampling](docs/development/MOT78.md) |
| Inspect and sample RE3 RT motion | MOTLIST.524 slots and shared skeletons, standalone MOT.492 channels and multipart CPU skinning | [RT motion](docs/development/RE3_RT_MODELS.md#sample-a-list-slot-and-pose-parts) |
| Inspect legacy asset directories | Effect names, shader programs, motion tracks and joint-to-mesh name checks | [Directory readers](docs/development/LEGACY_DIRECTORIES.md) |
| Inspect asset headers and references | Legacy MESH, TEX and MDF2 headers, motion, constraints, GUI, render targets, light passes, sampler settings and sound indexes | [Asset inspection](docs/development/ASSET_TABLES.md) |
| Render a static RE2 model | Local PNG preview with material textures, tangent lighting and shadows | [Rendering](docs/development/SOFTWARE_RENDERER.md) |
| Render a static RE3 model (experimental) | Local PNG dot-sight preview with original material textures, tangent-space normal mapping and material diagnostics; standalone C++20 harness | [RE3 rendering demonstration](docs/development/SOFTWARE_RENDERER.md#re3-legacy-textured-dot-sight-experiment) |
| Inspect legacy RE2 and RE3 static models | Match MDF2 materials to mesh draws, inspect normals, tangents and one or two UV sets | [Static models](docs/development/RE2_STATIC_MODELS.md) |
| Inspect skeletal meshes | Legacy RE2 and RE3 skinning, RE3 RT geometry, MDF2.21 material binding and mounted TEX.34 and RTEX.5 resources | [Legacy](docs/development/LEGACY_SKINNING.md) · [RE3 RT](docs/development/RE3_RT_MODELS.md) |
| Inspect a scene | RE3 SCN.20 hierarchies, component ownership, transforms, cameras and RSZ v16 field values | [Tables](docs/development/RE3_SCENES.md) · [Field values](docs/development/RE3_SCENE_FIELDS.md) |
| Check RE2 tables offline | Python checks legacy scene, prefab, WCC and variable tables against pinned layouts and schema data | [RE2 tables](docs/research/RE2_TABLES.md) |
| Inspect a USER file | RE3 USER.2 tables and a limited game-rank field trace | [USER](docs/development/RE3_USER.md) · [Field trace](docs/development/RE3_RANK_FIELDS.md) |
| Export and restore a copy | Unchanged export or one verified fixed-width game-rank edit | [Export safeguards](docs/development/RE3_RANK_EXPORT.md) |
| Find and extract resources | Eight bundled and 17 optional Ekey dictionaries, STM and x64 folders and a plain KPKA 4.0 subset, including raw DEFLATE and Zstandard | [Resource mounts](docs/development/RESOURCE_MOUNTS.md) |

Use `reclone --help` for all commands. See the [command guide](docs/development/CLI.md), [independent metadata catalogs](docs/development/METADATA_CATALOG.md) and [bundled REE-Lib references](docs/development/RE3_REFERENCES.md) for additional workflows.

## Roadmap

Next, validate reconstructed hierarchies against an identified game build and load the referenced meshes, textures and materials. Scene editing, prefab construction, broader mesh and texture support, real-time scene rendering and a graphical editor remain open. The [roadmap and checklist](docs/development/DEVELOPMENT_ROADMAP.md) track the evidence required for each capability.

- [Compatibility by format and operation](docs/research/COMPATIBILITY.md) and [verified checkpoints](DEVELOPMENT_HANDOFF.md)
- [Architecture and component contracts](docs/architecture/ENGINE_ARCHITECTURE.md)
- [Technical baseline](docs/development/VALIDATION.md) and [source audit](docs/development/BASELINE_AUDIT.md)
- [RSZ binary observations](docs/research/RSZ_BINARY_FORMAT.md), [metadata validation](docs/research/METADATA_VALIDATION.md) and [scene evidence](docs/research/RE3_SCENE_EVIDENCE.md)

## Credits & acknowledgements

REClone is independent of Capcom. Our [native code](src/) is [MIT licensed](LICENSE). Imported files retain their original terms. See the [source inventory](third_party/references/README.md) and [research record](docs/research/RE_ENGINE_RESEARCH.md) for revisions and scope. The [source comparison](docs/research/ENGINE_SOURCE_SELECTION.md) records the engine-specific import decisions.

| Project | Contribution | Notice |
| --- | --- | --- |
| [bcdec](https://github.com/iOrange/bcdec) | Native BC1, BC4, BC6H and BC7 block decoding | [Sergii Kudlai](third_party/texture_decoding/LICENSE) |
| [RE:Dox](https://github.com/CAPCOM-TD-OSS/REDox) | Structured document and serialization references | [Capcom](third_party/references/structured_data/LICENSE) |
| [RE Engine 010 Templates](https://github.com/alphazolam/RE-Engine-010-Templates) | Geometry, texture, material and variable layouts | [alphaZomega, Che and Darkness](third_party/references/binary_layouts/LICENSE) |
| [ReachForGodot](https://github.com/kagenocookie/ReachForGodot) | Scene and material bindings and shared field patches | [shadowcookie](third_party/references/scene_binding/LICENSE) |
| [REasy](https://github.com/seifhassine/REasy) | RSZ schemas, game settings, asset tables and format profiles | [Battlezone](resources/metadata/LICENSE.txt) |
| [REE.PAK.Tool](https://github.com/Ekey/REE.PAK.Tool) | Archive path dictionaries | [Ekey and contributors](resources/metadata/path_lists/NOTICE.txt) |
| [REE-Lib-Resources](https://github.com/kagenocookie/REE-Lib-Resources) | Game format versions, type caches, effects, patches and prefab hints | [shadowcookie](resources/format_profiles/LICENSE) |
| [REasy DD2 fork](https://github.com/kagenocookie/REasy) | Independent DD2 schema referenced by REE-Lib | [Battlezone](resources/metadata/LICENSE.txt) |
| [RE-Engine-Lib](https://github.com/kagenocookie/RE-Engine-Lib) | File parsing, serialization and resource references | [shadowcookie](third_party/references/serialization/LICENSE) |
| [REE-Content-Editor](https://github.com/kagenocookie/REE-Content-Editor) | Scene, animation, application and rendering references | [shadowcookie](third_party/references/editor/LICENSE) |
| [REFramework](https://github.com/praydog/REFramework) | API and runtime type references | [praydog](third_party/references/runtime_sdk/LICENSE) |

For contributions, include the tested profile, a reproducible fixture, a negative control and any unresolved assumptions. Keep private assets and extracted game files out of pull requests. Trademarks belong to their owners.
