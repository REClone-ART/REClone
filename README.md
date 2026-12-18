# REClone

[![C++ CI](https://github.com/REClone-ART/REClone/actions/workflows/ci.yml/badge.svg?branch=main)](https://github.com/REClone-ART/REClone/actions/workflows/ci.yml)
[![Multi-game validation](https://github.com/REClone-ART/REClone/actions/workflows/multi-schema-validation.yml/badge.svg)](https://github.com/REClone-ART/REClone/actions/workflows/multi-schema-validation.yml)
[![License](https://img.shields.io/badge/license-MIT-blue.svg)](LICENSE)

REClone is an independent C++20 toolkit for inspecting RE Engine resources. Its long-term goal is a 3D editor and runtime for modding. Today it runs from a terminal. The best-tested binary profile is **Resident Evil 3 Remake, non-RT**.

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

The example prints the RE3 schema identity, the ordered fields of `via.Transform` and scene metadata. The rotation and scale defaults are suggestions for new instances. Reading a specific object from a scene still requires field decoding.

## What works

| Task | Scope | Guide |
| --- | --- | --- |
| Inspect local metadata | Five bundled schemas, scene field labels, prefab hints, RE3 enums and versioned wrinkle references | [Offline resources](docs/development/PHASE_4A25.md) |
| Inspect a scene | RE3 SCN.20 tables, object slots, paths and RSZ v16 type and CRC checks | [Scene inspection](docs/development/PHASE_4A.md) |
| Inspect a USER file | RE3 USER.2 tables and a limited game-rank field trace | [USER](docs/development/PHASE_2A.md) · [Field trace](docs/development/PHASE_2B.md) |
| Export and restore a copy | Unchanged export or one verified fixed-width game-rank edit | [Export safeguards](docs/development/PHASE_2C.md) |
| Find and extract resources | STM folders and a plain KPKA 4.0 subset, including raw DEFLATE and Zstandard | [Resource mounts](docs/development/PHASE_3.md) |

Use `reclone --help` for all commands. See the [command guide](docs/development/CLI.md), [independent metadata catalogs](docs/development/PHASE_2B5.md) and [optional REE-Lib references](docs/development/RE3_REFERENCES.md) for additional workflows.

## Roadmap

The next step is a bounded RSZ field reader. Scene editing, prefab construction, mesh loading, rendering and a graphical editor remain open. The [roadmap and checklist](docs/development/DEVELOPMENT_ROADMAP.md) track the evidence required for each capability.

- [Architecture and component contracts](docs/architecture/ENGINE_ARCHITECTURE.md)
- [Technical baseline](docs/development/PHASE_1.md) and [source audit](docs/development/PHASE_1_AUDIT.md)
- [RSZ binary observations](docs/research/RSZ_BINARY_FORMAT.md), [metadata validation](docs/research/METADATA_VALIDATION.md) and [scene evidence](docs/research/RE3_SCENE_EVIDENCE.md)

## Research references

The [research record](docs/research/RE_ENGINE_RESEARCH.md) links to the official and community sources behind the implementation. For contributions, include the tested profile, a reproducible fixture, a negative control and any unresolved assumptions. Keep private assets and extracted game files out of pull requests.

REClone is [MIT licensed](LICENSE) and independent of Capcom. Trademarks belong to their owners. See the notices for [REasy](resources/reeasy/LICENSE.txt) and [REE-Lib-Resources](resources/ree-lib/LICENSE). Only use and share files you have permission to use and share.
