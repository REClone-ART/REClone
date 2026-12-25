---
name: reclone-animation
description: "Develop MOT, MOTLIST, skeletal poses, animation graphs and joint constraints."
---

# reclone-animation

Check [AGENTS.md](../../../AGENTS.md#validation-policy), the current working tree, HEAD and [the handoff](../../../DEVELOPMENT_HANDOFF.md#current-task) before acting. Follow the project input restrictions. Keep game bytes, private paths and sample hashes outside Git. Separate generated results from comparisons with permitted originals. Report the exact revision, commands run, results and remaining blockers. Preserve current work and obtain authorization for any commit, push or merge.

## Workflow

Resolve skeleton identity and ambiguous hashes, bind/inverse bind transforms, coordinate conventions, quaternion interpolation, fractional frames and shared motions. Test bind pose, hierarchy, multipart alignment, root motion and missing tracks. Separate JCNS constraint evaluation from animation sampling and runtime application.

## Deliverable

State the scope, evidence, changes, verification results, limitations and next action.

## Versioned resource checks

Check MOT/MOTLIST version compatibility, local and shared skeletons, multipart bindings, ambiguous bone hashes and parent conflicts before composing poses. Retain unresolved mappings. Verify root motion and blending explicitly. Test JCNS ordering and pose targets against each supported skinning profile, including modern packed influences.

Start with the [format registry](../../../docs/research/MASTER_FORMAT_REGISTRY.md) and [native coverage](../../../docs/research/NATIVE_IMPLEMENTATION_COVERAGE.md).
