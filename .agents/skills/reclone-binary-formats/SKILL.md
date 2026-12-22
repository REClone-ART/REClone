---
name: reclone-binary-formats
description: "Implement or review versioned binary readers, writers, and format compatibility."
---

# reclone-binary-formats

Read applicable AGENTS.md, current git status, HEAD, DEVELOPMENT_HANDOFF.md and relevant repository documentation before acting. Current code and observed evidence override historical notes. Respect user scope; do not commit, push or merge unless authorized. Keep proprietary game inputs private. Report exact commands, results, unsupported cases and remaining blockers. Never claim a test passed unless executed.

## Workflow

Build a per-version layout table with offsets, widths, alignment, pointer bases and unknowns. Validate magic, counts, checked arithmetic, ranges, overlaps, endian and string bounds before allocation. Preserve unknown bytes for roundtrip; refuse unsupported writes. Test truncated, malformed, overflow, empty and shared-pointer cases. For CHAIN.46 resolve collision/subcollision layout conflicts with original fixtures; do not guess.

## Deliverable

State the scope, evidence, changes, verification results, limitations and next action.
