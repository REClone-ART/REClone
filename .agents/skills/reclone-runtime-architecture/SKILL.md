---
name: reclone-runtime-architecture
description: "Design native C++20 engine subsystems, scene lifecycle, gameplay runtime and platform boundaries."
---

# reclone-runtime-architecture

Read applicable AGENTS.md, current git status, HEAD, DEVELOPMENT_HANDOFF.md and relevant repository documentation before acting. Current code and observed evidence override historical notes. Respect user scope; do not commit, push or merge unless authorized. Keep proprietary game inputs private. Report exact commands, results, unsupported cases and remaining blockers. Never claim a test passed unless executed.

## Workflow

Keep logical objects independent from game-specific serialized layouts; use explicit compatibility adapters. Define ownership, handles, lifetime, threading and dependency direction. Separate resource loading, scene graph, animation, physics, rendering and editor. Introduce abstractions only for demonstrated needs. Validate lifecycle, failure recovery and teardown.

## Deliverable

State the scope, evidence, changes, verification results, limitations and next action.
