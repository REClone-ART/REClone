---
name: reclone-rsz-resources
description: "Develop RSZ, PAK, SCN, PFB, USER, metadata and resource mounting."
---

# reclone-rsz-resources

Check [AGENTS.md](../../../AGENTS.md#validation-policy), the current working tree, HEAD and [the handoff](../../../DEVELOPMENT_HANDOFF.md#current-task) before acting. Follow the project input restrictions. Keep game bytes, private paths and sample hashes outside Git. Separate generated results from comparisons with permitted originals. Report the exact revision, commands run, results and remaining blockers. Preserve current work and obtain authorization for any commit, push or merge.

## Workflow

Keep game/version/schema identities explicit. Resolve type hashes, field alignment, object references and external resources without conflating serialized and runtime layouts. Validate cycles, missing resources, path traversal, decompression budgets and duplicate hashes. Preserve opaque fields; test graph ownership and roundtrip separately.

## Deliverable

State the scope, evidence, changes, verification results, limitations and next action.

## Versioned resource checks

Keep global and local metadata variants per build. A name match or alternate CRC does not validate ContextSteam or GroundFixer. Check the owning instance and end offset.

Start with the [format registry](../../../docs/research/MASTER_FORMAT_REGISTRY.md) and [native coverage](../../../docs/research/NATIVE_IMPLEMENTATION_COVERAGE.md).
