# REClone engineering guidance

Independent native C++20 engine compatible with versioned RE Engine resources. Current repository and verified evidence are authoritative. Keep proprietary inputs private, record source provenance and licenses, preserve unsupported fields, and avoid unsupported compatibility claims. Use scoped skills under .agents/skills. Prefer small reviewable milestones and synthetic regression fixtures. Never confuse source research, parsing, original-binary validation, runtime execution and roundtrip support. Preserve existing tests and document actual outcomes. Do not commit, push or merge without user authorization.

## Rendering resource priority

Start with the [format registry](docs/research/MASTER_FORMAT_REGISTRY.md), [native coverage](docs/research/NATIVE_IMPLEMENTATION_COVERAGE.md) and [original file gates](docs/research/ORIGINAL_BINARY_VALIDATION.md). Develop one tested MESH, MDF2 or TEX family at a time across games. Keep animation, physics, RSZ, shader, runtime and editor work in the backlog. Preserve all 14 scoped skills and the existing verification entry point. Check main and CI before applying a handoff.

## Validation policy

Develop versioned read, edit and create operations across RE Engine games. Test original files only from project-supplied Steam extracts of RE2, RE3 and Resident Evil Resistance. Keep build attribution separate for shared versions. For every other game, including DMC5, use pinned references and generated fixtures. Continue development when original evidence is unavailable. Record original comparisons separately from generated tests, serialization and runtime behavior.

When parallel work is requested, assign independent work by scope. Use geometry and binary formats for implementation, quality for independent generated checks and CI or checkpoint review for integration. One owner should build and verify the combined tree. The role instructions are on demand. A CI workflow runs only its configured jobs.
