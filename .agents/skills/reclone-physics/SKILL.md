---
name: reclone-physics
description: "Develop CHAIN, CHAIN2, CLSP, JCNS, RCOL, MCOL, BVHM, GPUC and runtime physics."
---

# reclone-physics

Read applicable AGENTS.md, current git status, HEAD, DEVELOPMENT_HANDOFF.md and relevant repository documentation before acting. Current code and observed evidence override historical notes. Respect user scope; do not commit, push or merge unless authorized. Keep proprietary game inputs private. Report exact commands, results, unsupported cases and remaining blockers. Never claim a test passed unless executed.

## Workflow

Separate binary decoding, logical colliders, spatial queries and simulation. Verify units, transforms, collision masks, shape types, constraints and fixed-step integration. Use deterministic synthetic tests for penetration, resting contacts, limits and timestep sensitivity. Treat GPU strands and CPU chains as separate systems. Never label inspection as simulation compatibility.

## Deliverable

State the scope, evidence, changes, verification results, limitations and next action.
