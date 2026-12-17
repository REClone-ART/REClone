# Development roadmap and release criteria

This roadmap refines the [README milestones](../../README.md#roadmap). Phase 1 here is the verified baseline for subsequent work. The README's long-term core backlog includes a general writer, logging and shared version handling that remain open. Research ahead of a milestone does not grant that capability.

## Milestones

| Stage | Deliverable | Evidence required to finish |
| --- | --- | --- |
| 1. Research, architecture and metadata | Source audit, recorded evidence, regression suite, independently pinned catalogs, explicit inheritance | Reproduce the original strict gate. Load both catalogs with expected counts, diagnose unknowns, reject invalid parent graphs and keep inputs separate. [Validation](PHASE_1.md#validation) |
| 2A. Read-only structural inspection | [RE3 non-RT USER.2 envelope and bounded RSZ v16 trace](PHASE_2A.md) | Synthetic headers, shifted tables, malformed ranges and zero-length cases. Explain absolute and relative origins. No inference from path alone |
| 2B. Field observation | [RE3 game-rank scalar, array and reference observations](PHASE_2B.md) | Independent expected spans and values, negative controls and truncation checks. Resolve references separately. Unknown extents stop traversal |
| 2B.5. Local metadata | [Digest-based import and experimental REasy validation](PHASE_2B5.md) | Preserve the eight strict RE_RSZ pins and eight REasy baselines. Reproduce all 22 REasy inventories, record ambiguous and missing parents and verify candidate corrections separately |
| 2C. Safe serialization | [Unchanged export, isolated rank scalar patch and exact restoration](PHASE_2C.md) | Separate gates for each operation. Exact byte diff, independent reopen, inverse edit and original digest restoration. Reject unsupported cases |
| 3. Resources and archives | [Read-only RE3 STM and KPKA 4.0 mounts, USER table paths and verified extraction](PHASE_3.md) | Generated archive entries and trusted extraction comparisons, missing targets, duplicate names, collisions, overlays, decompression limits and cancellation |
| 4. Scenes and prefabs | SCN/PFB object graphs, nested/external UserData and dependency closure | Confirmed target and property IDs, repeated references, cycles, nullable cases and mixed external paths. Separate v8 and legacy v3 evidence |
| 5. Asset pipeline | Texture, mesh, skeleton and material inspection, later conversion and creation | Independent pixel, topology, index, weights, bind-pose and material checks. Report loss explicitly. New resources must reopen and resolve their dependencies |
| 6. Animation and rendering | Headless pose evaluation, preview scene and replaceable graphics backend | Track and frame tests, local/world transform controls, nonuniform scale, coordinate round trips, versioned reference images |
| 7. Independent runtime | Scene lifecycle, entities, animation, collision, optional simulation and scripting | Deterministic fixtures, resource lifecycle and isolation tests. No assumption of proprietary game logic |
| 8. Editor and modding | Inspection, selection, undo, staged export, package validation and restoration | Same results from CLI and editor. Reopen exported changes, verify dependency and installation manifests, remove package and restore original state on an identified build |

## First task after Phase 1

[Phase 2A](PHASE_2A.md) implements the structural portion of this plan. The selected USER.2 layout and observed RSZ version are reported separately alongside a raw hash, offsets, object indices, type IDs and CRCs. Items 1 and 2 below remain regression requirements. [Phase 2B](PHASE_2B.md) covers items 3 and 4 for one game-rank layout. The exact game build remains unknown. [Phase 2B.5](PHASE_2B5.md) expands metadata research while retaining the RE3 reader's original restrictions. [Phase 2C](PHASE_2C.md) verifies no-op preservation and one fixed-width change at a time. Variable-size rebuilds remain a separate milestone. Require independent examples with relocated spans, aliases, offsets, length fields, hashes, gaps and unknown regions before enabling them. [Phase 3](PHASE_3.md) implements read-only discovery and extraction on generated plain archives and extracted files. Shipping archives and other profiles need separate evidence. Phase 4 can begin with bounded synthetic scene and prefab structures. Item 5 remains a requirement for production prefab editing.

1. Independently construct a minimal USER envelope, one null record and a known root. Vary the outer base and instance table placement. Check the [observed constraints](../research/RSZ_BINARY_FORMAT.md) against both matched and ambiguous schema candidates.
2. Reject invalid magic, wrong version, misordered and oversized sections, unexpected reference indices, impossible counts, truncated rows and mixed revisions. Keep the file unchanged. Test a valid structural result with no remaining field bytes.
3. Specify an expected trace before adding the first decoder rule. Include absolute and relative positions, byte width, declared alignment, alignment origin, gap bytes, array length, raw value bits, expected reference and unresolved reason. Generate one changed observation at a time. Include deliberately swapped names and equal-width unrelated classes.
4. In a separate change, compare the trace to an independent reader and to an authorized private sample locally. A build identifier and a known field difference are needed before claiming support for a game patch. The existing private sample is useful for layout checks without establishing that patch.
5. Before extending the graph to production prefab editing, obtain a permitted build-identified PFB with a nonempty reference table, known destination and related scene or USER path. A local digest and redacted trace can keep the asset private.

## Compatibility rules for every milestone

Track game, build, platform, variant, outer format/version, inner layout, registry digest, patches and operation independently. A passing read test authorizes only the tested read claim. Treat viewing, decoding, unchanged export, targeted editing, rebuilding, creating, packaging and actual game behavior as separate results. Keep earlier pins, negative controls and unsupported inputs in regression tests. Record a precise failure and preserve the original bytes whenever the next step lacks evidence.
