---
name: reclone-upstream-research
description: "Audit RE Engine reference repositories, resolve layout disagreements or refresh source provenance."
---

# reclone-upstream-research

Check [AGENTS.md](../../../AGENTS.md#validation-policy), the current working tree, HEAD and [the handoff](../../../DEVELOPMENT_HANDOFF.md#current-task) before acting. Follow the project input restrictions. Keep game bytes, private paths and sample hashes outside Git. Separate generated results from comparisons with permitted originals. Report the exact revision, commands run, results and remaining blockers. Preserve current work and obtain authorization for any commit, push or merge.

## Workflow

Pin the repository, commit, path and relevant lines. Compare independent implementations against generated fixtures and permitted originals where available. Record licenses and distinguish observed fields from inference. Prioritize REasy, RE-Engine-Lib, REE-Lib-Resources, RE-Chain-Editor, RE Engine 010 Templates, REFramework, REE-Content-Editor, MMTR-Workbench and relevant specialized tools. Check whether sources share ancestry before treating them as independent. Do not copy incompatible code or assume latest source matches every game.

## Deliverable

State the scope, evidence, changes, verification results, limitations and next action.

## Versioned resource checks

Use the [pinned list inventory and counting rules](../../../docs/research/MDF2_PACKED_PROFILES.md#sources-and-counting-rules) for REasy, Ekey and REE-Lib-Resources. Count historical snapshots separately. When comparing forks, record the direct parent and its revision separately from the network root. Compare changed source bodies before treating a fork as independent evidence.

The registry tracks 21 REasy MESH profile modules, 23 REE-Lib configurations, 22 shading datasets in 12 layouts and 684 definitions in 14 texture catalogs. Compare exact revisions, paths, blobs, licenses and ancestry incrementally. Retain DD2, Rise, Exoprimal, MDF2.51 and shared TEX conflicts until new evidence changes them. Keep E0–E4 distinct.

Start with the [format registry](../../../docs/research/MASTER_FORMAT_REGISTRY.md) and [native coverage](../../../docs/research/NATIVE_IMPLEMENTATION_COVERAGE.md).
