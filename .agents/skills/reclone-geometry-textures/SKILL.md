---
name: reclone-geometry-textures
description: "Develop MESH, TEX, MDF2, RTEX and static or skinned asset loading."
---

# reclone-geometry-textures

Read applicable AGENTS.md, current git status, HEAD, DEVELOPMENT_HANDOFF.md and relevant repository documentation before acting. Current code and observed evidence override historical notes. Respect user scope; do not commit, push or merge unless authorized. Keep proprietary game inputs private. Report exact commands, results, unsupported cases and remaining blockers. Never claim a test passed unless executed.

## Workflow

Build profile-specific layouts, validate vertex streams, indices, LODs, material slots, UVs, tangents, bone palettes and texture mip/array footprints. Compare base/streaming pairs and decoded digests. Test BC formats, color space and normal handedness. Keep unsupported channels explicit; do not infer shader semantics from texture names alone.

## Deliverable

State the scope, evidence, changes, verification results, limitations and next action.
