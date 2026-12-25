---
name: reclone-performance
description: "Profile and optimize engine loading, rendering, animation or physics."
---

# reclone-performance

Check [AGENTS.md](../../../AGENTS.md#validation-policy), the current working tree, HEAD and [the handoff](../../../DEVELOPMENT_HANDOFF.md#current-task) before acting. Follow the project input restrictions. Keep game bytes, private paths and sample hashes outside Git. Separate generated results from comparisons with permitted originals. Report the exact revision, commands run, results and remaining blockers. Preserve current work and obtain authorization for any commit, push or merge.

## Workflow

Measure a reproducible baseline first with revision, workload, hardware and configuration. Separate CPU, GPU, IO and memory costs. Compare distributions and output correctness after changes. Avoid speculative optimization and unbounded caches. Report tradeoffs and regression thresholds.

## Deliverable

State the scope, evidence, changes, verification results, limitations and next action.

## Versioned resource checks

Track unique Git blobs separately from paths and benchmark shared ranges once per payload. Include cold and warm cache runs and compare decoded outputs.

Start with the [format registry](../../../docs/research/MASTER_FORMAT_REGISTRY.md) and [native coverage](../../../docs/research/NATIVE_IMPLEMENTATION_COVERAGE.md).
