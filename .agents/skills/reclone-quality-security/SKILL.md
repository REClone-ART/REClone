---
name: reclone-quality-security
description: "Review C++20 code, test regressions, fuzz parsers, or investigate security and correctness."
---

# reclone-quality-security

Read applicable AGENTS.md, current git status, HEAD, DEVELOPMENT_HANDOFF.md and relevant repository documentation before acting. Current code and observed evidence override historical notes. Respect user scope; do not commit, push or merge unless authorized. Keep proprietary game inputs private. Report exact commands, results, unsupported cases and remaining blockers. Never claim a test passed unless executed.

## Workflow

Inspect diff and affected callers. Check RAII, ownership, bounds, overflow, UB, races, error propagation, untrusted input budgets and portable builds. Add positive and negative tests; use sanitizers and fuzzing when available. Run existing CTest and Python suites; report failures and skipped checks. Do not weaken assertions to make CI green.

## Deliverable

State the scope, evidence, changes, verification results, limitations and next action.

For the standard local build/test sequence, run `python .agents/skills/reclone-quality-security/scripts/verify.py --root .` from the repository root when authorized. CMake may fetch dependencies.
