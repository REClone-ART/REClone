# Development roadmap and release criteria

The milestones track verified capabilities. The [full checklist](#project-checklist) includes the broader backlog. A successful research experiment alone does not close an implementation item.

## Milestones

| Stage | Deliverable | Evidence required to finish |
| --- | --- | --- |
| 1. Research, architecture and metadata | Source audit, recorded evidence, regression suite, independently pinned catalogs, explicit inheritance | Reproduce the original strict gate. Load both catalogs with expected counts, diagnose unknowns, reject invalid parent graphs and keep inputs separate. [Validation](PHASE_1.md#validation) |
| 2A. Read-only structural inspection | [RE3 non-RT USER.2 envelope and bounded RSZ v16 trace](PHASE_2A.md) | Synthetic headers, shifted tables, malformed ranges and zero-length cases. Explain absolute and relative origins. No inference from path alone |
| 2B. Field observation | [RE3 game-rank scalar, array and reference observations](PHASE_2B.md) | Independent expected spans and values, negative controls and truncation checks. Resolve references separately. Unknown extents stop traversal |
| 2B.5. Local metadata | [Digest-based import and experimental REasy validation](PHASE_2B5.md) | Preserve the eight strict RE_RSZ pins and eight REasy baselines. Reproduce all 22 REasy inventories, record ambiguous and missing parents and verify candidate corrections separately |
| 2C. Safe serialization | [Unchanged export, isolated rank scalar patch and exact restoration](PHASE_2C.md) | Separate gates for each operation. Exact byte diff, independent reopen, inverse edit and original digest restoration. Reject unsupported cases |
| 3. Resources and archives | [Read-only RE3 STM and KPKA 4.0 mounts, USER table paths and verified extraction](PHASE_3.md) | Generated archive entries and trusted extraction comparisons, missing targets, duplicate names, collisions, overlays, decompression limits and cancellation |
| 3.5. Core support | [Bounded writes, shared RSZ v16 validation and repeated field diagnostics](PHASE_4A.md) | Validate both byte orders, preserve gap bytes and field positions, keep the existing USER export restrictions |
| 4A. Scene structures | [RE3 SCN.20 inspection](PHASE_4A.md) | Cross-check generated tables, empty scenes, shifted bases, UTF-16 paths, component slots, missing parents and cycles. [48 private scenes checked](../research/RE3_SCENE_EVIDENCE.md) |
| RE3 reference data | [Version hints, metadata lookup and patch comparison](RE3_REFERENCES.md) | Check five independent file digests, all 81 suffixes and both schema comparisons. Keep field corrections separate from decoding |
| 4A.25. Offline metadata | [Native lookups and packaged data](PHASE_4A25.md) | Verify all local identities, keep alternate schemas separate, reject ambiguous scene profiles and preserve ordered fields |
| 4A.5. Field decoding | Proposed metadata-driven RSZ field reader | Prove byte boundaries, alignment, typed references and unknown extents. Keep repeated labels independent and compare against a second implementation |
| 4B onward. Scenes and prefabs | SCN/PFB object graphs, nested/external UserData and dependency closure | Confirmed target and property IDs, repeated references, cycles, nullable cases and mixed external paths. Separate v8 and legacy v3 evidence |
| 5. Asset pipeline | Texture, mesh, skeleton and material inspection, later conversion and creation | Independent pixel, topology, index, weights, bind-pose and material checks. Report loss explicitly. New resources must reopen and resolve their dependencies |
| 6. Animation and rendering | Headless pose evaluation, preview scene and replaceable graphics backend | Track and frame tests, local/world transform controls, nonuniform scale, coordinate round trips, versioned reference images |
| 7. Independent runtime | Scene lifecycle, entities, animation, collision, optional simulation and scripting | Deterministic fixtures, resource lifecycle and isolation tests. No assumption of proprietary game logic |
| 8. Editor and modding | Inspection, selection, undo, staged export, package validation and restoration | Same results from CLI and editor. Reopen exported changes, verify dependency and installation manifests, remove package and restore original state on an identified build |

## First task after Phase 1

[Phase 2A](PHASE_2A.md) implements the structural portion of this plan. The selected USER.2 layout and observed RSZ version are reported separately alongside a raw hash, offsets, object indices, type IDs and CRCs. Items 1 and 2 below remain regression requirements. [Phase 2B](PHASE_2B.md) covers items 3 and 4 for one game-rank layout. The exact game build remains unknown. [Phase 2B.5](PHASE_2B5.md) expands metadata research while retaining the RE3 reader's original restrictions. [Phase 2C](PHASE_2C.md) verifies no-op preservation and one fixed-width change at a time. Variable-size rebuilds remain a separate milestone. Require independent examples with relocated spans, aliases, offsets, length fields, hashes, gaps and unknown regions before enabling them. [Phase 3](PHASE_3.md) implements read-only discovery and extraction on generated plain archives and extracted files. Shipping archives and other profiles need separate evidence. [Phase 4A](PHASE_4A.md) inspects synthetic scene structures and reports prefab references. The next step is a bounded RSZ field reader before logical scene reconstruction in 4B, prefab inspection in 4C, external dependency resolution in 4D and reversible scene editing in 4E. Item 5 remains a requirement for production prefab editing.

1. Independently construct a minimal USER envelope, one null record and a known root. Vary the outer base and instance table placement. Check the [observed constraints](../research/RSZ_BINARY_FORMAT.md) against both matched and ambiguous schema candidates.
2. Reject invalid magic, wrong version, misordered and oversized sections, unexpected reference indices, impossible counts, truncated rows and mixed revisions. Keep the file unchanged. Test a valid structural result with no remaining field bytes.
3. Specify an expected trace before adding the first decoder rule. Include absolute and relative positions, byte width, declared alignment, alignment origin, gap bytes, array length, raw value bits, expected reference and unresolved reason. Generate one changed observation at a time. Include deliberately swapped names and equal-width unrelated classes.
4. In a separate change, compare the trace to an independent reader and to an authorized private sample locally. A build identifier and a known field difference are needed before claiming support for a game patch. The existing private sample is useful for layout checks without establishing that patch.
5. Before extending the graph to production prefab editing, obtain a permitted build-identified PFB with a nonempty reference table, known destination and related scene or USER path. A local digest and redacted trace can keep the asset private.

## Compatibility rules for every milestone

Track game, build, platform, variant, outer format/version, inner layout, registry digest, patches and operation independently. A passing read test authorizes only the tested read claim. Treat viewing, decoding, unchanged export, targeted editing, rebuilding, creating, packaging and actual game behavior as separate results. Keep earlier pins, negative controls and unsupported inputs in regression tests. Record a precise failure and preserve the original bytes whenever the next step lacks evidence.

## Project checklist

### Phase 1 - Core Infrastructure

- [x] C++20 build infrastructure.
- [x] Cross-platform continuous integration.
- [x] BinaryReader implementation.
- [x] Binary bounds validation.
- [x] Automated regression tests.
- [x] Bounded BinaryWriter with both byte orders.
- [ ] Expanded diagnostics and logging.
- [ ] Shared format version handling.

### Phase 2 - RSZ Metadata and Serialization

- [x] RSZ document data model.
- [x] Standard RSZ structural reader.
- [x] Object and instance information tables.
- [x] Class and field metadata.
- [x] Schema registry.
- [x] JSON schema loader.
- [x] CLI schema inspector.
- [x] Unknown field diagnostics.
- [x] Metadata auditing.
- [x] Explicit schema profiles.
- [x] Profile-aware field type resolver.
- [x] Resolution statistics and diagnostics.
- [x] Multi-game schema manifest.
- [x] Cross-game metadata comparison.
- [x] Optimized large-schema loading.
- [x] Native C++ cross-game validation.
- [x] Complete token recognition for eight RE_RSZ schemas.
- [x] Separate REasy metadata ingestion and declared parent relationships.
- [x] Strict cross-game regression validation.
- [x] Offline schema discovery and separate experimental REasy validation.
- [x] RE3 game-rank scalar, array and typed reference observations.
- [ ] Binary field layout research for other profiles.
- [ ] Opaque Data semantic research.
- [ ] Primitive binary field decoding.
- [ ] Structured binary field decoding.
- [ ] String and array decoding.
- [ ] Enum representation verification.
- [ ] Object and resource reference decoding.
- [ ] UserData decoding.
- [ ] RSZ object deserialization.
- [ ] Logical object graph reconstruction.
- [x] Unchanged v16 preservation and reversible RE3 game-rank scalar edits.
- [ ] Variable-size RSZ serialization.
- [ ] Round-trip testing across additional layouts.

### Phase 3 - Resource and Archive Infrastructure

The [tested RE3 subset](PHASE_3.md) includes the following.

- [x] Plain KPKA 4.0 indexing and paged JSON reports.
- [x] Read-only STM mounts and single-file extraction to a new path.
- [x] ASCII path normalization, hash lookup and explicit overlay selection.
- [x] Resource hashes, SHA-256 and RE3 suffix hints.
- [x] Dependency tracking across the three USER.2 path tables.
- [x] Per-session bounded cache and cancellation.
- [x] Explicit RE3 non-RT profile and version dispatch.
- [ ] Independent checks on build-identified shipping archives.
- [ ] Additional game profiles and archive layouts.

### Phase 4 - Scene and Prefab Infrastructure

- [x] Read-only structural inspection of the selected RE3 USER.2 layout.
- [x] Read-only field traces for the RE3 game-rank subset.
- [x] New-file export and recovery for the same subset.
- [ ] General USER field decoding and resource loading.
- [ ] PFB resource loading.
- [x] RE3 SCN.20 structural inspection and direct parent checks.
- [x] Offline schema profiles, scene role and default hints, and RE3 name lookup.
- [ ] General SCN field decoding and additional scene profiles.
- [ ] Object construction.
- [ ] Component reconstruction.
- [ ] Resource reference resolution.
- [ ] Transform hierarchies.
- [ ] Scene graph representation.
- [ ] Scene and prefab serialization.

### Phase 5 - 3D Asset Pipeline

- [ ] MESH header and version handling.
- [ ] Vertex and index buffer processing.
- [ ] Normals and tangents.
- [ ] UV channels.
- [ ] Skin weights.
- [ ] Skeleton reconstruction.
- [ ] MDF2 material processing.
- [ ] TEX texture processing.
- [ ] Asset conversion.
- [ ] glTF interoperability.
- [ ] External engine integration.
- [ ] Basic 3D asset viewer.

### Phase 6 - Animation and Rendering

- [ ] MOT resource parsing.
- [ ] MOTLIST resource parsing.
- [ ] Animation track decoding.
- [ ] Skeletal animation.
- [ ] Animation playback.
- [ ] Animation blending.
- [ ] Animation events.
- [ ] Root motion.
- [ ] Retargeting.
- [ ] Graphics backend.
- [ ] Camera system.
- [ ] Material rendering.
- [ ] Lighting.
- [ ] Scene visualization.

### Phase 7 - Independent Runtime

- [ ] Entity-component architecture.
- [ ] Object lifecycle management.
- [ ] Runtime reflection.
- [ ] Lua integration.
- [ ] Event system.
- [ ] Physics integration.
- [ ] Collision systems.
- [ ] Character controllers.
- [ ] AI foundations.
- [ ] Navigation.
- [ ] Input management.
- [ ] Audio.
- [ ] Gameplay systems.

### Phase 8 - Development Environment

- [ ] Graphical editor.
- [ ] Resource browser.
- [ ] Scene hierarchy.
- [ ] Component inspector.
- [ ] Property editing.
- [ ] Animation preview.
- [ ] Material editor.
- [ ] Archive browser.
- [ ] Project management.
- [ ] Integrated asset conversion tools.
