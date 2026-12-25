---
name: reclone-binary-formats
description: "Implement or review versioned binary readers, writers, and format compatibility."
---

# reclone-binary-formats

Check [AGENTS.md](../../../AGENTS.md#validation-policy), the current working tree, HEAD and [the handoff](../../../DEVELOPMENT_HANDOFF.md#current-task) before acting. Follow the project input restrictions. Keep game bytes, private paths and sample hashes outside Git. Separate generated results from comparisons with permitted originals. Report the exact revision, commands run, results and remaining blockers. Preserve current work and obtain authorization for any commit, push or merge.

## Workflow

Build a per-version layout table with offsets, widths, alignment, pointer bases and unknowns. Validate magic, counts, checked arithmetic, ranges, overlaps, endian and string bounds before allocation. Preserve unknown bytes for roundtrip; refuse unsupported writes. Test truncated, malformed, overflow, empty and shared-pointer cases. For CHAIN.46 resolve collision/subcollision layout conflicts with permitted controls and generated fixtures. Keep conflicts open when the evidence is insufficient.

## Deliverable

State the scope, evidence, changes, verification results, limitations and next action.

## Versioned resource checks

Use explicit game and version-pair registries. Verify signatures, offsets, complete tables, arithmetic, alignment, limits and non-overlap before allocation. Reject ambiguity and unsupported layouts. Preserve raw bytes and unknown fields. Serialize to a private copy and reparse it before release. Distinguish inspection, payload, writing, lossless reopening, rendering and authoring. For fixed-width edits, check the selected span against all metadata, string and value ranges. Verify unchanged surrounding bytes and reopen before publication. A synthetic E4 regression cannot establish E3.

Start with the [format registry](../../../docs/research/MASTER_FORMAT_REGISTRY.md) and [native coverage](../../../docs/research/NATIVE_IMPLEMENTATION_COVERAGE.md).
