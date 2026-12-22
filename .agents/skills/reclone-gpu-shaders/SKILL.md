---
name: reclone-gpu-shaders
description: "Develop native GPU rendering, MMTR/SDF, DXBC/DXIL reflection and shader binding."
---

# reclone-gpu-shaders

Read applicable AGENTS.md, current git status, HEAD, DEVELOPMENT_HANDOFF.md and relevant repository documentation before acting. Current code and observed evidence override historical notes. Respect user scope; do not commit, push or merge unless authorized. Keep proprietary game inputs private. Report exact commands, results, unsupported cases and remaining blockers. Never claim a test passed unless executed.

## Workflow

Separate parsing, reflection, resource contracts, pipeline creation and execution. Validate register class/space/count, stage visibility, constant buffer layouts, descriptor lifetime, barriers, fences, upload alignment and resource states. Prefer D3D12 as initial backend with portable contracts; keep CPU reference. Test hardware and WARP where available; report unsupported shaders and platform limitations. Never claim original shader execution from a preview alone.

## Deliverable

State the scope, evidence, changes, verification results, limitations and next action.
