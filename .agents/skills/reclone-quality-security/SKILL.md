---
name: reclone-quality-security
description: "Review C++20 code, test regressions, fuzz parsers, or investigate security and correctness."
---

# reclone-quality-security

Check [AGENTS.md](../../../AGENTS.md#validation-policy), the current working tree, HEAD and [the handoff](../../../DEVELOPMENT_HANDOFF.md#current-task) before acting. Follow the project input restrictions. Keep game bytes, private paths and sample hashes outside Git. Separate generated results from comparisons with permitted originals. Report the exact revision, commands run, results and remaining blockers. Preserve current work and obtain authorization for any commit, push or merge.

## Workflow

Inspect diff and affected callers. Check RAII, ownership, bounds, overflow, UB, races, error propagation, untrusted input budgets and portable builds. Add positive and negative tests; use sanitizers and fuzzing when available. Run existing CTest and Python suites; report failures and skipped checks. Do not weaken assertions to make CI green.

## Deliverable

State the scope, evidence, changes, verification results, limitations and next action.

For the standard local build/test sequence, run `python .agents/skills/reclone-quality-security/scripts/verify.py --root .` from the repository root when authorized. CMake may fetch dependencies.

## Versioned resource checks

Add multiple-row controls, shared string pointers, unsupported suffixes, truncated tables and nonzero count mismatches. Keep unknown data opaque. Test error handling without shipping private samples.

Use independent generated fixtures for every game. Restrict original controls to the games in AGENTS.md, keep them private and report aggregate outcomes. Verify localized edit ranges, successful reopen and no output on rejected operations.

Start with the [format registry](../../../docs/research/MASTER_FORMAT_REGISTRY.md) and [native coverage](../../../docs/research/NATIVE_IMPLEMENTATION_COVERAGE.md).
