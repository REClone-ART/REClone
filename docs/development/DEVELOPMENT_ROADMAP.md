# Development roadmap and release criteria

The milestones track verified capabilities. The [full checklist](#project-checklist) includes the broader backlog. A successful research experiment alone does not close an implementation item.

## Milestones

| Stage | Deliverable | Evidence required to finish |
| --- | --- | --- |
| Research, architecture and metadata | Source audit, recorded evidence, regression suite, independently pinned catalogs, explicit inheritance | Reproduce the original strict gate. Load both catalogs with expected counts, diagnose unknowns, reject invalid parent graphs and keep inputs separate. [Validation](VALIDATION.md#validation) |
| Read-only structural inspection | [RE3 non-RT USER.2 envelope and bounded RSZ v16 trace](RE3_USER.md) | Synthetic headers, shifted tables, malformed ranges and zero-length cases. Explain absolute and relative origins. No inference from path alone |
| Field observation | [RE3 game-rank scalar, array and reference observations](RE3_RANK_FIELDS.md) | Independent expected spans and values, negative controls and truncation checks. Resolve references separately. Unknown extents stop traversal |
| Local metadata | [Digest-based import and experimental REasy validation](METADATA_CATALOG.md) | Preserve the eight strict RE_RSZ pins and eight REasy baselines. Reproduce all 22 REasy inventories, record ambiguous and missing parents and verify candidate corrections separately |
| Safe serialization | [Unchanged export, isolated rank scalar patch and exact restoration](RE3_RANK_EXPORT.md) | Separate gates for each operation. Exact byte diff, independent reopen, inverse edit and original digest restoration. Reject unsupported cases |
| Resources and archives | [Read-only STM, x64 and KPKA 4.0 mounts, USER table paths and verified extraction](RESOURCE_MOUNTS.md) | Generated archive entries and trusted extraction comparisons, missing targets, duplicate names, collisions, overlays, decompression limits and cancellation |
| Core support | [Bounded writes, shared RSZ v16 validation and repeated field diagnostics](RE3_SCENES.md) | Validate both byte orders, preserve gap bytes and field positions, keep the existing USER export restrictions |
| Scene structures | [RE3 SCN.20 inspection](RE3_SCENES.md) | Cross-check generated tables, empty scenes, shifted bases, UTF-16 paths, component slots, missing parents and cycles. [48 private scenes checked](../research/RE3_SCENE_EVIDENCE.md) |
| RE3 reference data | [Version hints, metadata lookup and patch comparison](RE3_REFERENCES.md) | Check five independent file digests, all 81 suffixes and both schema comparisons. Keep field corrections separate from decoding |
| Offline metadata | [Native lookups and packaged data](OFFLINE_METADATA.md) | Verify all local identities, keep alternate schemas separate, reject ambiguous scene profiles and preserve ordered fields |
| Field decoding | [RE3 SCN.20 field values and byte offsets](RE3_SCENE_FIELDS.md) | Prove byte boundaries, alignment, typed references and unknown extents. Keep repeated labels independent and compare against a second implementation |
| Scenes and prefabs | SCN/PFB object graphs, nested/external UserData and dependency closure | Confirmed target and property IDs, repeated references, cycles, nullable cases and mixed external paths. Separate v8 and legacy v3 evidence |
| Asset pipeline | Texture, mesh, skeleton and material inspection, later conversion and creation | Independent pixel, topology, index, weights, bind-pose and material checks. Report loss explicitly. New resources must reopen and resolve their dependencies |
| Animation and rendering | Headless pose evaluation, preview scene and replaceable graphics backend | Track and frame tests, local/world transform controls, nonuniform scale, coordinate round trips, versioned reference images |
| Independent runtime | Scene lifecycle, entities, animation, collision, optional simulation and scripting | Deterministic fixtures, resource lifecycle and isolation tests. No assumption of proprietary game logic |
| Editor and modding | Inspection, selection, undo, staged export, package validation and restoration | Same results from CLI and editor. Reopen exported changes, verify dependency and installation manifests, remove package and restore original state on an identified build |

## Binary validation criteria

The [USER reader](RE3_USER.md), [rank field reader](RE3_RANK_FIELDS.md), [exporter](RE3_RANK_EXPORT.md) and [scene inspector](RE3_SCENES.md) share the following evidence requirements. Recheck them when adding a layout or operation. The exact retail build of the private samples remains unknown.

1. Independently construct a minimal USER envelope, one null record and a known root. Vary the outer base and instance table placement. Check the [observed constraints](../research/RSZ_BINARY_FORMAT.md) against both matched and ambiguous schema candidates.
2. Reject invalid magic, wrong version, misordered and oversized sections, unexpected reference indices, impossible counts, truncated rows and mixed revisions. Keep the file unchanged. Test a valid structural result with no remaining field bytes.
3. Specify an expected trace before adding the first decoder rule. Include absolute and relative positions, byte width, declared alignment, alignment origin, gap bytes, array length, raw value bits, expected reference and unresolved reason. Generate one changed observation at a time. Include deliberately swapped names and equal-width unrelated classes.
4. In a separate change, compare the trace to an independent reader and to an authorized private sample locally. A build identifier and a known field difference are needed before claiming support for a game patch. The existing private sample is useful for layout checks without establishing that patch.
5. Before extending the graph to production prefab editing, obtain a permitted build-identified PFB with a nonempty reference table, known destination and related scene or USER path. A local digest and redacted trace can keep the asset private.

## Compatibility rules for every milestone

Track game, build, platform, variant, outer format/version, inner layout, registry digest, patches and operation independently. A passing read test authorizes only the tested read claim. Treat viewing, decoding, unchanged export, targeted editing, rebuilding, creating, packaging and actual game behavior as separate results. Keep earlier pins, negative controls and unsupported inputs in regression tests. Record a precise failure and preserve the original bytes whenever the next step lacks evidence.

## Project checklist

### Core Infrastructure

- [x] C++20 build infrastructure.
- [x] Cross-platform continuous integration.
- [x] BinaryReader implementation.
- [x] Binary bounds validation.
- [x] Automated regression tests.
- [x] Bounded BinaryWriter with both byte orders.
- [ ] Expanded diagnostics and logging.
- [ ] Shared format version handling.

### RSZ Metadata and Serialization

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

### Resource and Archive Infrastructure

The [tested RE3 subset](RESOURCE_MOUNTS.md) includes the following.

- [x] Plain KPKA 4.0 indexing and paged JSON reports.
- [x] Read-only STM and x64 mounts and single-file extraction to a new path.
- [x] ASCII path normalization, hash lookup and explicit overlay selection.
- [x] Resource hashes, SHA-256 and RE3 suffix hints.
- [x] Dependency tracking across the three USER.2 path tables.
- [x] Per-session bounded cache and cancellation.
- [x] Explicit RE3 non-RT profile and version dispatch.
- [ ] Independent checks on build-identified shipping archives.
- [x] [Compare filename versions and inspect reference metadata across 18 game profiles](FORMAT_PROFILES.md).
- [ ] Additional game-specific binary readers and archive layouts.

### Scene and Prefab Infrastructure

- [x] Read-only structural inspection of the selected RE3 USER.2 layout.
- [x] Read-only field traces for the RE3 game-rank subset.
- [x] New-file export and recovery for the same subset.
- [ ] General USER field decoding and resource loading.
- [ ] PFB resource loading.
- [x] RE3 SCN.20 structural inspection and direct parent checks.
- [x] Offline schema profiles, scene role and default hints, and RE3 name lookup.
- [x] Ordered RE3 non-RT scene fields, array elements and typed references in generated scenes.
- [ ] Verify field values on scenes from an identified RE3 build.
- [ ] General SCN field decoding and additional scene profiles.
- [ ] Object construction.
- [ ] Component reconstruction.
- [ ] Resource reference resolution.
- [ ] Transform hierarchies.
- [x] RE3 non-RT scene graph with component ownership, instance links, camera data and ordinary transform composition.
- [ ] Joint-bound and absolute-scale world transforms.
- [ ] Scene and prefab serialization.

### 3D Asset Pipeline

- [x] [Legacy MESH, TEX and MDF2 header checks](ASSET_TABLES.md#legacy-render-assets).
- [x] [RE2 and RE3 static model subsets](RE2_STATIC_MODELS.md) with positions, local indices and name-based MDF2 bindings.
- [x] [Shared LOD ranges for the supported RE2 and RE3 skinned meshes](LEGACY_SKINNING.md).
- [x] [Single-LOD RE3 RT skeletal meshes and MDF2.21 material assignment](RE3_RT_MODELS.md).
- [ ] Additional MESH versions and auxiliary sections.
- [ ] Vertex and index buffer processing.
- [x] [Static RE2 and RE3 normals, tangents, handedness and one or two UV sets](RE2_STATIC_MODELS.md#vertex-attributes).
- [ ] Confirm tangent-space orientation and UV sampling against rendered material references.
- [x] [Legacy eight-lane skin weights, skeleton reconstruction and CPU position skinning](LEGACY_SKINNING.md).
- [x] [Legacy motion, constraint, effect and master material directories](LEGACY_DIRECTORIES.md).
- [x] [RE3 RT MMTR.2109101635 program, shader payload and resource directories](RE3_RT_MODELS.md#inspect-a-master-material).
- [ ] Resolve RT material references into loaded resources and evaluate shader inputs.
- [x] [Legacy RE2 and RE3 2D texture decoding and streaming mip validation](RE2_TEXTURES.md).
- [x] [Legacy TEX preservation, RGBA8 creation, floating-point, cube and volume planes](RE2_TEXTURES.md).
- [x] [TEX.34 tight BC1, BC5 and BC7 arrays and explicit companion comparisons](RE2_TEXTURES.md#tex34-arrays-and-companions).
- [ ] Additional TEX versions, compressed pages and block compression encoders.
- [ ] Asset conversion.
- [ ] glTF interoperability.
- [ ] External engine integration.
- [ ] Basic 3D asset viewer.

### Animation and Rendering

- [x] [MOT.78 and MOTLIST.99 joint sampling](MOT78.md).
- [ ] Disputed vector layouts and further motion versions.
- [x] [Standalone RE3 pose evaluation and explicit RE2 multipart binding](CHARACTER_POSES.md).
- [x] [RE3 RT MOT.492 sampling, same-list MOTLIST.524 skeletons and explicit multipart poses](RE3_RT_MODELS.md#sample-a-list-slot-and-pose-parts).
- [ ] Base-list inheritance and further rig variants.
- [ ] Animated tangent frames.
- [ ] Animation playback.
- [ ] Animation blending.
- [ ] Animation events.
- [ ] Root motion.
- [ ] Retargeting.
- [x] [Headless CPU backend for static RE2 models](SOFTWARE_RENDERER.md).
- [ ] Interactive graphics backend.
- [ ] Camera system.
- [ ] Additional material shaders and scene lighting.
- [ ] Scene visualization.

### Independent Runtime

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

### Development Environment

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
