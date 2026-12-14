# REClone

[![License: MIT](https://img.shields.io/badge/License-MIT-blue.svg)](./LICENSE)
[![C++20](https://img.shields.io/badge/C%2B%2B-20-blue.svg)](#technology-stack)
[![C++ CI](https://github.com/REClone-ART/REClone/actions/workflows/ci.yml/badge.svg?branch=main)](https://github.com/REClone-ART/REClone/actions/workflows/ci.yml)
[![RSZ Schema Validation](https://github.com/REClone-ART/REClone/actions/workflows/schema-validation.yml/badge.svg)](https://github.com/REClone-ART/REClone/actions/workflows/schema-validation.yml)
[![Version](https://img.shields.io/badge/version-0.1.0-blue.svg)](#current-development-status)
[![Development](https://img.shields.io/badge/development-active-orange.svg)](#roadmap)
[![Contributions Welcome](https://img.shields.io/badge/contributions-welcome-brightgreen.svg)](#contributing)

**An independent, metadata-driven engine research, file-format, asset and runtime ecosystem inspired by Capcom's RE Engine.**

REClone aims to understand and independently implement the technologies required for a modern modular 3D engine.

The project begins with binary formats, reflection metadata, serialization and resource infrastructure before progressing toward scene reconstruction, animation, rendering and gameplay.

REClone is not Capcom's proprietary RE Engine source code, nor does it claim binary compatibility with every RE Engine game.

---

## Table of Contents

- [Project Vision](#project-vision)
- [Current Development Status](#current-development-status)
- [Architecture](#architecture)
- [RSZ Infrastructure](#rsz-infrastructure)
- [Schema Research and Validation](#schema-research-and-validation)
- [Format Support](#format-support)
- [Repository Structure](#repository-structure)
- [Building REClone](#building-reclone)
- [Command-Line Interface](#command-line-interface)
- [Research Tools](#research-tools)
- [Testing and Continuous Integration](#testing-and-continuous-integration)
- [Technology Stack](#technology-stack)
- [Roadmap](#roadmap)
- [Research References](#research-references)
- [Contributing](#contributing)
- [Legal and Licensing](#legal-and-licensing)

---

## Project Vision

REClone is a formats-first research and development project.

Its long-term objective is to establish an independent engine ecosystem capable of:

- Reading and interpreting documented RE Engine resource formats.
- Implementing metadata-driven reflection and serialization.
- Reconstructing serialized objects and resource relationships.
- Loading scenes, prefabs and component structures.
- Processing geometry, materials, textures and animations.
- Managing assets through a modular resource system.
- Supporting an independent entity-component architecture.
- Providing rendering, physics, scripting and gameplay systems.
- Developing inspection, editing and conversion tools.
- Supporting interoperability with external development environments.

The goal is not simply to extract game assets.

The goal is to understand how the underlying systems work together and independently reconstruct their concepts through reproducible engineering.

---

## Current Development Status

| Property | Status |
|---|---|
| Project version | 0.1.0 |
| Development stage | Core infrastructure and RSZ research |
| Primary language | C++20 |
| Build system | CMake |
| Continuous integration | GitHub Actions |
| CI platforms | Linux and Windows |
| Research tools | Python |
| Current priority | RSZ schema type resolution |
| Runtime | Planned |
| Graphical editor | Planned |

### Implemented and validated on main

- [x] C++20 project infrastructure.
- [x] Modular core library.
- [x] CMake build configuration.
- [x] Windows and Linux CI.
- [x] BinaryReader implementation.
- [x] Signed and unsigned integer reading.
- [x] Little-endian and big-endian reading.
- [x] Floating-point reading.
- [x] Binary positioning and alignment.
- [x] Fixed-length and null-terminated string reading.
- [x] UTF-16 code unit reading.
- [x] RSZ header data model.
- [x] RSZ instance information model.
- [x] RSZ document representation.
- [x] Standard RSZ container reader.
- [x] RSZ object table parsing.
- [x] RSZ instance information parsing.
- [x] Raw serialized payload preservation.
- [x] RSZ class and field metadata.
- [x] RSZ schema registry.
- [x] JSON schema loader.
- [x] Duplicate identifier and name validation.
- [x] Unnamed class support.
- [x] Unknown field metadata preservation.
- [x] Detailed unknown field diagnostics.
- [x] Strict schema validation.
- [x] CLI schema inspector.
- [x] Real Resident Evil 2 schema validation.
- [x] Pinned upstream schema revision.
- [x] SHA-256 checksum verification in CI.
- [x] Automated Python metadata auditing.
- [x] CSV and text research reports.
- [x] GitHub Actions report artifacts.

### Active development

Development branch:

`feature/rsz-schema-profiles`

The following components have been authored in the active development branch and await integration or complete validation:

- Schema source profiles and provenance.
- Extended RSZ field kind identifiers.
- Reported versus candidate field type representation.
- Profile-aware field type resolver.
- RE2 legacy candidate correction rules.
- Opaque Data handling.
- Resolver unit tests and CTest registration.
- Permanent RE2 metadata research documentation.

### Upcoming integration

- [ ] Profile-aware schema loading.
- [ ] Resolution statistics and diagnostics.
- [ ] CLI schema profile selection.
- [ ] Schema provenance enforcement.
- [ ] Real-schema resolver validation.
- [ ] Cross-version metadata comparison.
- [ ] Verified binary field decoding.
- [ ] RSZ object deserialization.

Features under development must not be interpreted as completed format support.

---

## Architecture

REClone follows a modular, metadata-first architecture.

Binary format interpretation is separated from logical object representation, resource management and runtime execution.

### Long-term architecture

```mermaid
flowchart TD
    A["REClone Ecosystem"] --> B["Core Infrastructure"]
    A --> C["Development Tools"]
    A --> D["File Format Layer"]

    B --> E["Binary Reader and Writer"]
    B --> F["Validation and Error Handling"]

    D --> G["RSZ Serialization"]
    D --> H["PAK Archives"]
    D --> I["Mesh and Skeleton"]
    D --> J["Materials and Textures"]
    D --> K["Motion Resources"]

    G --> L["Reflection and Object System"]
    H --> M["Resource Manager"]
    I --> M
    J --> M
    K --> M

    L --> N["Scene and Prefab System"]
    M --> N

    N --> O["Independent Runtime"]

    O --> P["Entity and Component System"]
    O --> Q["Rendering"]
    O --> R["Animation"]
    O --> S["Physics and Collision"]
    O --> T["Lua Scripting"]
    O --> U["AI and Gameplay"]

    C --> V["CLI Tools"]
    C --> W["Asset Conversion"]
    C --> X["Graphical Editor"]
```

This diagram represents the proposed REClone architecture, not a confirmed description of Capcom's internal engine implementation.

### Current RSZ processing architecture

```mermaid
flowchart TD
    A["Binary RSZ Input"] --> B["BinaryReader"]
    B --> C["RSZ Reader"]
    C --> D["RSZ Document"]

    E["RSZ JSON Metadata"] --> F["Schema Loader"]
    F --> G["Schema Registry"]
    F --> H["Unknown Field Diagnostics"]

    E --> I["Schema Audit Tool"]
    I --> J["CSV and Text Reports"]

    K["Schema Source Profile"] --> L["Field Type Resolver"]
    G --> L
    L --> M["Candidate Type Resolution"]

    D --> N["Future Binary Field Decoder"]
    M --> N

    N --> O["Future RSZ Object Graph"]

    classDef implemented fill:#166534,color:#ffffff,stroke:#22c55e
    classDef development fill:#92400e,color:#ffffff,stroke:#f59e0b
    classDef planned fill:#334155,color:#ffffff,stroke:#94a3b8

    class A,B,C,D,E,F,G,H,I,J implemented
    class K,L,M development
    class N,O planned
```

| Color | Meaning |
|---|---|
| Green | Implemented infrastructure |
| Orange | Active development |
| Gray | Planned functionality |

### Architectural principles

1. Metadata-driven design.
2. Independent logical object representation.
3. Explicit game and schema version handling.
4. Non-destructive metadata interpretation.
5. Lossless preservation of unknown information.
6. Bounds-checked binary reading.
7. Modular subsystem interfaces.
8. Reproducible research and validation.
9. No unsupported assumptions about binary layouts.
10. Clear separation between verified findings and hypotheses.

---

## RSZ Infrastructure

RSZ is the current primary development focus.

REClone separates RSZ processing into several independent layers.

### Binary infrastructure

The BinaryReader provides foundational binary operations:

- Signed and unsigned integer reading.
- Configurable byte order.
- Floating-point reading.
- Byte range access.
- Stream positioning.
- Bounds checking.
- Alignment.
- String and UTF-16 reading.

### RSZ container reader

The current reader implements structural parsing for the standard RSZ header family.

| Feature | Status |
|---|---|
| RSZ magic validation | Implemented |
| Standard 48-byte header | Implemented |
| Version 8 header handling | Implemented |
| Version 16 header handling | Implemented |
| Legacy version 3 | Planned |
| Object table parsing | Implemented |
| Instance information table | Implemented |
| Type identifiers | Implemented |
| CRC preservation | Implemented |
| UserData section bounds validation | Implemented |
| Complete UserData decoding | Planned |
| Serialized data section preservation | Implemented |
| Complete object deserialization | Planned |
| RSZ writer | Planned |

The reader validates section boundaries and preserves serialized payloads.

Structural parsing does not imply complete game compatibility or field-level deserialization.

### Schema registry

The schema registry stores game-specific class and field metadata independently from runtime objects.

Preserved metadata includes:

- Class type identifiers.
- Class names.
- CRC values.
- Field ordering.
- Serialized type tokens.
- Original engine type names.
- Field sizes.
- Field alignment.
- Native flags.
- Array flags.

Unnamed classes are preserved through their numeric identifiers.

### Schema loader

The JSON schema loader converts upstream metadata into the internal REClone schema registry.

The loader provides:

- JSON parsing and structural validation.
- Duplicate JSON key detection.
- Type identifier parsing.
- CRC parsing.
- Integer range validation.
- Duplicate class detection.
- Unknown field diagnostics.
- Strict and non-strict loading modes.

### Schema profiles and field type resolution

Status: active development.

Different games, metadata dump versions and schema generators may report different serialized field identifiers.

REClone therefore introduces explicit source profiles rather than applying universal aliases.

The resolution model distinguishes:

| Status | Meaning |
|---|---|
| Unresolved | Insufficient interpretation evidence |
| ReportedOnly | Serialized token recognized |
| CandidateCorrection | Metadata-supported candidate interpretation |
| ConflictingMetadata | Metadata does not match expected rules |
| OpaqueData | Generic data without established semantics |

Original metadata must remain unchanged during type resolution.

Candidate corrections must not be treated as verified binary decoding instructions.

---

## Schema Research and Validation

### Resident Evil 2 legacy schema

REClone has successfully validated the original RE_RSZ metadata dump for Resident Evil 2.

Schema provenance:

| Property | Value |
|---|---|
| Game | Resident Evil 2 Remake |
| Variant | Non-ray-tracing |
| Source | alphazolam/RE_RSZ |
| Schema | rszre2.json |
| Revision | 56f45a82001a05d6fc9f6c2dc2b97f00a64acf6e |

SHA-256:

```text
62a7daea53b4a47636e024682c903583ba145b447a2ad96b02c51f1d7a4c96b1
```

### Verified metadata results

| Metric | Count |
|---|---:|
| Registered classes | 51,747 |
| Serialized field definitions | 38,045 |
| Recognized field occurrences on main | 38,022 |
| Previously unknown field occurrences | 23 |
| Unique serialized tokens | 37 |
| Distinct metadata combinations | 2,971 |
| Candidate type mismatches | 598 |
| Generic Data fields | 11,268 |

These statistics describe the pinned schema revision.

Recognized metadata tokens do not establish verified binary representations.

### Candidate type inconsistencies

The automated metadata audit identified the following candidate mismatches.

| Reported token | Original engine type | Size | Alignment | Count |
|---|---|---:|---:|---:|
| Line | via.LineSegment | 32 | 16 | 6 |
| LineSegment | via.OBB | 80 | 16 | 9 |
| OBB | via.Plane | 16 | 16 | 1 |
| PlaneXZ | via.Point | 8 | 4 | 3 |
| Point | via.Range | 8 | 4 | 227 |
| Range | via.RangeI | 8 | 4 | 10 |
| Segment | via.Size | 8 | 4 | 5 |
| Size | via.Sphere | 16 | 16 | 1 |
| Uri | via.GameObjectRef or list thereof | 16 | 8 | 329 |
| GameObjectRef | System.Type | 8 | 8 | 7 |
| **Total** | | | | **598** |

The observations suggest a possible historical field type enumeration discrepancy.

Its precise cause and binary implications remain under investigation.

These candidate mappings are specific to the audited schema revision and must not be applied globally to other RE Engine schemas.

### Generic Data fields

The pinned schema contains 11,268 fields reported as Data.

The absence of sufficient original type metadata prevents reliable semantic interpretation.

REClone must preserve these fields without guessing their meaning from size alone.

### Schema compatibility matrix

| Game or schema family | Metadata validation |
|---|---|
| Resident Evil 2 legacy | Validated |
| Resident Evil 2 ray-tracing | Planned |
| Resident Evil 3 legacy | Planned |
| Resident Evil 3 ray-tracing | Planned |
| Resident Evil 4 Remake | Planned |
| Resident Evil 7 | Planned |
| Resident Evil Village | Planned |
| Devil May Cry 5 | Planned |
| Monster Hunter Rise | Planned |
| Street Fighter 6 | Planned |
| Dragon's Dogma 2 | Planned |
| Monster Hunter Wilds | Planned |
| Other RE Engine titles | Research targets |

### Reproducible validation evidence

- [RSZ unknown field diagnostics — PR #13](https://github.com/REClone-ART/REClone/pull/13)
- [Automated schema auditing — PR #14](https://github.com/REClone-ART/REClone/pull/14)
- [Successful RE2 validation and audit](https://github.com/REClone-ART/REClone/actions/runs/49279208509)
- [Pinned upstream RE2 schema](https://github.com/alphazolam/RE_RSZ/blob/56f45a82001a05d6fc9f6c2dc2b97f00a64acf6e/rszre2.json)

---

## Format Support

The following table distinguishes implemented infrastructure from future format research.

| Format | Purpose | Status |
|---|---|---|
| RSZ binary | Serialized object structures | Partial structural reader |
| RSZ JSON | Type and field metadata | Implemented |
| SCN | Scene resources | Planned |
| PFB | Prefab resources | Planned |
| USER | Serialized user resources | Planned |
| PAK | Resource archives | Planned |
| MESH | Geometry and skeleton data | Planned |
| MDF2 | Material definitions | Planned |
| TEX | Texture resources | Planned |
| MOT | Motion data | Planned |
| MOTLIST | Motion collections | Planned |
| MOTBANK | Animation banks | Planned |
| UVS | UV sequence resources | Planned |
| UVAR | User variable resources | Planned |
| MSG | Message and localization data | Planned |
| CHAIN | Chain simulation resources | Planned |
| CLSP | Collision shape resources | Planned |

Extensions and binary layouts may vary by game and engine version.

A format will only be marked as supported after implementation and reproducible validation.

---

## Repository Structure

The current project follows a conventional C++ header and source layout.

```text
REClone/
|
|-- .github/
|   `-- workflows/
|       |-- ci.yml
|       `-- schema-validation.yml
|
|-- apps/
|   `-- cli/
|       |-- CMakeLists.txt
|       `-- main.cpp
|
|-- include/
|   `-- reclone/
|       |-- core/
|       |   `-- binary_reader.hpp
|       |
|       `-- rsz/
|           |-- rsz_document.hpp
|           |-- rsz_header.hpp
|           |-- rsz_instance_info.hpp
|           |-- rsz_reader.hpp
|           |
|           `-- schema/
|               |-- field_definition.hpp
|               |-- class_definition.hpp
|               |-- schema_registry.hpp
|               `-- schema_loader.hpp
|
|-- src/
|   |-- core/
|   |   `-- binary_reader.cpp
|   |
|   |-- rsz/
|   |   |-- rsz_reader.cpp
|   |   `-- schema/
|   |       `-- schema_loader.cpp
|   |
|   `-- CMakeLists.txt
|
|-- tests/
|   |-- core/
|   |   `-- binary_reader_tests.cpp
|   |
|   |-- rsz/
|   |   |-- rsz_reader_tests.cpp
|   |   |-- schema_registry_tests.cpp
|   |   `-- schema_loader_tests.cpp
|   |
|   |-- cli/
|   |   `-- schema_inspector_tests.cmake
|   |
|   `-- CMakeLists.txt
|
|-- tools/
|   `-- rsz/
|       `-- audit_schema_types.py
|
|-- .gitignore
|-- CMakeLists.txt
|-- LICENSE
`-- README.md
```

### Active development additions

The schema profile development branch introduces:

```text
docs/research/
`-- rsz-re2-legacy-type-audit.md

include/reclone/rsz/schema/
|-- schema_profile.hpp
|-- field_type_resolution.hpp
`-- field_type_resolver.hpp

src/rsz/schema/
`-- field_type_resolver.cpp

tests/rsz/
`-- field_type_resolver_tests.cpp
```

The repository will expand as additional format and runtime subsystems are introduced.

---

## Building REClone

### Requirements

- C++20-compatible compiler.
- CMake 3.20 or newer.
- Git.
- Python 3 for research tools.
- Internet access for dependency retrieval when required.

Supported CI environments:

- Ubuntu Linux.
- Microsoft Windows.

### Clone the repository

```bash
git clone https://github.com/REClone-ART/REClone.git
cd REClone
```

### Configure

```bash
cmake -S . -B build -DRECLONE_BUILD_TESTS=ON
```

### Build

```bash
cmake --build build --config Release --parallel
```

### Run tests

```bash
ctest --test-dir build -C Release --output-on-failure
```

### Build configuration

| Option | Default | Description |
|---|---|---|
| RECLONE_BUILD_CLI | ON | Build command-line tools |
| RECLONE_BUILD_TESTS | OFF | Build automated tests |
| RECLONE_BUILD_EDITOR | OFF | Reserved editor option |
| RECLONE_BUILD_RUNTIME | OFF | Reserved runtime option |

The editor and runtime options do not currently provide complete implementations.

### Dependencies

REClone uses nlohmann/json 3.12.0 for JSON schema ingestion.

CMake prefers an installed matching version.

If unavailable, the build retrieves the pinned dependency archive and verifies its SHA-256 checksum.

---

## Command-Line Interface

REClone provides a command-line interface for schema inspection.

### Display help

Linux:

```bash
./build/apps/cli/reclone --help
```

Windows with Visual Studio generators:

```powershell
.\build\apps\cli\Release\reclone.exe --help
```

### Display version

```bash
reclone --version
```

### Inspect an RSZ schema

```bash
reclone schema inspect rszre2.json
```

The schema inspector reports:

- Schema loading status.
- Registered class count.
- Serialized field count.
- Recognized field count.
- Unknown field count.
- Detailed unknown field metadata.

### Strict schema inspection

```bash
reclone schema inspect rszre2.json --strict
```

Strict mode rejects unrecognized serialized field tokens.

The pinned legacy RE2 schema contains unknown tokens under the original mapper, so strict inspection on the validated main implementation is expected to reject it.

Strict mode does not certify binary compatibility.

The command examples assume that the REClone executable is available in the system PATH or that its full build path is provided.

### Planned CLI functionality

- Schema profile selection.
- Candidate resolution reporting.
- RSZ binary inspection.
- Instance table inspection.
- Object graph inspection.
- Resource dependency analysis.
- Archive inspection.
- Asset conversion.

---

## Research Tools

REClone includes a Python metadata auditing tool.

### RSZ schema type audit

```bash
python3 tools/rsz/audit_schema_types.py \
    rszre2.json \
    validation/schema-type-audit.csv
```

The audit groups serialized fields by:

- Reported serialized token.
- Original engine type.
- Field size.
- Alignment.
- Array flag.
- Native flag.

The generated CSV includes occurrence counts and representative class and field information.

The tool uses only the Python standard library.

Python is used for research automation and is not required by the C++ core library.

---

## Testing and Continuous Integration

Testing is a central requirement of REClone development.

### Test suites

| Test suite | Scope |
|---|---|
| reclone_core_tests | BinaryReader |
| reclone_rsz_tests | Schema registry |
| reclone_rsz_reader_tests | RSZ structural parsing |
| reclone_schema_loader_tests | JSON schema ingestion |
| reclone_cli_schema_tests | CLI integration |
| reclone_field_type_resolver_tests | Active development |

The resolver test suite is registered on the active development branch and awaits complete CI validation.

### Continuous integration

The C++ CI workflow builds and tests REClone on:

- ubuntu-latest
- windows-latest

The dedicated schema validation workflow:

1. Configures and builds the CLI.
2. Downloads the pinned RE2 schema.
3. Verifies the SHA-256 checksum.
4. Executes the schema inspector.
5. Runs the Python metadata audit.
6. Generates text and CSV reports.
7. Uploads the reports as GitHub Actions artifacts.

### Validation principles

- Test malformed and incomplete inputs.
- Validate binary boundaries before allocating resources.
- Preserve unknown metadata.
- Retain regression tests for previously solved issues.
- Separate metadata recognition from binary verification.
- Pin external research inputs.
- Record source revisions and checksums.
- Avoid unverified game compatibility claims.

---

## Technology Stack

### Current technologies

| Technology | Purpose |
|---|---|
| C++20 | Core implementation |
| CMake | Build configuration |
| CTest | Automated test execution |
| nlohmann/json 3.12.0 | JSON schema ingestion |
| Python 3 | Research and auditing |
| Git | Version control |
| GitHub Actions | Continuous integration |
| Markdown | Research documentation |
| Mermaid | Architecture diagrams |

### Future technologies and integration targets

| Technology | Purpose |
|---|---|
| Lua | Gameplay scripting |
| Vulkan | Potential rendering backend |
| DirectX 12 | Potential rendering backend |
| OpenGL | Potential prototyping backend |
| glTF | Asset interoperability |
| FBX | Potential asset conversion |
| Unreal Engine | Potential external prototype integration |
| ECS | Independent runtime object composition |

Future dependencies are subject to technical and licensing review.

---

## Roadmap

### Phase 1 — Core Infrastructure

Status: substantially implemented.

- [x] Establish project architecture.
- [x] Establish C++20 build infrastructure.
- [x] Establish cross-platform continuous integration.
- [x] Implement BinaryReader.
- [x] Implement binary bounds validation.
- [x] Implement automated regression tests.
- [ ] Implement BinaryWriter.
- [ ] Expand core diagnostics and logging.
- [ ] Establish shared version handling.

### Phase 2 — RSZ Metadata and Serialization

Status: active development.

- [x] RSZ document data model.
- [x] Standard RSZ header reader.
- [x] Object table parsing.
- [x] Instance information parsing.
- [x] Class and field metadata.
- [x] Schema registry.
- [x] JSON schema loader.
- [x] CLI schema inspector.
- [x] Real RE2 metadata validation.
- [x] Unknown field diagnostics.
- [x] Automated metadata auditing.
- [ ] Complete schema source profile integration.
- [ ] Validate profile-aware field type resolver.
- [ ] Implement resolution diagnostics.
- [ ] Implement cross-version schema validation.
- [ ] Verify primitive binary field representations.
- [ ] Verify structured binary field representations.
- [ ] Implement string and array decoding.
- [ ] Implement object reference decoding.
- [ ] Implement UserData decoding.
- [ ] Implement RSZ object deserialization.
- [ ] Reconstruct logical object graphs.
- [ ] Implement RSZ serialization.
- [ ] Establish lossless round-trip tests.

### Phase 3 — Resource and Archive Infrastructure

Status: planned.

- [ ] PAK archive indexing.
- [ ] Resource extraction.
- [ ] Resource path handling.
- [ ] Resource identification.
- [ ] Dependency tracking.
- [ ] Resource caching.
- [ ] Game-specific resource profiles.
- [ ] Archive inspection tools.

### Phase 4 — Scene and Prefab Infrastructure

Status: planned.

- [ ] USER resource loading.
- [ ] PFB resource loading.
- [ ] SCN resource loading.
- [ ] Object construction.
- [ ] Component reconstruction.
- [ ] Resource reference resolution.
- [ ] Transform hierarchies.
- [ ] Scene graph representation.
- [ ] Scene and prefab serialization.

### Phase 5 — 3D Asset Pipeline

Status: planned.

- [ ] MESH header and version handling.
- [ ] Vertex buffer processing.
- [ ] Index buffer processing.
- [ ] Normals and tangents.
- [ ] UV channels.
- [ ] Skin weights.
- [ ] Skeleton reconstruction.
- [ ] MDF2 material processing.
- [ ] TEX texture processing.
- [ ] Asset conversion.
- [ ] glTF interoperability.
- [ ] External engine integration.
- [ ] Basic 3D asset viewer.

### Phase 6 — Animation and Rendering

Status: planned.

- [ ] MOT resource parsing.
- [ ] MOTLIST resource parsing.
- [ ] Animation track decoding.
- [ ] Skeletal animation.
- [ ] Animation playback.
- [ ] Animation blending.
- [ ] Animation events.
- [ ] Root motion.
- [ ] Retargeting.
- [ ] Graphics backend.
- [ ] Camera system.
- [ ] Material rendering.
- [ ] Lighting.
- [ ] Scene visualization.

### Phase 7 — Independent Runtime

Status: planned.

- [ ] Entity-component architecture.
- [ ] Object lifecycle management.
- [ ] Runtime reflection.
- [ ] Lua integration.
- [ ] Event system.
- [ ] Physics integration.
- [ ] Collision systems.
- [ ] Character controllers.
- [ ] AI foundations.
- [ ] Navigation.
- [ ] Input management.
- [ ] Audio.
- [ ] Gameplay systems.

### Phase 8 — Development Environment

Status: planned.

- [ ] Graphical editor.
- [ ] Resource browser.
- [ ] Scene hierarchy.
- [ ] Component inspector.
- [ ] Property editing.
- [ ] Animation preview.
- [ ] Material editor.
- [ ] Archive browser.
- [ ] Project management.
- [ ] Integrated asset conversion tools.

---

## Research References

REClone builds upon publicly available community research.

Existing projects serve as technical references and potential integration points.

| Project | Research area |
|---|---|
| [REFramework](https://github.com/praydog/REFramework) | Runtime inspection and scripting |
| [REFramework Book](https://cursey.github.io/reframework-book/) | Runtime API documentation |
| [RE_RSZ](https://github.com/alphazolam/RE_RSZ) | RSZ metadata and binary templates |
| [RE-Engine-Lib](https://github.com/kagenocookie/RE-Engine-Lib) | File formats and resource infrastructure |
| [REE-Lib-Resources](https://github.com/kagenocookie/REE-Lib-Resources) | Game metadata and resource definitions |
| [REE-Content-Editor](https://github.com/kagenocookie/REE-Content-Editor) | Resource inspection and editing |
| [REasy](https://github.com/seifhassine/REasy) | Resource and RSZ editing |
| [REasy Wiki](https://github.com/seifhassine/REasy-Wiki) | Format documentation |
| [RE MESH Noesis Plugin](https://github.com/alphazolam/fmt_RE_MESH-Noesis-Plugin) | Mesh, skeleton and texture research |
| [RE Engine 010 Templates](https://github.com/alphazolam/RE-Engine-010-Templates) | Binary format inspection |
| [RszTool](https://github.com/czastack/RszTool) | RSZ tooling |

Research references are not automatically approved dependencies.

Any integration of third-party code or metadata must consider licensing, attribution, technical compatibility and maintenance requirements.

---

## Contributing

REClone welcomes researchers, developers, technical artists and members of the modding community.

Current contribution priorities include:

- Binary format documentation.
- RSZ field representation research.
- Schema comparison and verification.
- Game-specific metadata analysis.
- C++ regression tests.
- Python research tools.
- Resource structure research.
- Reproducible binary fixtures.
- Technical documentation.

### Development workflow

1. Discuss the proposed change or research.
2. Create a dedicated feature branch.
3. Implement an isolated change.
4. Add appropriate tests.
5. Document assumptions and limitations.
6. Open a pull request.
7. Ensure relevant CI checks pass.
8. Review and merge into main.

Research contributions should distinguish verified findings from experimental hypotheses.

Unsupported claims should not be presented as confirmed engine behavior.

---

## Legal and Licensing

REClone is an independent open-source research and development project.

- REClone is not affiliated with or endorsed by Capcom.
- RE Engine and associated trademarks remain the property of their respective owners.
- Proprietary RE Engine source code is not required or included.
- Third-party materials remain subject to their respective licenses.
- Copyrighted game assets must not be redistributed without appropriate authorization.
- Contributors must respect applicable licensing and attribution requirements.

REClone is distributed under the [MIT License](./LICENSE).

---

## Long-Term Objective

REClone aims to establish an independent, modular engine and development ecosystem through systematic research and reproducible engineering.

Every implemented subsystem should provide a reliable foundation for the next.

From binary formats and reflection metadata to resources, scenes, animation, rendering and gameplay.

**Research. Reconstruct. Reimplement. Build independently.**

---

[GitHub Repository](https://github.com/REClone-ART/REClone) |
[Issues](https://github.com/REClone-ART/REClone/issues) |
[Pull Requests](https://github.com/REClone-ART/REClone/pulls) |
[Continuous Integration](https://github.com/REClone-ART/REClone/actions)
