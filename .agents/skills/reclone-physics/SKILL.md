---
name: reclone-physics
description: "Develop CHAIN, CHAIN2, CLSP, JCNS, RCOL, MCOL, BVHM, GPUC and runtime physics."
---

# reclone-physics

Check [AGENTS.md](../../../AGENTS.md#validation-policy), the current working tree, HEAD and [the handoff](../../../DEVELOPMENT_HANDOFF.md#current-task) before acting. Follow the project input restrictions. Keep game bytes, private paths and sample hashes outside Git. Separate generated results from comparisons with permitted originals. Report the exact revision, commands run, results and remaining blockers. Preserve current work and obtain authorization for any commit, push or merge.

## Workflow

Separate binary decoding, logical colliders, spatial queries and simulation. Verify units, transforms, collision masks, shape types, constraints and fixed-step integration. Use deterministic synthetic tests for penetration, resting contacts, limits and timestep sensitivity. Treat GPU strands and CPU chains as separate systems. Never label inspection as simulation compatibility.

## Deliverable

State the scope, evidence, changes, verification results, limitations and next action.

## Versioned resource checks

Separate CHAIN and CHAIN2 profiles. Compare CHAIN.46 group and node ranges using independent absolute offsets. The +74 count and 56-byte candidate fit the two-row samples. Keep uncertain fields opaque. Validate CLSP, JCNS, RCOL, MCOL, BVHM and GPUC independently. Use permitted originals where available and generated fixtures elsewhere. Keep directory parsing, collision queries, constraint evaluation and simulation separate.

Start with the [format registry](../../../docs/research/MASTER_FORMAT_REGISTRY.md) and [native coverage](../../../docs/research/NATIVE_IMPLEMENTATION_COVERAGE.md).
