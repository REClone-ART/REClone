---
name: reclone-checkpoint
description: "Resume REClone development, select the next milestone, or reconcile a handoff."
---

# reclone-checkpoint

Check [AGENTS.md](../../../AGENTS.md#validation-policy), the current working tree, HEAD and [the handoff](../../../DEVELOPMENT_HANDOFF.md#current-task) before acting. Follow the project input restrictions. Keep game bytes, private paths and sample hashes outside Git. Separate generated results from comparisons with permitted originals. Report the exact revision, commands run, results and remaining blockers. Preserve current work and obtain authorization for any commit, push or merge.

## Workflow

Compare current main, open PRs and CI with the handoff. Identify stale claims. Check the saved file hashes before applying a patch and skip code that is already present. Choose one bounded milestone with dependencies, acceptance criteria and explicit non-goals. Do not restart completed research. Record revision, changed files, evidence and next action.

## Deliverable

State the scope, evidence, changes, verification results, limitations and next action.

## Versioned resource checks

Resolve the current main SHA, open PRs and its exact CI jobs before comparing the handoff. Distinguish the published tree from private review patches, check which patches are already present, and run the next bounded implementation or test. Apply the original input policy in AGENTS.md. Keep DMC5 on generated fixtures. Missing retail files for other games never block development. Review the 84 candidate records and keep the operation, source, limitations and next executable step current.

Start with the [format registry](../../../docs/research/MASTER_FORMAT_REGISTRY.md) and [native coverage](../../../docs/research/NATIVE_IMPLEMENTATION_COVERAGE.md).
