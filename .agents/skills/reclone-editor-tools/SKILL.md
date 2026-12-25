---
name: reclone-editor-tools
description: "Develop desktop editor, inspectors, scene editing and asset authoring workflows."
---

# reclone-editor-tools

Check [AGENTS.md](../../../AGENTS.md#validation-policy), the current working tree, HEAD and [the handoff](../../../DEVELOPMENT_HANDOFF.md#current-task) before acting. Follow the project input restrictions. Keep game bytes, private paths and sample hashes outside Git. Separate generated results from comparisons with permitted originals. Report the exact revision, commands run, results and remaining blockers. Preserve current work and obtain authorization for any commit, push or merge.

## Workflow

Use engine APIs rather than duplicating codecs. Separate document state, selection, commands, undo/redo and rendering. Validate edits, preserve unknown fields, stage writes and verify reopened output. Start read-only for unverified formats. Test headless command logic and UI integration independently.

## Deliverable

State the scope, evidence, changes, verification results, limitations and next action.

## Versioned resource checks

Expose source game and suffix alongside file-internal version. If global and local DD2 tables disagree, require explicit build evidence before editing or conversion.

Start with the [format registry](../../../docs/research/MASTER_FORMAT_REGISTRY.md) and [native coverage](../../../docs/research/NATIVE_IMPLEMENTATION_COVERAGE.md).
