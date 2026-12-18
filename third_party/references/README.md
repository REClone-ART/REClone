# Engine source references

These selected snapshots support implementation and review of REClone's native C++ code. They are excluded from the build and installation. They omit upstream dependencies and cannot run independently. The [manifest](manifest.json) records the Git revision and blob ID of each file, including licenses.

| Upstream | What to compare | Notice |
| --- | --- | --- |
| [RE-Engine-Lib](https://github.com/kagenocookie/RE-Engine-Lib/tree/b207aebb3fd29b5c39096ca69ff5691bc8bdd2f9) | SCN, PFB and RSZ ownership, resource formats, motion, effects and collision | [MIT, shadowcookie](RE-Engine-Lib/LICENSE) |
| [REE-Content-Editor](https://github.com/kagenocookie/REE-Content-Editor/tree/cf63f539f79663825e94812d216860080e4d9ea6) | Scene hierarchy, transform order, cameras, update loop, loaders, rendering, animation and GLSL | [MIT, shadowcookie](REE-Content-Editor/LICENSE) |
| [REFramework](https://github.com/praydog/REFramework/tree/19a0010086fe5a9d03288cfa69e88e1ccfe96ef5) | Compare SDK type, scene, object, resource and transform interfaces offline | [MIT, praydog](REFramework/LICENSE) |

Use the [RE3 data manifest](../../resources/format_profiles/manifest.json) for installed metadata. The executable never loads these snapshots or connects to a game process. For updates, compare each changed upstream path, license and Git blob before changing the pinned revision.
