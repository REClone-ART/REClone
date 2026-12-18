# REClone research record

REClone aims to inspect, edit and eventually create resources for explicitly tested game builds, with a separate path toward an independent runtime. The starting point is repeatable inspection. An upstream tool's feature list is a set of research leads. Only tested REClone capabilities belong in the support matrix.

## Evidence policy

- **Reproduced in the baseline.** The [starting tree audit](../development/BASELINE_AUDIT.md), [two metadata catalogs](METADATA_VALIDATION.md), native structural regressions, CLI and Python checks can be repeated from the project. The [validation guide](../development/VALIDATION.md) gives commands. A separate local experiment also reproduced a private sample trace.
- **Earlier experiment.** The observations below consolidate recovered logs, external tool revisions and research notes. They retain the conditions and failures that affect design. The scratch programs and private inputs are outside this repository. Historical counts are not automated release criteria.
- **Proposed.** The [architecture](../architecture/ENGINE_ARCHITECTURE.md) and [roadmap](../development/DEVELOPMENT_ROADMAP.md) describe intended components, experiments and completion criteria. Absent evidence stays unknown.

The available conversation exports helped recover the original priorities and browser-based workflow. Saved web pages can omit earlier messages. Treat a remembered claim as a lead until source code, a pinned input or a recorded experiment supports it. Keep private conversations, game assets, extracted archives and local paths out of commits.

## Primary sources and their limits

| Source | Use in REClone |
| --- | --- |
| [Capcom integrated report, 2025](https://www.capcom.co.jp/ir/english/data/oar/2025/re-engine.html) | First-party context for an in-house, cross-platform engine and production tooling. No binary layout specification follows from the report. |
| [RE:Dox, 98fc006](https://github.com/CAPCOM-TD-OSS/REDox/tree/98fc0062bed242c9a9adfa883e485c4fdf60d1f0) | Capcom's .NET structured-data component for REX. Earlier probes compared JSON projections. Duplicate-key controls yielded different first and last values across access paths. Reject duplicates before conversion. This project supplies no RSZ decoder evidence. |
| [RE_RSZ, 56f45a8](https://github.com/alphazolam/RE_RSZ/tree/56f45a82001a05d6fc9f6c2dc2b97f00a64acf6e) and [REasy, 51336e7](https://github.com/seifhassine/REasy/tree/51336e71740970d350af1a2827ce82d8bdfaf2da) | Versioned class definitions, binary templates and independent reader behavior. Distinguish original JSON, full versus stripped input, name patches and effective runtime registries. |
| [REasy RSZ implementation](https://github.com/seifhassine/REasy/blob/51336e71740970d350af1a2827ce82d8bdfaf2da/file_handlers/rsz/rsz_file.py) and [RE-Engine-Lib, b207aeb](https://github.com/kagenocookie/RE-Engine-Lib/tree/b207aebb3fd29b5c39096ca69ff5691bc8bdd2f9/REE-Lib/RszFile) | Compare container offsets, record layouts, alignment, references and rebuilding. Different implementations can share a wrong schema. Record the input variant and applied corrections in every comparison. |
| [REE-Lib-Resources, 3f14ace](https://github.com/kagenocookie/REE-Lib-Resources/tree/3f14ace91dff014b3767f124e5c67212e35c02e1/re3) | Treat extension maps, enum caches, correction patches and prefab property IDs as separately versioned inputs. Preserve automatic detection labels. |
| [REFramework, c79beac](https://github.com/praydog/REFramework/tree/c79beac7c6e7cc9b12c4931006fba33d731a5adf) and [Book, acf44b3](https://github.com/cursey/reframework-book/tree/acf44b336bdedb44afd6830fcc2dc2c4cf1eaaf0) | Plan a build-matched reflection comparison. Track object size, value-type width, alignment, memory offset, serialized width and field ordinal independently. |
| [ReachForGodot, 665d1ba](https://github.com/kagenocookie/ReachForGodot/tree/665d1badcced0b6c45fc35e8713f5490d544504c) and [REE Content Editor, cf63f53](https://github.com/kagenocookie/REE-Content-Editor/tree/cf63f539f79663825e94812d216860080e4d9ea6) | Study import, preview, transform conversion and reference preservation. The two checkouts used different REE-Lib revisions, [92e62b6](https://github.com/kagenocookie/RE-Engine-Lib/tree/92e62b610efa87266f52b85fc86c55ac9cdb29aa) and [b207aeb](https://github.com/kagenocookie/RE-Engine-Lib/tree/b207aebb3fd29b5c39096ca69ff5691bc8bdd2f9) respectively. |
| [REE.PAK.Tool, d22c153](https://github.com/Ekey/REE.PAK.Tool/tree/d22c15314e84eecd31480acfe692092c48043ac0/Projects) and [RE Mesh Editor, 622daa7](https://github.com/NSACloud/RE-Mesh-Editor/tree/622daa75b41ec622c3444ecb44ef31a651692687) | Compare candidate path lists and check texture results independently. A path in a list cannot establish presence in a particular installed build. |

For additional format research see the [REasy Wiki](https://github.com/seifhassine/REasy-Wiki), [Noesis plugin](https://github.com/alphazolam/fmt_RE_MESH-Noesis-Plugin), [010 templates](https://github.com/alphazolam/RE-Engine-010-Templates) and [RszTool](https://github.com/czastack/RszTool). Pin the exact revision and add a counterexample before relying on any particular layout. [REasy issue 86](https://github.com/seifhassine/REasy/issues/86) led to a [third-party integration](https://github.com/henryxiao709/reasy-mcp/tree/958a88042e0ba391438c602695e486ae288284aa). In an offline summary test its game label did not track the substituted registry, and a mismatched CRC could still yield a summary. Test provenance and CRC validation independently of UI labels.

## Findings that constrain the design

### Serialization and reflection

The [binary study](RSZ_BINARY_FORMAT.md) records the version matrix, the private RE3 trace and counterexamples to CRC-only or round-trip-only validation. The seven earlier public USER samples came from [LartTyler/rsz](https://github.com/LartTyler/rsz/tree/3aea6a2c1eaf40e3552a864e8f827d8f8764970b/tests) and [a RE4 mod project](https://github.com/IAmTheWang/re4re-ada-mercenaries-mods/tree/a3ac098b85b835baa081dcdb4ea71dbfbc87cb83). The readers agreed on 10,664 spans. All seven payloads survived the tested REasy rebuilds. Only two whole files were identical. In five cases table relocation explained the difference.

The historical enum comparison joined exact original type names from scalar fields to 16 cached IL2CPP datasets. All 132,303 joined backing widths agreed. Of 82,273 common enum names counted per profile, 1,822 differed in name/value pairs and 43 had a different value for a shared member name. For example, two RE3 names shared value 55 in one source and only one appeared in the other. Preserve raw numbers and aliases. The study did not establish matching builds, flag semantics or live offsets. A future reflection capture needs a build identifier, platform, tool revision and the matching serialized resource.

### Dependencies and archives

[resource evidence](../development/RESOURCE_MOUNTS.md#verification-and-evidence) records the current path hash, streaming and extraction tests. The earlier studies below motivated these checks.

- Two normalized RE3 path lists shared 40,357 names. Another 29 occurred only in REasy and 48 only in Ekey. The non-RT and RT lists overlap, including the game-rank filename. File suffix, archive version, container version and inner RSZ version are independent inputs.
- Four generated resources survived an unencrypted stored v4 test archive and two extraction controls using DEFLATE and Zstandard. The twelve observations cover four distinct inputs. No shipping archive codec, installer behavior, DLC loading or entitlement handling was established.
- The eight-variant property mapping study found exact class and field name matches with `via.GameObjectRef` in the original type for 319 of 324 entries in RE_RSZ and 324 in REasy. Of 324 entries, 312 were automatically detected. A mapped name cannot establish a property ID, index or destination. Save each occurrence, including unexplained ones.
- Among three costume resources, 150 `via.Prefab` instances referred to 25 paths while the outer resource tables were empty. Toggling one Standby flag changed the tested tool's generated resource list. Another sample had different inner and outer sound paths. Report discrepancies before offering a repair.

### Godot, assets and packaging

In the earlier Godot 4.4 .NET tests, all 11 selected edits reopened, nine reversals matched the first no-edit export, and only three matched the original input. Unequal scaling caused differences above `1e-5` in 42 of 72 transform trials. Local scaling passed all 120 trials in that control. A component-free prefab also failed. In a separate reference experiment the editor conversion preserved a typed scalar link and lost a nested array link, while direct library writes preserved both. Keep preview state, serialized transforms, object IDs and link occurrences separate.

A 64 by 4, single-mip RGBA8 texture at 256-byte pitch reproduced its pixels in two readers at 18 tested versions. Uncompressed controls do not establish compressed texture support, mesh conversion or material correctness. Twenty-three in-memory ZIP layout checks covered a synthetic path, thumbnail and mod metadata. Actual installation, deployment and restoration remain future tests.

## How to add evidence

Give each observation a stable fixture ID, origin and redistribution status, content digest, platform, exact build if available, outer and inner versions, metadata revision, applied patches, tool revisions and expected outcome. Record the commands, count limits, observed ranges and units, independent comparison, failing control and remaining uncertainty. Preserve the smallest permitted synthetic reproducer in tests. Keep private source bytes local. Update support claims only for the tested operation, version and build.
