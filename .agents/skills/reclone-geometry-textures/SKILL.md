---
name: reclone-geometry-textures
description: "Develop MESH, TEX, MDF2, RTEX and static or skinned asset loading."
---

# reclone-geometry-textures

Check [AGENTS.md](../../../AGENTS.md#validation-policy), the current working tree, HEAD and [the handoff](../../../DEVELOPMENT_HANDOFF.md#current-task) before acting. Follow the project input restrictions. Keep game bytes, private paths and sample hashes outside Git. Separate generated results from comparisons with permitted originals. Report the exact revision, commands run, results and remaining blockers. Preserve current work and obtain authorization for any commit, push or merge.

## Workflow

Build profile-specific layouts, validate vertex streams, indices, LODs, material slots, UVs, tangents, bone palettes and texture mip/array footprints. Compare base/streaming pairs and decoded digests. Test BC formats, color space and normal handedness. Keep unsupported channels explicit; do not infer shader semantics from texture names alone.

## Deliverable

State the scope, evidence, changes, verification results, limitations and next action.

## Versioned resource checks

Prioritize the 37 MESH, 20 MDF2 and 27 TEX candidates across games. Check exact version pairs and original file gates. Separate ordinary MESH, MPLY meshlets and streaming, including 6/8/12 influences. Preserve MDF2 flags, GPBF records, shader LOD redirects and game-specific shading values. Distinguish legacy, inline and stored TEX, per-mip GDeflate, DDS/DXGI, ASTC, swizzles and overlapping resident data. Check texture channels against the selected game. Inspect native coverage before extending a reader.

For MDF2, resolve the exact material, property and component before editing. Reject aliased values. Check read, no-op copy, bounded edit and new-file creation independently. Apply the original input policy in AGENTS.md. For ambiguous TEX storage require an explicit choice and test the wrong choice. Verify encoded rows and preserved pitch padding separately.

For overlapping TEX chains, validate both complete directories, including unmatched leading and trailing levels. Check the count difference and logical dimensions separately. Equal counts can still leave one unmatched level at each end. Record the shared indices explicitly and exclude unmatched levels from difference totals. Check encoded blocks and decoded pixels independently, including partial edge blocks and different encodings of identical pixels. Keep diagnostic results separate from strict verification and runtime selection. Resolve type bits against the selected game profile.

Start with the [format registry](../../../docs/research/MASTER_FORMAT_REGISTRY.md) and [native coverage](../../../docs/research/NATIVE_IMPLEMENTATION_COVERAGE.md).
