# Native coverage by scoped operation

The [baseline](https://github.com/REClone-ART/REClone/commit/43f4d5d4b541768dcd9b56ed0479bf6a1691b86a) has 11 header routes with 9 partial payload readers. The [registry](format_registry.json) now records a scoped payload reader for **42 of 84 suffixes** across four MESH, nineteen MDF2 and nineteen TEX entries. The 28 additional [packed profiles](MDF2_PACKED_PROFILES.md#profile-matrix) cover 17 MDF2 suffixes. Four overlap earlier readers (.13, .19, .23 and .31), adding thirteen distinct suffixes. MMTRS is a separate family outside this denominator.

E0 denotes unresolved evidence, E1 an association, E2 a layout source, E3 an original comparison and E4 a native regression. E4 here includes existing documented subset regressions. E3 follows [repository history](COMPATIBILITY.md) or [the private study](ORIGINAL_BINARY_VALIDATION.md). Synthetic DMC5 work has E2 and E4 with E3 still open. Shared suffixes carry evidence only for their named subset.

L0 is a registry entry, L1 a layout study, L2 header inspection, L3 structural reading, L4 payload decoding, L5 original comparison, L6 serialization, L7 a byte-identical no-op, L8 runtime integration and L9 defined profile acceptance. A label records one demonstrated capability. It never grants intervening evidence or capabilities. Null flags are unevaluated. False denotes outside this scope. CPU means a documented rendering path. Runtime means engine execution. Animation means an independently documented pose path.

| Family | Suffix | Baseline | Local operation | Evidence | Level |
|---|---|---|---|---|---|
| mesh | 1808282334 | header_only | DMC5 static one LOD, index edits only | E1, E2, E4 | L7 |
| mesh | 1808312334 | partial_reader | RE2 static and skinned | E1, E2, E3, E4 | L4 |
| mesh | 1902042334 | partial_reader | RE3 legacy only, internal 386270720 | E1, E2, E3, E4 | L5 |
| mesh | 2109108288 | partial_reader | RT single-LOD skinned subset, mixed files | E1, E2, E3, E4 | L5 |
| mdf2 | 6 | unsupported | Generated inspection. RE7, opaque 64-bit field, 24-byte textures and 32-bit property offsets | E1, E2, E4 | L4 |
| mdf2 | 10 | partial_reader | RE2 legacy and generated DMC5, [physical layouts](MDF2_LAYOUT_REGISTRY.md#mdf210-layout-inspection), one existing float component edit and [constrained creation](MDF2_LAYOUT_REGISTRY.md#mdf210-creation) at L6. E3 applies only to RE2. | E1, E2, E3, E4 | L7 |
| mdf2 | 13 | partial_reader | RE3 legacy, one existing float component edit and [constrained creation](MDF2_LAYOUT_REGISTRY.md#mdf213-creation) at L6. [RE3 legacy layout reports](ORIGINAL_BINARY_VALIDATION.md#re3-legacy-mdf213-layout-reports), including propertyless materials, and [Resistance inspection](ORIGINAL_BINARY_VALIDATION.md#resistance-mdf213-inspection) reach L5 separately. | E1, E2, E3, E4 | L7 |
| mdf2 | 16 | unsupported | Generated inspection. Ghosts 'n Goblins Resurrection, 64-byte records and raw locks | E1, E2, E4 | L4 |
| mdf2 | 19 | unsupported | RE8, generated [layout inspection](MDF2_LAYOUT_REGISTRY.md#gpbf-inspection) with up to one packed GPBF pair per row. Generated inspection for `cas`, `mhrise-demo`, `reverse-beta`. | E1, E2, E4 | L4 |
| mdf2 | 20 | unsupported | Generated inspection. RE:Verse release, up to one GPBF pair per row | E1, E2, E4 | L4 |
| mdf2 | 21 | partial_reader | [RE3 RT component edits](MDF2_LAYOUT_REGISTRY.md#rt-property-edits) with empty GPBF. RE2 RT and RE7 RT inspection only. Generated [GPBF inspection](MDF2_LAYOUT_REGISTRY.md#gpbf-inspection) for all three. | E1, E2, E3, E4 | L7 for RE3 RT with empty GPBF, L4 for generated inspection |
| mdf2 | 23 | unsupported | MH Rise Sunbreak, generated [layout inspection](MDF2_LAYOUT_REGISTRY.md#gpbf-inspection) with up to one packed GPBF pair per row. Generated inspection for `mhrise-sunbreak-demo`. | E1, E2, E4 | L4 |
| mdf2 | 24 | unsupported | Generated inspection. Arcade 2nd Stadium, up to one GPBF pair per row | E1, E2, E4 | L4 |
| mdf2 | 30 | unsupported | Generated inspection. Exoprimal beta, up to one GPBF pair per row | E1, E2, E4 | L4 |
| mdf2 | 31 | unsupported | Generated [SF6 Viewer](MDF2_LAYOUT_REGISTRY.md#sf6-viewer-inspection) aligned tables with zero bake and LOD fields, or [SF6 REasy](MDF2_LAYOUT_REGISTRY.md#sf6-reasy-inspection) packed tables with checked texture and GPBF redirect indices. Generated inspection for `exoprimal`, `ghost-trick`. | E1, E2, E4 | L4 |
| mdf2 | 32 | unsupported | Generated inspection. RE4, packed GPBF and shader LOD lists | E1, E2, E4 | L4 |
| mdf2 | 37 | unsupported | Generated inspection. Apollo Justice, packed GPBF and shader LOD lists | E1, E2, E4 | L4 |
| mdf2 | 40 | unsupported | Generated inspection. DD2 character creator and historical release, Kunitsu-Gami and DRDR, shared empty tables | E1, E2, E4 | L4 |
| mdf2 | 45 | unsupported | Generated inspection. Monster Hunter Wilds beta and release, separate master candidates | E1, E2, E4 | L4 |
| mdf2 | 46 | unsupported | Generated inspection. O2, packed records with shared empty tables | E1, E2, E4 | L4 |
| mdf2 | 49 | unsupported | Generated inspection. Monster Hunter Stories 3, 100-byte packed records | E1, E2, E4 | L4 |
| mdf2 | 50 | unsupported | Generated inspection. Onimusha WotS, 100-byte rows with two historical MMTR candidates | E1, E2, E4 | L4 |
| mdf2 | 51 | unsupported | Generated inspection. Onimusha WotS, 104 bytes with reserved float slots. DD2 update, Pragmata demo and release, and RE9 use 108 bytes with extra flags | E1, E2, E4 | L4 |
| tex | 8 | unsupported | Tight 2D BC1/4/7, flags 0 | E1, E2, E4 | L7 |
| tex | 10 | partial_reader | RE2 tight BC1/4/7. Read-only [BC7](TEX_LAYOUT_REGISTRY.md#legacy-array-pairs) and [BC4](TEX_LAYOUT_REGISTRY.md#nine-image-bc4-pairs) array pairing. | E1, E2, E3, E4 | L7 |
| tex | 11 | header_only | DMC5 tight 2D BC1/4/7 | E1, E2, E4 | L7 |
| tex | 28 | unsupported | Single-image inline 2D, flags 0 | E1, E2, E4 | L7 |
| tex | 30 | unsupported | Single-image inline 2D, flags 0 | E1, E2, E4 | L7 |
| tex | 34 | partial_reader | RT tight subset and read-only [nine-image BC4](TEX_LAYOUT_REGISTRY.md#nine-image-bc4-pairs) and [single-image BC1/BC7](TEX_LAYOUT_REGISTRY.md#single-image-re3-pairs) pairing. RE3 RT [single-image](TEX_LAYOUT_REGISTRY.md#re3-chain-comparison), [BC7 array](TEX_LAYOUT_REGISTRY.md#re3-rt-bc7-array-comparison) and [equal-count BC7 overlap](TEX_LAYOUT_REGISTRY.md#re3-rt-mip-overlap) comparisons. | E1, E2, E3, E4 | L7 |
| tex | 35 | unsupported | Single-image inline 2D, flags 0 | E1, E2, E4 | L7 |
| tex | 143221013 | unsupported | Single-image inline 2D, flags 0 | E1, E2, E4 | L7 |
| tex | 143230113 | unsupported | Single-image inline 2D, flags 0 | E1, E2, E4 | L7 |
| tex | 190820018 | partial_reader | RE3 documented tight subset. Read-only [BC7](TEX_LAYOUT_REGISTRY.md#legacy-array-pairs) and [BC4](TEX_LAYOUT_REGISTRY.md#nine-image-bc4-pairs) array pairing and [single-image BC1/BC7](TEX_LAYOUT_REGISTRY.md#single-image-re3-pairs) pairing. [RE3 legacy chain comparison](TEX_LAYOUT_REGISTRY.md#re3-chain-comparison). | E1, E2, E3, E4 | L7 |
| tex | 231106777 | unsupported | Single-image inline 2D, flags 0 | E1, E2, E4 | L7 |
| tex | 240606151 | unsupported | Single-image inline 2D, flags 0 | E1, E2, E4 | L7 |
| tex | 240701001 | unsupported | Single-image inline 2D, flags 0 | E1, E2, E4 | L7 |
| tex | 241101895 | unsupported | Single-image inline 2D, flags 0 | E1, E2, E4 | L7 |
| tex | 241106027 | unsupported | Single-image raw stored 2D, flags 0 | E1, E2, E4 | L7 |
| tex | 250813143 | unsupported | Single-image raw stored 2D, flags 0 | E1, E2, E4 | L7 |
| tex | 251111100 | unsupported | Explicit inline or raw stored 2D, flags 0 | E1, E2, E4 | L7 |
| tex | 251211553 | unsupported | Single-image inline 2D, flags 0 | E1, E2, E4 | L7 |
| tex | 760230703 | unsupported | Single-image inline 2D, flags 0 | E1, E2, E4 | L7 |

The [MMTRS reader](MDF2_LAYOUT_REGISTRY.md#sf6-mmtrs-families) inspects two external SF6 revisions and compares a selected packed material row with the ordered family. Generated tests cover exact mounted keys and missing or ambiguous members. The optional [MMTR inspection](MMTR_MEMBER_INSPECTION.md) reads three-target declarations for a direct master or each resolved family level, compares public parameter spans and reports descriptor offsets.

With `--trace-ps`, a [static PS 6.6 reader](SF6_DXIL.md) follows selected material words into annotated heap handles and finite arrays of bound textures or raw buffers. It distinguishes loads, size queries, [implicit mip sampling](SF6_DXIL.md#implicit-mip-sampling), [biased sampling](SF6_DXIL.md#biased-sampling), [explicit mip sampling](SF6_DXIL.md#explicit-mip-sampling), [explicit gradients](SF6_DXIL.md#explicit-gradients) and comparisons with an [implicit mip](SF6_DXIL.md#comparison-sampling) or [fixed level zero](SF6_DXIL.md#level-zero-comparisons). For [ordinary and comparison gathers](SF6_DXIL.md#texture-gathers), it reports the selected channel and any spatial offsets. Samples, gathers and [LOD queries](SF6_DXIL.md#lod-queries) require a separately verified sampler binding. With `--trace-sampler-heap`, the reader also recognizes [ordinary and comparison heap samplers](SF6_DXIL.md#sampler-descriptor-heaps) indexed by a literal or an unchanged material word. With `--trace-resource-heap`, [resource index flags](SF6_DXIL.md#resource-heap-index-flags) describe each declared heap creation independently of sampler bindings and slot matches. An explicit mip can reference a query directly. Its numeric value remains unknown. The reader links [access checks](SF6_DXIL.md#resource-access-checks) to individual load, sample and gather results. Runtime elements and actual tile residency remain unknown. Other shader payloads stay opaque. All new [packed material inspections](MDF2_LAYOUT_REGISTRY.md#packed-profiles-across-games) are read-only. Retail, serialization and runtime evidence do not transfer between profiles.

The [legacy MDF2 editor](MDF2_LAYOUT_REGISTRY.md#legacy-property-edits) has generated no-op, component edit and reopen tests on both suffixes. [Original edit checks](ORIGINAL_BINARY_VALIDATION.md#legacy-material-property-edits) cover RE2 for .10 and RE3 for .13. DMC5 is generated only. [New MDF2.10 files](ORIGINAL_BINARY_VALIDATION.md#re2-legacy-mdf210-creation) matched 2,915 RE2 originals. [New MDF2.13 files](ORIGINAL_BINARY_VALIDATION.md#re3-legacy-mdf213-creation) matched 2,617 RE3 legacy copies. Resistance editing, Resistance creation and in-game acceptance remain open.

All 19 TEX versions have generated read, decoded-pixel, identical copy, replacement, creation and reopen checks. TEX.251111100 has two separate storage routes. [The TEX registry](TEX_LAYOUT_REGISTRY.md) lists DXGI restrictions and unsupported storage. Original evidence for edits and single-mip creation is confined to the [two texture sets](ORIGINAL_BINARY_VALIDATION.md#texture-operations). No complete game profile follows from a common suffix.

The RE3 legacy mesh and material entries include a [private comparison of four pairs](ORIGINAL_BINARY_VALIDATION.md#legacy-re3-layout). Only internal MESH version 386270720 was exercised. The other internal candidate, Resistance and in-game acceptance remain open.

Run the reclone_dmc5_static_tests target for the proposed C++ API. The generated inputs cover single and double UV planes, two padded draws, exact and edited serialization, both reference game routes, five TEX formats and invalid inputs. Run reclone_dmc5_cli_tests for the [asset and tex commands](../development/CLI.md#dmc5-static-models). The static and CLI regressions use generated inputs. DMC5 catalog membership has also been checked using the optional pinned Ekey list. Recheck all tests before merging.
