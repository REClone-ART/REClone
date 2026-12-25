---
name: reclone-ci-release
description: "Verify builds, CI, pull requests, releases and repository documentation."
---

# reclone-ci-release

Check [AGENTS.md](../../../AGENTS.md#validation-policy), the current working tree, HEAD and [the handoff](../../../DEVELOPMENT_HANDOFF.md#current-task) before acting. Follow the project input restrictions. Keep game bytes, private paths and sample hashes outside Git. Separate generated results from comparisons with permitted originals. Report the exact revision, commands run, results and remaining blockers. Preserve current work and obtain authorization for any commit, push or merge.

## Workflow

Inspect current workflows and exact commit checks. Run relevant local tests and both platform builds when available. Distinguish pending, failed, skipped and passed. Review diff for proprietary assets, licenses and unrelated changes. Update README and compatibility docs only to evidence-supported scope. Never merge or publish without authorization.

## Deliverable

State the scope, evidence, changes, verification results, limitations and next action.

## Versioned resource checks

Match each run to the exact PR head or push SHA. Verify the CTest count on both platforms and the results of any applicable schema workflows. A green run with skipped targets needs investigation. Report a Python count only from a log that shows it. Keep private assets and local source checkouts out of artifacts.

Start with the [format registry](../../../docs/research/MASTER_FORMAT_REGISTRY.md) and [native coverage](../../../docs/research/NATIVE_IMPLEMENTATION_COVERAGE.md).
