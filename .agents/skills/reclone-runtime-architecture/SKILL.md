---
name: reclone-runtime-architecture
description: "Design native C++20 engine subsystems, scene lifecycle, gameplay runtime and platform boundaries."
---

# reclone-runtime-architecture

Check [AGENTS.md](../../../AGENTS.md#validation-policy), the current working tree, HEAD and [the handoff](../../../DEVELOPMENT_HANDOFF.md#current-task) before acting. Follow the project input restrictions. Keep game bytes, private paths and sample hashes outside Git. Separate generated results from comparisons with permitted originals. Report the exact revision, commands run, results and remaining blockers. Preserve current work and obtain authorization for any commit, push or merge.

## Workflow

Keep logical objects independent from game-specific serialized layouts; use explicit compatibility adapters. Define ownership, handles, lifetime, threading and dependency direction. Separate resource loading, scene graph, animation, physics, rendering and editor. Introduce abstractions only for demonstrated needs. Validate lifecycle, failure recovery and teardown.

## Deliverable

State the scope, evidence, changes, verification results, limitations and next action.

## Versioned resource checks

Give JCNS outputs separate pose, morph and material targets. Preserve source ordering and version choices. Leave cross-system scheduling open until measured.

Start with the [format registry](../../../docs/research/MASTER_FORMAT_REGISTRY.md) and [native coverage](../../../docs/research/NATIVE_IMPLEMENTATION_COVERAGE.md).
