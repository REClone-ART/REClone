# REClone architecture

REClone is a C++20 game engine in development. Its resource readers and scene model form a shared foundation for the runtime, editor and command-line tools. The inspector reports where each value came from and which assumptions support its interpretation.

## Current implementation

`reclone_core` builds the binary reader, RE3 USER.2 envelope reader, structural RSZ reader, schema registry, loader and field-type resolver. The JSON dependency is private. The `reclone` CLI inspects schemas and [standalone RE3 USER.2 structures](../development/RE3_USER.md). It uses the platform SHA-256 provider to identify inputs. Standard-library Python commands acquire, verify, compare and test metadata. Native tests run without any dumps. The CLI can be omitted. Runtime and editor CMake options reserve future work. [The export workflow](../development/RE3_RANK_EXPORT.md) links the preservation path of `RszWriter` and adds one explicit USER export command.

The two import paths remain separately usable. `SchemaLoader` builds a registry and diagnostics from JSON. `RszReader` reads a bounded RSZ block and preserves sections. The optional catalog check compares instance IDs and CRCs against one verified registry at a time. Structural mode leaves the payload opaque.

[The rank reader](../development/RE3_RANK_FIELDS.md) adds one explicit join between these paths. The CLI authenticates the REasy RE3 non-RT schema and passes the resulting registry and validated USER document to `user::observe_rank_fields`. The core first checks the supported type/CRC pairs, then walks the field stream and finally checks typed references. It returns an owned trace only after all checks pass. The CLI derives absolute offsets and gap bytes from the original document. The [decoder prerequisites](../research/RSZ_BINARY_FORMAT.md#before-implementing-a-decoder) still apply to every additional layout.

[Resource mounting](../development/RESOURCE_MOUNTS.md) adds `resource::Catalog`, a single-threaded read-only session over explicitly ordered STM and plain KPKA 4.0 mounts. Archive handles stay open for the session. Each entry has a mount and stable session index. A candidate list retains ambiguous hashes. Only an unambiguous selection reaches the CLI reader. Reads return immutable buffers with shared ownership, subject to input, output and cache budgets. `trace_user_dependencies` follows table paths separately from field decoding and reports graph cycles, unresolved edges and repeated references. Extracted bytes go through the same new-file publication helper as USER exports.

[The binary writer and scene reader](../development/RE3_SCENES.md) add a bounded, caller-owned `BinaryWriter` and an explicit `read_re3_v16` entry shared by the USER and SCN envelopes. The rank export command gives the writer only a proven scalar span. The scene reader retains the original prefix and complete inner span. It indexes game objects and folders by object-table slot, verifies component runs and parent chains, and records external path spellings without following them. Both CLI paths share the authenticated four-snapshot catalog comparison. Repeated field names retain separate ordinals.

[Scene field inspection](../development/RE3_SCENE_FIELDS.md) passes the authenticated non-RT registry and the original SCN document to `scene::decode_re3_fields`. The core returns an ordered trace or a field diagnostic. The CLI uses the retained payload to show exact bytes and alignment gaps. External UserData rows identify targets without opening other files. The structural reader and field decoder remain usable independently of the CLI.

## Component contracts

The remaining interfaces describe the target design. Introduce a module only when its first behavior has a fixture and a consumer.

| Layer | Owns and produces | Depends on | Boundary |
| --- | --- | --- | --- |
| Core | Immutable byte ownership, checked spans, offsets, byte order, limits, diagnostics | C++ standard library | No game, editor or renderer assumptions |
| Metadata | Pinned identity, ordered source records, parent graph, declared field tokens, separate candidate interpretations | Core, private JSON adapter, provenance reports | One registry per input. No silent type substitution or field expansion |
| Format selection | Game, build, platform, variant, container version, RSZ layout and decoder rule set | Metadata identities and bounded header evidence | Return all viable candidates and explain ambiguity. Require explicit selection where needed |
| Archive and filesystem | Read-only mounts, catalog entries, bounded decompression and stable source handles | Core and archive-specific codecs | Retain path spelling, hash, mount and collision candidates. Never silently choose between conflicting files |
| Container readers | USR, PFB and SCN envelopes, section ownership, path tables, embedded block ranges | Core and version-specific layout rules | Give the inner reader an exact span and coordinate origin. Keep container tables separate |
| RSZ structural reader | Header, root indices, instance records, raw regions and UserData table extents | Core | Independent of field semantics |
| Field decoder | Ordered value observations, raw spans, array counts, gaps, uncertain regions, consumed lengths | Structural result, explicit validated registry, verified layout rules | Stop at the last trusted boundary. No archive access or automatic object creation |
| Object graph | Instance identities, roots, typed and unresolved edges, aliasing, nulls and external references | Field observations and registry | Preserve order and occurrence. Avoid recursive resource loading while decoding |
| Dependency resolver | Candidate resource locations and edges with source, target, reason and state | Graphs, outer tables, read-only mounts and build-specific catalogs | Represent missing, conflicting, cyclic and deferred references explicitly |
| Asset adapters | Independent mesh, skeleton, material, texture, animation, audio and collision representations | Validated resources and versioned converters | Preserve original bytes and record conversion loss, units, axes and handedness |
| Scene, preview and runtime | Scene composition, animation, renderer, simulation, scripting and backend handles | Validated graph and asset views | Runtime objects and GPU buffers are replaceable projections. No writes from preview state |
| Editing and persistence | Typed commands, transaction log, undo, restricted patches and eventually versioned rebuilding | Original bytes, validation rules and explicit changes | Write staging copies only. Every write capability has its own tests |
| Tools and packaging | CLI, GUI, extension APIs, import/export, dependency manifest and removable mod packages | Library services | No duplicated parser logic. Packaging consumes validated staged output |

## Identity and lifetime

1. **Input identity** includes a content digest, immutable owner, origin and subrange. A borrowed span never outlives the owner. Every offset records its base, unit and checked range. Enforce file, decompressed-size, count, string, nesting and total allocation budgets before allocating.
2. **Metadata identity** includes repository, revision, path, digest, representation, game variant, correction policy and any patch identities. Keep the game executable build separate. Invalidate derived caches when any input changes. The current CLI knows the selected grammar and policy. Provenance is verified by the external tools.
3. **Serialized identity** uses a document identity and instance index. Retain the null record and root ordering when present. Identify fields by instance, declaring type where known, ordinal and array index. A string label can change. Equal values do not imply shared identity.
4. **Graph identity** includes the source occurrence and edge role. Resolve inner references only after all instances are known. Compare exact and declared ancestor matches, keep missing metadata distinct from a missing target, and defer runtime interface compatibility. Keep outer property records even when the inner traversal cannot map them.
5. **Preview identity** links a transient object to one or more source occurrences. Store conversion information outside the source document. Preserve serialized transforms when a renderer decomposes matrices differently.

## Read and write policy

Begin with a read-only mount. Check envelope bounds before slicing, then validate the RSZ layout, schema identities and CRCs. Decode only fields covered by the selected rule set. Each result carries its source range, interpretation evidence and diagnostics. Preserve the last trusted cursor. A type of known extent but unknown meaning can remain opaque. An uncertain extent blocks traversal past that value.

Load dependencies in a second pass with explicit visited and in-progress sets, budgets and cancellation. Report candidate matches and collisions. Keep the original raw path alongside a normalized lookup key. Never infer that empty outer tables imply no inner references. Build and validate an export dependency closure before writing any package.

The current write path accepts an unchanged copy or one equal-width rank scalar change. The CLI authenticates the source and schema. `RszWriter` checks that the logical v16 document agrees with the preserved span. `prepare_rank_export` reconstructs the original USER, derives the target span from a validated observation, checks the old bits, reopens the candidate and proves whole-file equality after an inverse edit. The CLI rereads the staged file and checks the source again before publishing a new hard link. The original, edited copy and restored copy have separate paths. Independent readers check this implementation in tests.

Variable-size changes require a separate rebuild plan covering all affected lengths, table positions, offsets, hashes, aliases and unrecognized regions. Disable output if relocation safety is unknown. A no-op export must retain the original layout. Publish only validated staging files, retaining the original and a recovery plan.

## Diagnostics and versioning

Every future diagnostic should identify operation, severity, code, input digest, build, selected schema, version, section, offset base, instance and field when known. Distinguish invalid input, unsupported layout, ambiguous interpretation, missing dependency and an unsupported write. Preserve partial read-only information separately from success. Return no partial registry on a failed load.

Use append-only format and rule identifiers with explicit scope. A token spelling change is a metadata change until binary evidence establishes more. Keep CLI compatibility for the existing validation scripts while adding a versioned machine-readable report in a later milestone. Introduce backend, plugin or scripting dependencies through narrow interfaces after testing the corresponding headless operation.
