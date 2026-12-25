---
name: reclone-software-rendering
description: "Validate or improve the CPU reference renderer and static model previews."
---

# reclone-software-rendering

Check [AGENTS.md](../../../AGENTS.md#validation-policy), the current working tree, HEAD and [the handoff](../../../DEVELOPMENT_HANDOFF.md#current-task) before acting. Follow the project input restrictions. Keep game bytes, private paths and sample hashes outside Git. Separate generated results from comparisons with permitted originals. Report the exact revision, commands run, results and remaining blockers. Preserve current work and obtain authorization for any commit, push or merge.

## Workflow

Preserve RE2 CLI typewriter baseline and distinguish RE3 standalone dot-sight experiment from CLI support. Verify geometry coverage, UV sampling, linear/sRGB, normal mapping, roughness, metallic, shadows and alpha independently. Use synthetic fixtures and pixel/digest comparisons with documented tolerances. Record the revision and commands. Keep sample hashes in the private validation record. Do not equate approximate shading with original game output.

## Deliverable

State the scope, evidence, changes, verification results, limitations and next action.

## Versioned resource checks

Keep the CPU preview as a comparison target. Verify normal and tangent handling under an animated transform and test sRGB independently of shader execution.

Start with the [format registry](../../../docs/research/MASTER_FORMAT_REGISTRY.md) and [native coverage](../../../docs/research/NATIVE_IMPLEMENTATION_COVERAGE.md).
