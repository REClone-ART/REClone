---
name: reclone-gpu-shaders
description: "Develop native GPU rendering, MMTR/SDF, DXBC/DXIL reflection and shader binding."
---

# reclone-gpu-shaders

Check [AGENTS.md](../../../AGENTS.md#validation-policy), the current working tree, HEAD and [the handoff](../../../DEVELOPMENT_HANDOFF.md#current-task) before acting. Follow the project input restrictions. Keep game bytes, private paths and sample hashes outside Git. Separate generated results from comparisons with permitted originals. Report the exact revision, commands run, results and remaining blockers. Preserve current work and obtain authorization for any commit, push or merge.

## Workflow

Separate parsing, reflection, resource contracts, pipeline creation and execution. Validate register class/space/count, stage visibility, constant buffer layouts, descriptor lifetime, barriers, fences, upload alignment and resource states. Prefer D3D12 as initial backend with portable contracts; keep CPU reference. Test hardware and WARP where available; report unsupported shaders and platform limitations. Never claim original shader execution from a preview alone.

## Deliverable

State the scope, evidence, changes, verification results, limitations and next action.

## Versioned resource checks

Select MMTR and SDF per game, target count and row stride. Inspect DXBC, DXIL, SPIR-V and DXR separately. Map reflection, descriptor layouts, bindless references, material properties, shading enums and texture semantics to explicit binding contracts. Separate CPU preview, payload inspection, GPU execution and reference-frame comparison.

Start with the [format registry](../../../docs/research/MASTER_FORMAT_REGISTRY.md) and [native coverage](../../../docs/research/NATIVE_IMPLEMENTATION_COVERAGE.md).
