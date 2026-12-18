# REClone

[![License: MIT](https://img.shields.io/badge/License-MIT-blue.svg)](./LICENSE)
[![C++20](https://img.shields.io/badge/C%2B%2B-20-blue.svg)](#technology-stack)
[![C++ CI](https://github.com/REClone-ART/REClone/actions/workflows/ci.yml/badge.svg?branch=main)](https://github.com/REClone-ART/REClone/actions/workflows/ci.yml)
[![RSZ Schema Validation](https://github.com/REClone-ART/REClone/actions/workflows/schema-validation.yml/badge.svg)](https://github.com/REClone-ART/REClone/actions/workflows/schema-validation.yml)
[![Multi-Game Validation](https://github.com/REClone-ART/REClone/actions/workflows/multi-schema-validation.yml/badge.svg)](https://github.com/REClone-ART/REClone/actions/workflows/multi-schema-validation.yml)
[![Version](https://img.shields.io/badge/version-0.1.0-blue.svg)](#current-development-status)
[![Development](https://img.shields.io/badge/development-active-orange.svg)](#roadmap)

**An independent, metadata-driven engine research,
file-format, asset and runtime ecosystem inspired by
Capcom's RE Engine.**

REClone aims to understand and independently implement
the technologies required for a modern modular 3D engine.

The project follows a formats-first development approach:
binary formats, reflection metadata, serialization and
resource infrastructure form the foundation for future
scene reconstruction, animation, rendering and gameplay.

REClone is not Capcom's proprietary RE Engine source code
and does not claim complete binary compatibility.

---

## RE3 reference data

[Import and inspect five verified REE-Lib resource files](docs/development/RE3_REFERENCES.md).
REClone uses 81 built-in file version hints for RE3 non-RT. With a local
cache you can look up enums, subclass lists, effect descriptions, prefab
properties and proposed RSZ field changes. The comparison tool checks
field names against both pinned RE3 schemas without editing either one.

## Phase 3.5 and 4A · Inspect RE3 scenes

[Inspect an SCN.20 file or a mounted scene](docs/development/PHASE_4A.md)
and review its objects, component slots, folders, prefab references,
resource paths and external UserData. The inspector retains the original
bytes. [Scene evidence](docs/research/RE3_SCENE_EVIDENCE.md) explains
the generated tests and the limits of the current structural reader.

## Phase 3 · Inspect RE3 resources and archives

[Mount an extracted STM directory or a plain KPKA 4.0 archive](docs/development/PHASE_3.md).
List entries, inspect a USER.2 directly, trace paths in USER tables or extract
one file to a new destination. Sources remain read-only. No schema dump is
needed for inventory or dependency tracing.

## Phase 2C · Export and restore a game-rank copy

The [export guide](docs/development/PHASE_2C.md) walks through unchanged
export, one scalar change and exact restoration on generated data.
The RE3 non-RT game-rank command requires a pinned local schema, the source
SHA-256 and a new output path. Keep the original and the JSON undo receipt.

## Phase 2B.5 · Use a local metadata catalog

The [catalog guide](docs/development/PHASE_2B5.md) shows how to verify
local dumps by content, import them into separate cache directories and
run the checks offline. It includes a report for all **22 REasy dumps**
and the **eight strict RE_RSZ schemas**. Ambiguous parents and unknown
field types stay unresolved. The RE3 field reader retains its original pin.

## Phase 2B · Read RE3 game-rank fields

The [field inspection guide](docs/development/PHASE_2B.md) shows how to
read a standalone RE3 non-RT game-rank USER.2 file with the verified REasy
schema. Inspect values, original bits, array counts, typed references and
their exact byte ranges. This mode is read-only and requires explicit selection.

## Phase 2A · Inspect an RE3 USER.2 file

The [read-only inspection guide](docs/development/PHASE_2A.md) covers
the supported envelope, validation commands, metadata candidates and
the observations from a private RE3 sample. The inspector reports
RSZ v16 sections, roots, type IDs and CRCs. By default the payload stays opaque.

## Phase 1 baseline

Start with the [GitHub review and validation guide](docs/development/PHASE_1.md).
It links the complete files for each change and includes a command-line build without an IDE.

- [Source audit](docs/development/PHASE_1_AUDIT.md) and [research evidence](docs/research/RE_ENGINE_RESEARCH.md)
- [Metadata results and inheritance](docs/research/METADATA_VALIDATION.md) and [RSZ binary observations](docs/research/RSZ_BINARY_FORMAT.md)
- [Architecture and component contracts](docs/architecture/ENGINE_ARCHITECTURE.md) and [development roadmap](docs/development/DEVELOPMENT_ROADMAP.md)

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

REClone is an independent formats-first research and
development project.

Its long-term objectives include:

- Reading documented RE Engine resource formats.
- Implementing metadata-driven reflection and serialization.
- Reconstructing serialized objects and resource relationships.
- Loading scenes, prefabs and component structures.
- Processing geometry, materials, textures and animations.
- Establishing modular resource management.
- Developing an independent entity-component architecture.
- Providing rendering, physics and scripting systems.
- Supporting gameplay reconstruction and prototyping.
- Developing inspection, editing and conversion tools.
- Supporting interoperability with external engines.

The objective is not simply asset extraction.

REClone aims to understand how engine subsystems work
together and independently reconstruct their concepts
through reproducible engineering.

---

## Current Development Status

| Property | Status |
|---|---|
| Project version | 0.1.0 |
| Development stage | RE3 resource mounts and read-only SCN.20 structural inspection |
| Primary language | C++20 |
| Build system | CMake |
| CI platforms | Linux and Windows |
| Research tools | Python |
| Strict RE_RSZ snapshots | 8 |
| RE_RSZ registered class occurrences | 692,218 |
| RE_RSZ serialized field occurrences | 401,252 |
| RE_RSZ serialized token recognition | 100% |
| RE_RSZ unknown serialized field occurrences | 0 |
| Full REasy snapshots | 22 (8 baseline and 14 research) |
| REasy declared parent links | 1,754,240 (22,807 ambiguous and 1 missing) |
| REasy unknown token occurrences | 554 across 11 spellings |
| Python metadata tool tests | 142 |
| RE_RSZ cross-game metadata comparisons | 28 |
| Binary field deserialization | RE3 game-rank subset |
| Independent runtime | Planned |
| Graphical editor | Planned |

The original RE_RSZ results from PR #18 and the REasy results
use independent catalogs. Unknown tokens remain unresolved.
Recognition alone cannot verify a binary layout.

### Implemented infrastructure

- [x] C++20 project infrastructure.
- [x] Modular core library.
- [x] Windows and Linux CI.
- [x] Bounds-checked BinaryReader.
- [x] Signed and unsigned integer reading.
- [x] Little-endian and big-endian reading.
- [x] Floating-point reading.
- [x] Binary positioning and alignment.
- [x] Fixed-length and null-terminated strings.
- [x] UTF-16 code unit reading.
- [x] Read-only STM directory and plain PAK 4.0 mounts.
- [x] Path hashing, explicit overlays and RE3 USER table dependencies.
- [x] Bounded decoding, single-file extraction and SHA-256 comparison.
- [x] RSZ header and document models.
- [x] Standard RSZ structural reader.
- [x] Bounded RE3 USER.2 inspection with an explicit profile.
- [x] Opt-in RE3 game-rank field and reference inspection.
- [x] Verified exports to a new file with undo arguments for scalar edits.
- [x] Text and JSON structural reports with SHA-256.
- [x] Optional comparison with four independently pinned RE3 inputs.
- [x] RSZ object table parsing.
- [x] RSZ instance information parsing.
- [x] Serialized payload preservation.
- [x] RSZ class and field metadata.
- [x] Schema registry.
- [x] JSON schema loader.
- [x] Duplicate identifier and class name detection.
- [x] Repeated field labels reported with distinct ordinals.
- [x] Duplicate JSON key detection.
- [x] Unnamed class support.
- [x] Unknown field diagnostics.
- [x] Strict schema loading.
- [x] Explicit schema profiles.
- [x] Profile-aware field type resolution.
- [x] Candidate correction diagnostics.
- [x] Opaque Data classification.
- [x] CLI schema inspection.
- [x] CLI schema profile selection.
- [x] Pinned multi-game schema manifest.
- [x] Git blob integrity verification.
- [x] SHA-256 integrity verification.
- [x] Automated schema acquisition.
- [x] Automated metadata auditing.
- [x] Cross-game metadata comparison.
- [x] SAX-based duplicate-key validation.
- [x] Optimized large-schema ingestion.
- [x] Native C++ cross-game schema validation.
- [x] Enum, Area and Cone token recognition.
- [x] Strict validation of eight pinned RE_RSZ schemas in CI.
- [x] Independent full REasy metadata and parent-link checks.
- [x] Preserved field order, explicit ancestry and cycle detection.
- [x] JSON, CSV and text research reports.
- [x] GitHub Actions report artifacts.

### Next development objectives

- Research binary field representations.
- Establish version-aware field decoding rules.
- Investigate opaque Data fields.
- Verify provisional schema corrections.
- Extend verified field layouts beyond the RE3 game-rank subset.
- Decode object and resource references.
- Reconstruct logical RSZ object graphs.
- Establish binary fixture and round-trip tests.

Complete metadata recognition must not be interpreted
as complete binary format compatibility.

---

## Architecture

REClone follows a modular, metadata-first architecture.

Binary format interpretation is separated from logical
object representation, resource management and runtime
execution.

### Long-term architecture

```mermaid
flowchart TD
    A["REClone Ecosystem"] --> B["Core Infrastructure"]
    A --> C["Development Tools"]
    A --> D["File Format Layer"]

    B --> E["Binary Reader and Writer"]
    B --> F["Validation and Diagnostics"]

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

This diagram represents the proposed REClone architecture,
not a confirmed description of Capcom's internal engine.

### RSZ processing architecture

```mermaid
flowchart TD
    A["Pinned Schema Manifest"] --> B["Integrity Verification"]
    B --> C["JSON Schema Metadata"]
    C --> D["SAX Duplicate-Key Validation"]
    D --> E["JSON Schema Loader"]

    F["Explicit Schema Profile"] --> G["Field Type Resolver"]
    E --> G
    G --> H["Schema Registry"]
    G --> I["Resolution Statistics and Diagnostics"]

    J["Binary RSZ Input"] --> K["BinaryReader"]
    K --> L["RSZ Structural Reader"]
    L --> M["RSZ Document"]

    H --> N["RE3 Game-Rank Field Observer"]
    M --> N
    N --> O["Future RSZ Object Graph"]

    C --> P["Metadata Audit and Comparison"]
    H --> Q["Cross-Game Validation"]
    I --> Q

    classDef implemented fill:#166534,color:#ffffff,stroke:#22c55e
    classDef planned fill:#334155,color:#ffffff,stroke:#94a3b8

    class A,B,C,D,E,F,G,H,I,J,K,L,M,N,P,Q implemented
    class O planned
```

### Architectural principles

1. Metadata-driven design.
2. Independent logical object representation.
3. Explicit game and schema version handling.
4. Non-destructive metadata interpretation.
5. Preservation of unknown information.
6. Bounds-checked binary operations.
7. Modular subsystem interfaces.
8. Reproducible validation.
9. Evidence-based binary decoding.
10. Separation of verified findings and hypotheses.

---

## RSZ Infrastructure

### BinaryReader

The BinaryReader provides foundational binary operations:

- Signed and unsigned integers.
- Configurable byte order.
- Floating-point values.
- Byte range access.
- Stream positioning.
- Bounds checking.
- Alignment.
- String and UTF-16 reading.

### RSZ structural reader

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
| Serialized payload preservation | Implemented |
| Complete UserData decoding | Planned |
| Binary field deserialization | RE3 game-rank subset |
| Logical object graph reconstruction | Planned |
| RSZ writer | Unchanged standard v16 spans with retained bytes |
| USER export | RE3 game-rank copy, one scalar edit and inverse restoration |

Structural parsing does not establish full game
compatibility.

### Schema registry

The schema registry preserves:

- Class type identifiers.
- Class names.
- CRC values.
- Field ordering.
- Serialized type tokens.
- Original engine type names.
- Field sizes.
- Field alignment.
- Array flags.
- Native flags.

Unnamed classes remain accessible through their
original numeric identifiers.

### Schema loader

The schema loader provides:

- JSON syntax and structural validation.
- SAX-based duplicate-key detection.
- Numeric identifier parsing.
- CRC validation.
- Integer range validation.
- Duplicate class detection.
- Unknown field diagnostics.
- Strict and non-strict loading modes.
- Explicit schema profile selection.
- Field resolution statistics.

The optimized loader separates SAX validation from
DOM construction to avoid expensive callback-based
parent-object scanning.

### Schema profiles

REClone uses explicitly selected source profiles instead
of assuming universal aliases across game versions.

The current profiles are:

| Profile | Purpose |
|---|---|
| unspecified | Generic metadata interpretation |
| re2-legacy-re-rsz-56f45a8 | Pinned RE2 legacy candidate corrections |

Selecting a profile does not independently verify the
input file's provenance.

The manifest-driven research tools perform integrity
verification before native C++ inspection.

### Field type resolution

| Status | Meaning |
|---|---|
| ReportedOnly | Serialized token recognized |
| CandidateCorrection | Metadata-supported provisional correction |
| ConflictingMetadata | Metadata does not match expected rules |
| OpaqueData | Generic Data without established semantics |
| Unresolved | Insufficient interpretation evidence |

Original serialized metadata remains unchanged.

Candidate corrections must not be interpreted as
verified binary decoding instructions.

---

## Schema Research and Validation

### Independent catalogs

The [REasy baseline](tools/rsz/reasy_manifest.json) covers eight full dumps.
The [research manifest](tools/rsz/reasy_research_manifest.json) adds fourteen
at the same upstream revision. [Metadata validation](docs/research/METADATA_VALIDATION.md)
explains the separate caches, raw hashes, Git LFS check and unresolved fields.

### Pinned RE_RSZ source

Repository:

https://github.com/alphazolam/RE_RSZ

Revision:

```text
56f45a82001a05d6fc9f6c2dc2b97f00a64acf6e
```

All eight schema snapshots are recorded in:

[tools/rsz/schema_manifest.json](tools/rsz/schema_manifest.json)

The manifest records:

- Game and schema variant.
- Upstream repository and revision.
- Source filename.
- Git blob SHA-1.
- SHA-256 checksum.
- Selected interpretation profile.
- Validation status.
- Expected regression statistics.

### Verified RE_RSZ cross-game results

| Schema | Classes | Fields | Opaque Data | Unknown |
|---|---:|---:|---:|---:|
| RE2 Legacy | 51,747 | 38,045 | 11,268 | 0 |
| RE2 RT | 80,175 | 43,718 | 15,826 | 0 |
| RE3 Legacy | 76,483 | 48,273 | 14,211 | 0 |
| RE3 RT | 88,391 | 52,505 | 17,243 | 0 |
| RE7 Legacy | 48,451 | 40,717 | 9,549 | 0 |
| RE7 RT | 79,409 | 48,368 | 15,641 | 0 |
| RE Village | 114,877 | 51,535 | 13,446 | 0 |
| RE4 Remake | 152,685 | 78,091 | 20,266 | 0 |
| **Total** | **692,218** | **401,252** | **117,450** | **0** |

All eight pinned RE_RSZ schemas pass strict native
C++ metadata validation.

Totals are aggregated occurrences across schema snapshots,
not deduplicated engine-wide class or field counts.

### Aggregate field resolution statistics

| Classification | Occurrences |
|---|---:|
| ReportedOnly | 283,180 |
| CandidateCorrection | 598 |
| ConflictingMetadata | 0 |
| OpaqueData | 117,450 |
| Unresolved | 24 |
| **Total** | **401,252** |

These categories describe metadata interpretation.

ReportedOnly does not establish a verified binary layout.

Approximately 29.27% of all field occurrences are
classified as opaque Data.

### Extended field recognition

The cross-game validation initially discovered three
additional unsupported serialized tokens.

| Token | Schema | Occurrences |
|---|---|---:|
| Enum | RE7 Legacy | 2,756 |
| Area | RE4 Remake | 2 |
| Cone | RE4 Remake | 2 |

All three tokens now have independent FieldKind
identifiers and exact token mappings.

Binary representations remain subject to further research.

See:

[Extended RSZ field type research](docs/research/rsz-extended-field-types.md)

### RE2 legacy candidate corrections

The pinned RE2 legacy schema contains historical
metadata inconsistencies.

| Reported token | Candidate interpretation | Count |
|---|---|---:|
| Line | LineSegment | 6 |
| LineSegment | Obb | 9 |
| OBB | Plane | 1 |
| PlaneXZ | Point | 3 |
| Point | Range | 227 |
| Range | RangeI | 10 |
| Segment | Size | 5 |
| Size | Sphere | 1 |
| Uri | GameObjectReference | 329 |
| GameObjectRef | RuntimeType | 7 |
| **Total** | | **598** |

Candidate rules require exact metadata matches and
explicit selection of the pinned RE2 legacy profile.

They are provisional interpretations, not confirmed
binary layouts.

See:

[RE2 legacy type audit](docs/research/rsz-re2-legacy-type-audit.md)

### Cross-game comparison

The Python research infrastructure provides:

- Eight verified schema inventories.
- Twenty-eight pairwise schema comparisons.
- Serialized token occurrence matrices.
- Metadata signature matrices.
- Representative field examples.
- Original engine type variation reports.
- Source provenance reports.

The initial comparison identified 935 original type names
with different reported token sets across schemas.

These variations are research candidates rather than
automatically confirmed schema errors.

### Additional research targets

- Devil May Cry 5.
- Monster Hunter Rise.
- Street Fighter 6.
- Dragon's Dogma 2.
- Monster Hunter Wilds.
- Additional RE Engine titles and schema versions.

These titles have not yet been validated through the
current Resident Evil metadata regression pipeline.

### Reproducible validation evidence

- [PR #13 — Unknown field diagnostics](https://github.com/REClone-ART/REClone/pull/13)
- [PR #14 — Metadata auditing](https://github.com/REClone-ART/REClone/pull/14)
- [PR #15 — Schema profiles](https://github.com/REClone-ART/REClone/pull/15)
- [PR #16 — Multi-game validation](https://github.com/REClone-ART/REClone/pull/16)
- [PR #17 — Native C++ cross-game validation](https://github.com/REClone-ART/REClone/pull/17)
- [PR #18 — Extended field type recognition](https://github.com/REClone-ART/REClone/pull/18)
- [Successful strict cross-game validation](https://github.com/REClone-ART/REClone/actions/runs/49560961664)

---

## Format Support

| Format | Purpose | Status |
|---|---|---|
| RSZ binary | Serialized objects | Partial structural reader |
| RSZ JSON | Class and field metadata | Implemented |
| SCN | Scene resources | [Read-only RE3 SCN.20 tables](docs/development/PHASE_4A.md) |
| PFB | Prefab resources | Planned |
| USER | Serialized user resources | [RE3 USER.2 inspection and restricted game-rank export](docs/development/PHASE_2C.md) |
| PAK | Resource archives | [Plain 4.0 subset, stored, raw DEFLATE and Zstandard](docs/development/PHASE_3.md) |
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

Extensions and layouts may vary by game and engine
version.

A format will only be marked as fully supported after
implementation and reproducible validation.

---

## Repository Structure

```text
REClone/
|-- .github/
|   `-- workflows/
|       |-- ci.yml
|       |-- schema-validation.yml
|       `-- multi-schema-validation.yml
|
|-- apps/
|   `-- cli/
|       |-- CMakeLists.txt
|       |-- main.cpp
|       |-- re3_pins.cmake
|       |-- resource_command.cpp
|       |-- resource_command.hpp
|       |-- scene_inspector.cpp
|       |-- scene_inspector.hpp
|       |-- sha256.cpp
|       |-- sha256.hpp
|       |-- staged_output.cpp
|       |-- staged_output.hpp
|       |-- user_export.cpp
|       |-- user_io.cpp
|       |-- user_io.hpp
|       |-- user_inspector.cpp
|       `-- user_inspector.hpp
|
|-- cmake/
|   `-- ResourceCodecs.cmake
|
|-- docs/
|   |-- architecture/
|   |   `-- ENGINE_ARCHITECTURE.md
|   |-- development/
|   |   |-- DEVELOPMENT_ROADMAP.md
|   |   |-- PHASE_1.md
|   |   |-- PHASE_1_AUDIT.md
|   |   |-- PHASE_2A.md
|   |   |-- PHASE_2B.md
|   |   |-- PHASE_2B5.md
|   |   |-- PHASE_2C.md
|   |   |-- PHASE_3.md
|   |   `-- PHASE_4A.md
|   `-- research/
|       |-- METADATA_VALIDATION.md
|       |-- RE3_SCENE_EVIDENCE.md
|       |-- RE_ENGINE_RESEARCH.md
|       |-- RSZ_BINARY_FORMAT.md
|       |-- rsz-re2-legacy-type-audit.md
|       `-- rsz-extended-field-types.md
|
|-- include/
|   `-- reclone/
|       |-- core/
|       |   |-- binary_reader.hpp
|       |   `-- binary_writer.hpp
|       |-- scene/
|       |   `-- re3_scene_reader.hpp
|       |-- resource/
|       |   |-- catalog.hpp
|       |   |-- dependencies.hpp
|       |   `-- path.hpp
|       |-- user/
|       |   |-- re3_user_reader.hpp
|       |   |-- re3_rank_export.hpp
|       |   `-- re3_rank_fields.hpp
|       `-- rsz/
|           |-- re3_v16.hpp
|           |-- rsz_document.hpp
|           |-- rsz_header.hpp
|           |-- rsz_instance_info.hpp
|           |-- rsz_reader.hpp
|           |-- rsz_writer.hpp
|           `-- schema/
|               |-- class_definition.hpp
|               |-- field_definition.hpp
|               |-- field_type_resolution.hpp
|               |-- field_type_resolver.hpp
|               |-- schema_loader.hpp
|               |-- schema_profile.hpp
|               `-- schema_registry.hpp
|
|-- src/
|   |-- core/
|   |   |-- binary_reader.cpp
|   |   `-- binary_writer.cpp
|   |-- scene/
|   |   `-- re3_scene_reader.cpp
|   |-- resource/
|   |   |-- catalog.cpp
|   |   |-- dependencies.cpp
|   |   |-- pak.cpp
|   |   |-- pak.hpp
|   |   `-- path.cpp
|   |-- user/
|   |   |-- re3_user_reader.cpp
|   |   |-- re3_rank_export.cpp
|   |   `-- re3_rank_fields.cpp
|   |-- rsz/
|   |   |-- re3_v16.cpp
|   |   |-- utf16_pool.hpp
|   |   |-- rsz_reader.cpp
|   |   |-- rsz_writer.cpp
|   |   `-- schema/
|   |       |-- field_type_resolver.cpp
|   |       |-- schema_loader.cpp
|   |       `-- schema_registry.cpp
|   `-- CMakeLists.txt
|
|-- tests/
|   |-- core/
|   |   |-- binary_reader_tests.cpp
|   |   `-- binary_writer_tests.cpp
|   |-- scene/
|   |   `-- re3_scene_reader_tests.cpp
|   |-- resource/
|   |   `-- catalog_tests.cpp
|   |-- rsz/
|   |   |-- rsz_reader_tests.cpp
|   |   |-- rsz_preservation_tests.cpp
|   |   |-- schema_registry_tests.cpp
|   |   |-- schema_source_tests.cpp
|   |   |-- schema_loader_tests.cpp
|   |   `-- field_type_resolver_tests.cpp
|   |-- cli/
|   |   |-- scene_inspector_tests.py
|   |   |-- schema_inspector_tests.cmake
|   |   |-- resource_tests.py
|   |   |-- user_inspector_tests.py
|   |   |-- rank_export_tests.py
|   |   |-- staged_output_tests.cpp
|   |   `-- rank_field_tests.py
|   |-- user/
|   |   |-- re3_user_reader_tests.cpp
|   |   `-- re3_rank_field_tests.cpp
|   |-- tools/
|   |   |-- test_download_schemas.py
|   |   |-- test_compare_schemas.py
|   |   |-- test_metadata_sources.py
|   |   |-- test_metadata_catalog.py
|   |   |-- test_reasy_research.py
|   |   `-- test_validate_schema_loader.py
|   `-- CMakeLists.txt
|
|-- tools/
|   `-- rsz/
|       |-- audit_schema_types.py
|       |-- schema_manifest.json
|       |-- reasy_manifest.json
|       |-- reasy_research_manifest.json
|       |-- metadata_catalog.py
|       |-- schema_document.py
|       |-- compare_parent_links.py
|       |-- download_schemas.py
|       |-- compare_schemas.py
|       |-- validate_re3_scenes.py
|       `-- validate_schema_loader.py
|
|-- .gitignore
|-- CMakeLists.txt
|-- LICENSE
`-- README.md
```

Generated validation files are excluded from source
control through `.gitignore`.

---

## Building REClone

### Requirements

- C++20-compatible compiler and a C compiler for bundled codecs.
- CMake 3.20 or newer.
- Git.
- Python 3 for research tools and the USER CLI regression suite.
- For CLI hashing, Windows uses the system CNG library. Other systems
  require OpenSSL development files (`libssl-dev` on Ubuntu). Building
  only the core with `-DRECLONE_BUILD_CLI=OFF` avoids this dependency.
- Internet access for dependency and schema acquisition.

Supported CI environments:

- Ubuntu Linux.
- Microsoft Windows.

### Clone

```bash
git clone https://github.com/REClone-ART/REClone.git
cd REClone
```

### Configure

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DRECLONE_BUILD_TESTS=ON
```

### Build

```bash
cmake --build build --config Release --parallel
```

### Execute C++ tests

```bash
ctest --test-dir build -C Release --output-on-failure
```

### Execute Python tests

```bash
python -m unittest discover -s tests/tools -p "test_*.py" -v
```

### Build configuration

| Option | Default | Description |
|---|---|---|
| RECLONE_BUILD_CLI | ON | Build command-line tools |
| RECLONE_BUILD_TESTS | OFF | Build automated tests |
| RECLONE_BUILD_EDITOR | OFF | Reserved editor option |
| RECLONE_BUILD_RUNTIME | OFF | Reserved runtime option |

The editor and runtime options do not currently provide
complete implementations.

### Dependencies

REClone uses nlohmann/json 3.12.0 for JSON ingestion and zlib and
Zstandard for bounded [resource reads](docs/development/PHASE_3.md#read-limits-and-supported-layouts).

CMake prefers an installed matching version or retrieves
the pinned dependency archive and verifies its checksum.

---

## Command-Line Interface

### Display help

Linux:

```bash
./build/apps/cli/reclone --help
```

Windows with a single-configuration Ninja build

```powershell
.\build\apps\cli\reclone.exe --help
```

### Inspect a scene

```bash
reclone scene inspect sample.scn.20 --profile re3-legacy --json
reclone resource inspect sample.scn.20 --profile re3-legacy --stm /path/to/stm --scene
```

See the [scene guide](docs/development/PHASE_4A.md) for a generated example and offline catalog checks.

### Inspect the optional RE3 reference cache

```bash
./build/apps/cli/reclone reference inspect validation/ree-lib --profile re3-legacy --lookup via.Transform
```

See the [offline import instructions](docs/development/RE3_REFERENCES.md) for the ZIP and expected results.

### Inspect a mounted resource

```bash
./build/apps/cli/reclone resource list --profile re3-legacy --stm /path/to/natives/stm --limit 10
./build/apps/cli/reclone resource inspect escape/userdata/system/gamerankparameterdata.user.2 --profile re3-legacy --stm /path/to/natives/stm
```

See the [resource guide](docs/development/PHASE_3.md) for PAK mounting,
candidate names, digest checks, dependency tracing and output restrictions.

### Inspect a standalone USER resource

```bash
./build/apps/cli/reclone user inspect /path/to/file.user.2 --profile re3-legacy --json
```

Omit `--json` for text. Add `--catalog validation` after downloading the
[four RE3 snapshots](docs/development/PHASE_2A.md#compare-the-four-re3-snapshots).
The profile selects USER.2 explicitly. The tool reads the inner RSZ version from the file.
For game-rank files, add `--rank-fields validation/reasy/schemas/rszre3.json`
after [verifying the pinned REasy schema](docs/development/PHASE_2B.md).

For a new output file, use the [separate export and undo workflow](docs/development/PHASE_2C.md).
The inspect command never edits the resource.

### Display version

```bash
reclone --version
```

### List schema profiles

```bash
reclone schema profiles
```

### Inspect schema metadata

```bash
reclone schema inspect validation/schemas/rszre2.json
```

### Full REasy inspection

```bash
python tools/rsz/download_schemas.py --manifest tools/rsz/reasy_manifest.json --schema re3-legacy
reclone schema inspect validation/reasy/schemas/rszre3.json --format reasy --resolution-details
```

The default format is `re-rsz`. The REasy adapter accepts the
`unspecified` profile only. The RE3 example has 14 unknown field
occurrences. Strict inspection rejects this input as expected.

### Strict inspection

```bash
reclone schema inspect validation/schemas/rszre2.json --strict
```

Strict mode rejects unknown serialized field tokens.

### Explicit schema profile

```bash
reclone schema inspect validation/schemas/rszre2.json --strict --profile re2-legacy-re-rsz-56f45a8 --resolution-details
```

This command displays detailed provisional type
interpretations for the selected RE2 legacy profile.

### Available diagnostic information

- Selected document format, declared parent links and missing targets.
- Registered class count.
- Serialized field count.
- Recognized and unknown field counts.
- Original field metadata.
- Reported-only fields.
- Candidate corrections.
- Conflicting metadata.
- Opaque Data fields.
- Unresolved fields.
- Detailed resolution diagnostics.

The examples using `reclone` assume the executable
is available through PATH or its full build path.

Strict inspection does not certify binary compatibility.

### Planned CLI functionality

- Additional RSZ versions and container layouts.
- Field-level binary decoding for additional layouts.
- Object graph inspection.
- Dependencies embedded in instance fields, prefabs and scenes.
- Additional archive layouts and codecs with independent evidence.
- Asset conversion.

---

## Research Tools

The research tools use Python's standard library.

Python is not required by the C++ core library.

### Download pinned schemas

```bash
python tools/rsz/download_schemas.py
```

Schema files are verified against the manifest before
being published to the local schema directory.

Default output:

```text
validation/schemas/
validation/schema-downloads.json
```

### Audit field types

```bash
python tools/rsz/audit_schema_types.py validation/schemas/rszre2.json validation/schema-type-audit.csv
```

The audit groups fields by serialized token, original
engine type, size, alignment and serialization flags.

### Compare schemas

```bash
python tools/rsz/compare_schemas.py
```

Default report directory:

```text
validation/comparison/
```

Generated reports include:

```text
schema-summary.csv
token-matrix.csv
metadata-matrix.csv
metadata-examples.csv
original-type-variations.csv
schema-comparison.json
```

### Validate native C++ schema loading

```bash
python tools/rsz/validate_schema_loader.py --cli build/apps/cli/reclone --require-complete-recognition
```

The validator verifies schema integrity, invokes the
compiled REClone CLI, checks regression statistics and
generates per-schema inspection reports.

Default report directory:

```text
validation/loader/
```

Individual schemas can be selected using:

```bash
python tools/rsz/validate_schema_loader.py --cli build/apps/cli/reclone --schema re4
```

On Windows, provide the appropriate executable path.

---

## Testing and Continuous Integration

### C++ testing

The C++ regression suites cover:

- BinaryReader and bounded BinaryWriter operations.
- SCN.20 tables, path origins, slot ownership, cycles and byte preservation.
- RSZ structural parsing.
- Schema registry behavior.
- Schema source isolation, parent resolution and unknown token retention.
- JSON schema loading.
- Field type resolution.
- CLI schema inspection.
- USER envelope bounds, offset origins, preservation and read-only reports.
- Resource catalogs, archive codecs, source changes, cancellation and dependency cycles.
- Unchanged RSZ v16 export, rank field changes, inverse checks and staging failures.

### Python testing

| Test suite | Tests |
|---|---:|
| Schema downloader | 36 |
| Schema comparison | 35 |
| Native loader validation | 39 |
| Metadata sources and inheritance | 10 |
| Additional REasy snapshots | 6 |
| Offline metadata catalog | 6 |
| RE3 resource import and patch comparison | 10 |
| **Total** | **142** |

### Continuous integration workflows

| Workflow | Purpose |
|---|---|
| C++ CI | Linux and Windows compilation and testing |
| RSZ Schema Validation | Pinned RE2 audit and profile validation |
| Multi-Game RSZ Schema Validation | Strict RE_RSZ validation and independent REasy baselines |

The multi-game workflow:

1. Executes Python regression tests.
2. Downloads and verifies pinned schemas.
3. Generates cross-game metadata comparisons.
4. Checks comparison invariants.
5. Builds the native C++ executable.
6. Inspects all eight pinned RE_RSZ schemas.
7. Enforces manifest regression baselines.
8. Requires complete serialized token recognition for RE_RSZ.
9. Verifies the eight baseline REasy pins, exact unknown tokens and parent counts.
10. Compares parent endpoints and publishes separate validation reports.
11. Tests USER.2 inspection on generated tables with matching, ambiguous and mixed metadata.
12. Checks a synthetic game-rank trace and rejection of changed field labels and invalid targets.
13. Verifies unchanged output, isolated scalar edits and restoration against independently packed bytes.
14. Checks synthetic SCN.20 controls and the local folder audit against verified RE3 metadata.
15. Validates fourteen additional REasy dumps and discovers all thirty inputs offline.

Unknown token regressions and failed schema loading
cause validation to fail.

### Validation principles

- Test malformed and incomplete inputs.
- Validate binary boundaries.
- Preserve unknown metadata.
- Retain regression tests for resolved issues.
- Pin external research inputs.
- Verify source revisions and checksums.
- Separate metadata recognition from binary verification.
- Avoid unverified compatibility claims.

---

## Technology Stack

### Current technologies

| Technology | Purpose |
|---|---|
| C++20 | Core implementation |
| CMake | Build configuration |
| CTest | C++ regression testing |
| nlohmann/json 3.12.0 | JSON ingestion |
| zlib and Zstandard | Bounded archive reads |
| Python | Research automation |
| Git | Version control |
| GitHub Actions | Continuous integration |
| Markdown | Documentation |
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
| Unreal Engine | External prototype integration |
| ECS | Independent runtime object composition |

Future dependencies remain subject to technical and
licensing review.

---

## Roadmap

The [development roadmap](docs/development/DEVELOPMENT_ROADMAP.md)
defines the baseline and the evidence required before each new capability.
The checklist below tracks the wider project backlog.

### Phase 1 - Core Infrastructure

- [x] C++20 build infrastructure.
- [x] Cross-platform continuous integration.
- [x] BinaryReader implementation.
- [x] Binary bounds validation.
- [x] Automated regression tests.
- [x] Bounded BinaryWriter with both byte orders.
- [ ] Expanded diagnostics and logging.
- [ ] Shared format version handling.

### Phase 2 - RSZ Metadata and Serialization

- [x] RSZ document data model.
- [x] Standard RSZ structural reader.
- [x] Object and instance information tables.
- [x] Class and field metadata.
- [x] Schema registry.
- [x] JSON schema loader.
- [x] CLI schema inspector.
- [x] Unknown field diagnostics.
- [x] Metadata auditing.
- [x] Explicit schema profiles.
- [x] Profile-aware field type resolver.
- [x] Resolution statistics and diagnostics.
- [x] Multi-game schema manifest.
- [x] Cross-game metadata comparison.
- [x] Optimized large-schema loading.
- [x] Native C++ cross-game validation.
- [x] Complete token recognition for eight RE_RSZ schemas.
- [x] Separate REasy metadata ingestion and declared parent relationships.
- [x] Strict cross-game regression validation.
- [x] Offline schema discovery and separate experimental REasy validation.
- [x] RE3 game-rank scalar, array and typed reference observations.
- [ ] Binary field layout research for other profiles.
- [ ] Opaque Data semantic research.
- [ ] Primitive binary field decoding.
- [ ] Structured binary field decoding.
- [ ] String and array decoding.
- [ ] Enum representation verification.
- [ ] Object and resource reference decoding.
- [ ] UserData decoding.
- [ ] RSZ object deserialization.
- [ ] Logical object graph reconstruction.
- [x] Unchanged v16 preservation and reversible RE3 game-rank scalar edits.
- [ ] Variable-size RSZ serialization.
- [ ] Round-trip testing across additional layouts.

### Phase 3 - Resource and Archive Infrastructure

The [tested RE3 subset](docs/development/PHASE_3.md) includes the following.

- [x] Plain KPKA 4.0 indexing and paged JSON reports.
- [x] Read-only STM mounts and single-file extraction to a new path.
- [x] ASCII path normalization, hash lookup and explicit overlay selection.
- [x] Resource hashes, SHA-256 and RE3 suffix hints.
- [x] Dependency tracking across the three USER.2 path tables.
- [x] Per-session bounded cache and cancellation.
- [x] Explicit RE3 non-RT profile and version dispatch.
- [ ] Independent checks on build-identified shipping archives.
- [ ] Additional game profiles and archive layouts.

### Phase 4 - Scene and Prefab Infrastructure

- [x] Read-only structural inspection of the selected RE3 USER.2 layout.
- [x] Read-only field traces for the RE3 game-rank subset.
- [x] New-file export and recovery for the same subset.
- [ ] General USER field decoding and resource loading.
- [ ] PFB resource loading.
- [x] RE3 SCN.20 structural inspection and direct parent checks.
- [ ] General SCN field decoding and additional scene profiles.
- [ ] Object construction.
- [ ] Component reconstruction.
- [ ] Resource reference resolution.
- [ ] Transform hierarchies.
- [ ] Scene graph representation.
- [ ] Scene and prefab serialization.

### Phase 5 - 3D Asset Pipeline

- [ ] MESH header and version handling.
- [ ] Vertex and index buffer processing.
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

### Phase 6 - Animation and Rendering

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

### Phase 7 - Independent Runtime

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

### Phase 8 - Development Environment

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

Research references are not automatically approved
dependencies.

Third-party integrations must consider licensing,
attribution, compatibility and maintenance requirements.

---

## Contributing

REClone welcomes researchers, developers, technical
artists and members of the modding community.

Current contribution priorities include:

- Binary format documentation.
- RSZ binary field representation research.
- Opaque Data classification.
- Game-specific metadata analysis.
- Reproducible binary fixtures.
- C++ regression testing.
- Python research tooling.
- Technical documentation.

### Development workflow

1. Establish the research objective.
2. Create a dedicated feature branch.
3. Implement an isolated change.
4. Add appropriate regression tests.
5. Document assumptions and limitations.
6. Open a pull request.
7. Verify relevant CI checks.
8. Review and merge into main.

Research contributions must distinguish verified
findings from provisional hypotheses.

---

## Legal and Licensing

REClone is an independent open-source research and
development project.

- REClone is not affiliated with or endorsed by Capcom.
- RE Engine and associated trademarks remain the
  property of their respective owners.
- Proprietary RE Engine source code is not required
  or included.
- Third-party materials remain subject to their
  respective licenses.
- Copyrighted game assets must not be redistributed
  without appropriate authorization.
- Contributors must respect licensing and attribution
  requirements.

REClone is distributed under the [MIT License](./LICENSE).
The RE3 version map derives from [REE-Lib-Resources](resources/ree-lib/LICENSE),
copyright 2025 shadowcookie, under its MIT license.

---

## Long-Term Objective

REClone aims to establish an independent modular engine
and development ecosystem through systematic research
and reproducible engineering.

From binary formats and reflection metadata to resources,
scenes, animation, rendering and gameplay.

**Research. Reconstruct. Reimplement. Build independently.**

---

[GitHub Repository](https://github.com/REClone-ART/REClone) |
[Issues](https://github.com/REClone-ART/REClone/issues) |
[Pull Requests](https://github.com/REClone-ART/REClone/pulls) |
[Continuous Integration](https://github.com/REClone-ART/REClone/actions)
