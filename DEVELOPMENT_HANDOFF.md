# Development handoff

## Current task

**2 January 2027 · Multi-game rendering resources.** Every RE Engine title is a compatibility target. Work through MESH, MDF2 and TEX one family at a time. Use original inputs only from supplied Steam extracts of RE2, RE3 and Resident Evil Resistance. All other games, including DMC5, use pinned references and generated tests. Missing retail data never blocks work on those profiles. Track reading, editing, creation and game execution separately.

### Check the checkout first

[MDF2.10 creation](docs/development/CLI.md#create-an-mdf210-material-file) builds on [PR 93](https://github.com/REClone-ART/REClone/pull/93), merged as [50d2aaa](https://github.com/REClone-ART/REClone/commit/50d2aaa707360419872a97fab1b7ac8570702522). The post-merge [Windows](https://github.com/REClone-ART/REClone/actions/runs/53249394183/job/164902927091) and [Ubuntu](https://github.com/REClone-ART/REClone/actions/runs/53249394183/job/164902926741) jobs passed 95 CTest targets each. Check the current main, open PRs and CI before resuming. Look for `create_mdf10`, the [native](tests/render/mdf10_create.cpp) and [CLI](tests/cli/mdf10_create.py) tests, and the [2,915 exact RE2 comparisons](docs/research/ORIGINAL_BINARY_VALIDATION.md#re2-legacy-mdf210-creation). DMC5 uses generated controls only.

The [RE3 RT BC7 mip overlap diagnostic](docs/research/TEX_LAYOUT_REGISTRY.md#re3-rt-mip-overlap) builds on [PR 92](https://github.com/REClone-ART/REClone/pull/92), merged as [7837327](https://github.com/REClone-ART/REClone/commit/783732758b21a30ec7e988f5050337c6cb9e5086). The post-merge [Windows](https://github.com/REClone-ART/REClone/actions/runs/53185896927/job/164699948222) and [Ubuntu](https://github.com/REClone-ART/REClone/actions/runs/53185896927/job/164699948543) jobs passed 93 CTest targets each. Check the current main, open PRs and CI before resuming. Look for `compare_re3_rt_tex_overlap`, the [native](tests/render/tex_compare_overlap.cpp) and [CLI](tests/cli/tex_compare_overlap.py) tests and [original comparisons](docs/research/ORIGINAL_BINARY_VALIDATION.md#re3-rt-mip-overlap) before considering recovery.

The [RE3 RT BC7 array diagnostic](docs/research/TEX_LAYOUT_REGISTRY.md#re3-rt-bc7-array-comparison) builds on [PR 91](https://github.com/REClone-ART/REClone/pull/91), merged as [586d366](https://github.com/REClone-ART/REClone/commit/586d36616301d024a5dd41e385494dd1d5c8097f). Its post-merge [Windows](https://github.com/REClone-ART/REClone/actions/runs/53178901227/job/164677850435) and [Ubuntu](https://github.com/REClone-ART/REClone/actions/runs/53178901227/job/164677850711) jobs passed 91 CTest targets each. Check the current main, open PRs and CI before resuming. Look for `compare_re3_rt_tex_array_pair`, the [native](tests/render/tex_compare_arrays.cpp) and [CLI](tests/cli/tex_compare_arrays.py) tests and [original comparisons](docs/research/ORIGINAL_BINARY_VALIDATION.md#re3-rt-bc7-array-comparison) before considering recovery.

Check main, open PRs and CI before resuming. The [RE3 chain comparison](docs/research/TEX_LAYOUT_REGISTRY.md#re3-chain-comparison) builds on [PR 90](https://github.com/REClone-ART/REClone/pull/90), merged as [7a147a7](https://github.com/REClone-ART/REClone/commit/7a147a76751cb3757182537e05fe8146be6c73f9). Its post-merge [Windows](https://github.com/REClone-ART/REClone/actions/runs/53173010566/job/164659215002) and [Ubuntu](https://github.com/REClone-ART/REClone/actions/runs/53173010566/job/164659214713) jobs passed 89 CTest targets each. Check for `compare_re3_tex_pair`, the [native](tests/render/tex_compare.cpp) and [CLI](tests/cli/tex_compare.py) tests and the [original comparison results](docs/research/ORIGINAL_BINARY_VALIDATION.md#re3-chain-comparison) before considering recovery.

The [single-image texture inspector](docs/research/TEX_LAYOUT_REGISTRY.md#single-image-re3-pairs) builds on [PR 89](https://github.com/REClone-ART/REClone/pull/89), merged as [b6ed09c](https://github.com/REClone-ART/REClone/commit/b6ed09ca8eef2cf2075a8d00f76547fce2bb6354). Its post-merge [Windows](https://github.com/REClone-ART/REClone/actions/runs/53141670896/job/164560622973) and [Ubuntu](https://github.com/REClone-ART/REClone/actions/runs/53141670896/job/164560623305) jobs passed 87 CTest targets each. Check for `inspect_tex_pair_layout`, the [native](tests/render/tex_single_pairs.cpp) and [CLI](tests/cli/tex_single_pairs.py) tests and the [original comparisons](docs/research/ORIGINAL_BINARY_VALIDATION.md#single-image-re3-texture-pairs) before considering recovery.

The [nine-image BC4 inspector](docs/research/TEX_LAYOUT_REGISTRY.md#nine-image-bc4-pairs) builds on [PR 88](https://github.com/REClone-ART/REClone/pull/88), merged as [4fd6566](https://github.com/REClone-ART/REClone/commit/4fd65669ce3ecbe275f6b7ba29519a0219386bd3). Its post-merge [Windows](https://github.com/REClone-ART/REClone/actions/runs/53139090732/job/164552514742) and [Ubuntu](https://github.com/REClone-ART/REClone/actions/runs/53139090732/job/164552514379) jobs passed 85 CTest targets each. Check for `inspect_tex_array_pair`, the [native](tests/render/tex_bc4_arrays.cpp) and [CLI](tests/cli/tex_bc4_arrays.py) tests and the [original comparisons](docs/research/ORIGINAL_BINARY_VALIDATION.md#nine-image-bc4-array-pairs) before considering recovery.

The [legacy BC7 inspector](docs/development/CLI.md#inspect-legacy-texture-array-pairs) builds on [PR 87](https://github.com/REClone-ART/REClone/pull/87), merged as [7bcd5fd](https://github.com/REClone-ART/REClone/commit/7bcd5fd467014f2ef4f601bda04df54a2f3f6bf5). Its post-merge [Windows](https://github.com/REClone-ART/REClone/actions/runs/53126746883/job/164513963750) and [Ubuntu](https://github.com/REClone-ART/REClone/actions/runs/53126746883/job/164513963513) jobs passed 83 CTest targets each.

PR 86 started from [PR 85](https://github.com/REClone-ART/REClone/pull/85), merged as [6db4090](https://github.com/REClone-ART/REClone/commit/6db40902eab0fb7a65db79550ca51547ca22f99f). Its post-merge [Windows](https://github.com/REClone-ART/REClone/actions/runs/53065634141/job/164320866891) and [Ubuntu](https://github.com/REClone-ART/REClone/actions/runs/53065634141/job/164320867366) jobs passed 81 CTest targets each.

PR 85 started from [PR 84](https://github.com/REClone-ART/REClone/pull/84), merged as [4d45953](https://github.com/REClone-ART/REClone/commit/4d45953f395c7f7eddb76933db91b444622361e6). Its post-merge [Windows](https://github.com/REClone-ART/REClone/actions/runs/53062416271/job/164310358139) and [Ubuntu](https://github.com/REClone-ART/REClone/actions/runs/53062416271/job/164310357824) jobs passed 80 CTest targets each.

PR 84 started from [PR 83](https://github.com/REClone-ART/REClone/pull/83), merged as [fc2b34a](https://github.com/REClone-ART/REClone/commit/fc2b34aad573c8755eca89ff1718ef8778da808c). Its post-merge [Windows](https://github.com/REClone-ART/REClone/actions/runs/52989278789/job/164067479271) and [Ubuntu](https://github.com/REClone-ART/REClone/actions/runs/52989278789/job/164067479316) jobs passed 79 CTest targets each.

PR 83 started from [PR 82](https://github.com/REClone-ART/REClone/pull/82), merged as [f8e23fe](https://github.com/REClone-ART/REClone/commit/f8e23feb0cdf6e3f1d7e6bd46c631b5451769046). Its post-merge [Windows](https://github.com/REClone-ART/REClone/actions/runs/52974108371/job/164016984363) and [Ubuntu](https://github.com/REClone-ART/REClone/actions/runs/52974108371/job/164016983922) jobs passed 78 CTest targets each.

PR 82 started from [PR 81](https://github.com/REClone-ART/REClone/pull/81), merged as [7a28a46](https://github.com/REClone-ART/REClone/commit/7a28a461069c16a3a56d3d514e0707aa62c8cf47). Its post-merge [Windows](https://github.com/REClone-ART/REClone/actions/runs/52919485403/job/163835883574) and [Ubuntu](https://github.com/REClone-ART/REClone/actions/runs/52919485403/job/163835883905) jobs passed 77 CTest targets each.

PR 81 started from [PR 80](https://github.com/REClone-ART/REClone/pull/80), merged as [b718d9b](https://github.com/REClone-ART/REClone/commit/b718d9b2404cef41554552fe21ba687363177975). Its post-merge [Windows](https://github.com/REClone-ART/REClone/actions/runs/52800698488/job/163437136374) and [Ubuntu](https://github.com/REClone-ART/REClone/actions/runs/52800698488/job/163437135941) jobs passed 76 CTest targets each. After a later merge, verify the new main and its checks before using this historical base.

It includes [PR 79](https://github.com/REClone-ART/REClone/pull/79), merged as [07754a1](https://github.com/REClone-ART/REClone/commit/07754a10f375b35c7ecf64d47bced1386817b4a8). Its post-merge [Windows](https://github.com/REClone-ART/REClone/actions/runs/52757611424/job/163289938371) and [Ubuntu](https://github.com/REClone-ART/REClone/actions/runs/52757611424/job/163289937943) jobs passed 75 CTest targets each.

It includes [PR 78](https://github.com/REClone-ART/REClone/pull/78), merged as [a6cb963](https://github.com/REClone-ART/REClone/commit/a6cb963044e21d57e1f382d400466ffd99efd0e7). Its post-merge [Windows](https://github.com/REClone-ART/REClone/actions/runs/52710880188/job/163132513953) and [Ubuntu](https://github.com/REClone-ART/REClone/actions/runs/52710880188/job/163132513429) jobs passed 74 CTest targets each.

It includes [PR 77](https://github.com/REClone-ART/REClone/pull/77), merged as [566202d](https://github.com/REClone-ART/REClone/commit/566202dd1e878e6286948906e369e512977490bb). Its post-merge [Windows](https://github.com/REClone-ART/REClone/actions/runs/52636745246/job/162888271144) and [Ubuntu](https://github.com/REClone-ART/REClone/actions/runs/52636745246/job/162888272143) jobs passed 73 CTest targets each.

It includes [PR 76](https://github.com/REClone-ART/REClone/pull/76), merged as [2e94d0d](https://github.com/REClone-ART/REClone/commit/2e94d0d6446ec9166bfb9f74752501b911a2c13c). Its post-merge [Windows](https://github.com/REClone-ART/REClone/actions/runs/52619928045/job/162831557577) and [Ubuntu](https://github.com/REClone-ART/REClone/actions/runs/52619928045/job/162831557907) jobs passed 71 CTest targets each.

It includes [PR 75](https://github.com/REClone-ART/REClone/pull/75), merged as [6a59f3c](https://github.com/REClone-ART/REClone/commit/6a59f3cc50af46393a1ac8dd3128a60ba28cf778). Its post-merge [Windows](https://github.com/REClone-ART/REClone/actions/runs/52610879720/job/162800494817) and [Ubuntu](https://github.com/REClone-ART/REClone/actions/runs/52610879720/job/162800494314) jobs passed 70 CTest targets each.

It includes [PR 74](https://github.com/REClone-ART/REClone/pull/74), merged as [a1795f4](https://github.com/REClone-ART/REClone/commit/a1795f460f8af62099a80a87340388c1e8c4785c). Its post-merge [Windows](https://github.com/REClone-ART/REClone/actions/runs/52585365611/job/162712721192) and [Ubuntu](https://github.com/REClone-ART/REClone/actions/runs/52585365611/job/162712721599) jobs passed 69 CTest targets each.

It includes [PR 73](https://github.com/REClone-ART/REClone/pull/73), merged as [bd72ce1](https://github.com/REClone-ART/REClone/commit/bd72ce1f196c2faa1a486985fd1b4628e17e26a2). Its post-merge [Windows](https://github.com/REClone-ART/REClone/actions/runs/52558862131/job/162620429373) and [Ubuntu](https://github.com/REClone-ART/REClone/actions/runs/52558862131/job/162620429804) jobs passed 68 CTest targets each.

It includes [PR 72](https://github.com/REClone-ART/REClone/pull/72), merged as [637c6b3](https://github.com/REClone-ART/REClone/commit/637c6b35c7696711b02f4e7eda79234ca97ae8c8). Its post-merge [Windows](https://github.com/REClone-ART/REClone/actions/runs/52546989856/job/162579197992) and [Ubuntu](https://github.com/REClone-ART/REClone/actions/runs/52546989856/job/162579198293) jobs passed 67 CTest targets each.

It includes [PR 71](https://github.com/REClone-ART/REClone/pull/71), merged as [a66e70a](https://github.com/REClone-ART/REClone/commit/a66e70a4438a76bb7676d18972ac272357b40a3b). Its post-merge [Windows](https://github.com/REClone-ART/REClone/actions/runs/52469771230/job/162318337589) and [Ubuntu](https://github.com/REClone-ART/REClone/actions/runs/52469771230/job/162318337880) jobs passed 66 CTest targets each.

It includes [PR 70](https://github.com/REClone-ART/REClone/pull/70), merged as [db16564](https://github.com/REClone-ART/REClone/commit/db165648143564ea7596656e5f9f3a11dae8f618). Its post-merge [Windows](https://github.com/REClone-ART/REClone/actions/runs/52371707784/job/161989324314) and [Ubuntu](https://github.com/REClone-ART/REClone/actions/runs/52371707784/job/161989325040) jobs passed 65 CTest targets each.

It includes [PR 69](https://github.com/REClone-ART/REClone/pull/69), merged as [04ae77a](https://github.com/REClone-ART/REClone/commit/04ae77aa3719cf5e9f935cc7894167e7fb3b519a). The post-merge [Windows](https://github.com/REClone-ART/REClone/actions/runs/52299522501/job/161742631972) and [Ubuntu](https://github.com/REClone-ART/REClone/actions/runs/52299522501/job/161742632373) jobs passed 63 CTest targets each.

It includes [PR 68](https://github.com/REClone-ART/REClone/pull/68), merged as [9737bc9](https://github.com/REClone-ART/REClone/commit/9737bc9e62b3ba91785a26ef141797c9bb18f239). Both [post-merge platform builds](https://github.com/REClone-ART/REClone/actions/runs/52247061397) passed 62 CTest targets.

That revision includes [PR 67](https://github.com/REClone-ART/REClone/pull/67), merged as [812de38](https://github.com/REClone-ART/REClone/commit/812de3869220585e25bb74bc2546ced8d92feeef). Both [post-merge platform builds](https://github.com/REClone-ART/REClone/actions/runs/52143338227) passed 60 CTest targets.

That revision includes [PR 66](https://github.com/REClone-ART/REClone/pull/66), merged as [32799e3](https://github.com/REClone-ART/REClone/commit/32799e39fe810b89496084f5f1689be4dc118660). The [post-merge builds](https://github.com/REClone-ART/REClone/actions/runs/52069699926) passed on Windows and Ubuntu. This includes [PR 65](https://github.com/REClone-ART/REClone/pull/65), merged as [7cb466a](https://github.com/REClone-ART/REClone/commit/7cb466aee60ba59f61dd80f9e573ae58ab39950c). The [post-merge Windows and Ubuntu builds](https://github.com/REClone-ART/REClone/actions/runs/52065502120) each passed 54 tests. That tree includes the SF6 Viewer inspector and [PR 64](https://github.com/REClone-ART/REClone/pull/64), merged as [0c90e6d](https://github.com/REClone-ART/REClone/commit/0c90e6d111db7c79b73d741a67a9ae3d354f255b) with [52 tests on each platform](https://github.com/REClone-ART/REClone/actions/runs/52005273712). It also includes [PR 63](https://github.com/REClone-ART/REClone/pull/63), the MinGW startup fix and the earlier material editors.

| Area | Implemented and tested scope |
|---|---|
| DMC5 | [Generated fixtures](docs/development/CLI.md#dmc5-static-models) cover static MESH.1808282334, same-size triangle edits, MDF2.10 layout inspection and property edits and TEX.11. Keep skeletons, streaming, rendering and game execution open. |
| TEX | [19 suffixes and 20 storage routes](docs/research/TEX_LAYOUT_REGISTRY.md) support scoped read, byte-identical copy, level replacement and single-mip creation. TEX.251111100 requires a storage choice. Eight candidate suffixes and compressed stored chunks remain open. |
| Original comparisons | [36 textures and 247 mip levels](docs/research/ORIGINAL_BINARY_VALIDATION.md#texture-operations) across the RE3 legacy and mixed RT sets. All copies, localized edits and single-mip outputs matched the expected bytes. Exact game builds remain unverified. |
| MDF2.10 and .13 | [Inspect the .10 layout](docs/development/CLI.md#inspect-an-mdf210-layout) with an explicit game profile. [Change one float](docs/development/CLI.md#edit-a-legacy-material-parameter) in a new copy. Select RE2 or DMC5 for .10 and RE3 legacy for .13 edits. [A named RE3 row with no properties](docs/development/CLI.md#inspect-a-propertyless-re3-legacy-material) supports standalone reading only. |
| Original material comparisons | [Five RE2 and eight RE3 files](docs/research/ORIGINAL_BINARY_VALIDATION.md#legacy-material-property-edits) covered 8,183 components. All no-ops, single-word edits and restores matched. The CLI passed 39 output and 39 rejection checks. [New MDF2.10 files](docs/research/ORIGINAL_BINARY_VALIDATION.md#re2-legacy-mdf210-creation) matched all 2,915 RE2 originals. Keep Resistance editing, MDF2.13 creation and game execution open. |
| MDF2.21 | [RE3 RT component edits](docs/development/RE3_RT_MODELS.md#edit-one-rt-material-component) require empty GPBF directories. [Original validation](docs/research/ORIGINAL_BINARY_VALIDATION.md#re3-rt-material-property-edits) covered 2,648 Steam paths and 195,167 exact edit and restore cycles. |
| MDF2.19, .21 and .23 | [Inspect in file order](docs/development/CLI.md#inspect-material-layouts) with explicit profiles. RE8, RE2 RT, RE7 RT and MH Rise Sunbreak use generated controls only. [RE3 RT reports](docs/research/ORIGINAL_BINARY_VALIDATION.md#file-order-material-reports) matched the Steam corpus and four separate loose controls with 602 components. Archive exclusions stand. |
| GPBF in 80-byte rows | [Inspect one packed pair per material](docs/research/MDF2_LAYOUT_REGISTRY.md#gpbf-inspection) in the five profiles with `inspect_mdf2` or `--layout`. Generated evidence only. Preserve both raw trailing words. Semantic reading, mesh binding, mounts and edits still require empty GPBF throughout the file. |
| MDF2.31 | [Generated SF6 Viewer inspection](docs/development/CLI.md#inspect-generated-sf6-viewer-materials) uses 100-byte rows, zero bake at +32, shader at +36, two raw flag words and zero LOD fields. The selected writer alternates GPBF names and paths and aligns whole tables and individual value blocks to 16. Keep both TEX and MMTR candidates. |
| MDF2.31 packed | [Generated SF6 REasy inspection](docs/development/CLI.md#inspect-packed-sf6-reasy-materials) uses consecutive tables, locks, duplicate string copies, unaligned absolute value offsets and ordered shader LOD lists. Keep both MMTRS candidates. Require an explicit profile and layout inspection for either writer. |
| MMTRS | [Inspect SF6 families](docs/development/CLI.md#inspect-an-sf6-master-family) at .221102761 and .250109895. Compare one packed MDF2.31 row against the full mounted key and ordered member count. Report absent or ambiguous MMTR candidates per level. |
| MMTR | [Inspect SF6 member declarations](docs/development/CLI.md#inspect-sf6-master-materials) at .221102761 and .250109895. Use `--inspect-members` for unique matches or `--level L --member FILE` for an exact mounted candidate. For a direct master, use `asset mmtr [MEMBER] --profile sf6-reasy --stm DIR --material MDF --row N`. Compare public parameter spans and descriptor offsets. Generated, read-only evidence. |
| Indirect material reads | [Trace one SF6 pixel program](docs/development/CLI.md#trace-sf6-indirect-material-reads) with `--trace-ps TARGET PROGRAM` in a direct or explicit single-level comparison. Inspect loads and size queries. With a separately verified sampler, trace `Sample`, `SampleBias`, `SampleLevel`, `SampleGrad`, `SampleCmp`, `SampleCmpLevelZero`, `TextureGather`, `TextureGatherCmp` and `CalculateLOD`. Follow `CheckAccessFullyMapped` to its exact producing operation. Append `--trace-sampler-heap` for literal or material-indexed sampler heap bindings. Add `--trace-resource-heap` for the separate texture and raw buffer index flags. Heap handles and finite SRV arrays have separate reports. Generated PS 6.6 evidence only. |
| Additional packed MDF2 | [28 explicit profiles](docs/research/MDF2_PACKED_PROFILES.md#profile-matrix) across 17 suffixes, including RE7 .6 and both .51 layouts. Use `asset materials --profiles` and select `--profile NAME --layout`. All have generated controls. [Resistance](docs/research/ORIGINAL_BINARY_VALIDATION.md#resistance-mdf213-inspection) also has original inspection evidence. |

For PR 64, local Windows verification passed 53 Release targets, 212 Python tests and 52 Debug ASan and UBSan targets with leak detection disabled. The [GPBF comparison](docs/research/ORIGINAL_BINARY_VALIDATION.md#gpbf-evidence-boundary) covered generated records and repeated the original RE3 RT checks separately. The MinGW Release test launches an isolated copy with only Windows directories on `PATH`. Use `ctest -C Release` to include it. The default static Release CLI no longer imports `libc++.dll` or `libunwind.dll`. Keep the installed resources next to the executable for offline lookups.

For MDF2.31 the [native](tests/render/mdf31_inspect.cpp) and [CLI](tests/cli/mdf31_inspect.py) regressions cover odd and even material tables, shared labels, empty and multi-pair GPBF, mismatched counts, malformed pointers, padding and the descriptor limit. The independent generated check passed eight valid and fifteen invalid cases. Against the optional pinned SF6 dictionary, eight candidates were present and eight absent. Thirty earlier reports matched the PR 64 CLI byte for byte and twenty rejection cases agreed. These are generated checks only.

On `codex/mdf31-packed-and-lod-inspection`, Windows passed 57 Release targets, 212 Python tests and 56 Debug ASan and UBSan targets with leak detection disabled. The [native](tests/render/mdf31_reasy.cpp) and [CLI](tests/cli/mdf31_reasy.py) tests check table order, locks, pooled strings, index domains, exact endpoints and file-wide budgets. An independent walk matched 43 generated documents containing 9,119 levels and 91,830 indices. All 92 malformed cases were rejected. Two generated documents also matched the independent walk across 14,176 single-bit changes. The optional SF6 dictionary check found 11 present and 11 absent candidates. Repeating the RE3 RT comparisons above produced identical totals and unchanged input hashes.

On `codex/mmtrs-family-inspection`, Linux Release passed 60 CTest targets and 212 Python tests. The [MMTRS](tests/cli/mmtrs.py) and [packed MDF2](tests/cli/mdf_packed.py) regressions include case collisions on case-sensitive filesystems, the full RE7 property offset, empty-table aliases from .40 and the .51 stride conflict. Independent generated checks covered 3,324 family cases with 2,624 single-bit changes. A separate walk agreed on 67 accepted and 518 rejected packed documents across all 28 profiles. Across the ten previous profiles, 44 reports matched the PR 66 CLI byte for byte, 42 rejections agreed and 13 generated component no-op, edit and restore cycles matched. These results add no retail claims.

On `codex/sf6-mmtr-member-inspection`, [reader tests](tests/resource/sf6_mmtr.cpp) and [family comparisons](tests/cli/mmtr.py) cover shared tables, both external suffixes, opaque shader boundaries, buffer fields and repeated paths with distinct redirects. The separate generated probes checked 7,593 reader cases and 834 comparison cases. The latter exercised 1,880 compared levels, 3,718 descriptors and 3,760 public parameter rows. Earlier commands continue to report presence without opening members. Review the [field evidence](docs/research/MMTR_MEMBER_INSPECTION.md) and [source disagreements](docs/research/UPSTREAM_SOURCE_MANIFEST.md#sf6-member-declarations) before changing dispatch. These checks do not establish which descriptors a shader reads.

On `codex/sf6-direct-mmtr`, [direct master comparison](docs/research/MMTR_MEMBER_INSPECTION.md#comparison-with-a-packed-mdf231-row) checks a single packed row without redirects. A 20-byte parameter block puts the two direct words at 20 and 24, compared with 32 and 36 for a redirected level. The independent generated probe passed 922 commands, including 424 direct comparisons and 308 redirected controls. Linux Release passed 63 CTest targets and 212 Python tests. All 20 focused CTest targets passed under ASan and UBSan. No new original-file evidence was added.

On `codex/sf6-dxil-indirect-materials`, [`--trace-ps`](docs/research/SF6_DXIL.md) separates word extraction, slot correspondence, typed heap handles and consumers. The [CLI controls](tests/cli/sf6_dxil.py) and [bitstream tests](tests/resource/dxil_bitstream.cpp) use generated inputs. All 16 fixture programs reproduce with the pinned compiler. The separate comparison against PR 69 matched 44 reports, 42 rejections and 13 generated edit and restore cycles. Shader execution, automatic permutation selection and retail evidence remain open.

In PR 71, the [finite SRV array reader](docs/research/SF6_DXIL.md#finite-srv-arrays) compares the declared interval and space, handle constant, index expression, annotation and consumer. It preserves the heap path and reports an unknown runtime element. The [CLI tests](tests/cli/sf6_bound_arrays.py) added 13 generated shaders, including a cube query from a nested record. The two MMTR suffixes share the generated checks.

On `codex/sf6-dxil-sample-level`, [explicit mip inspection](docs/research/SF6_DXIL.md#explicit-mip-sampling) follows the two operands of opcode 62 independently. A texture can come from the heap or a bound array. Its sampler must come from a verified finite binding. [Ten CLI cases](tests/cli/sf6_sample_level.py) exercise nine new fixtures, both suffixes, redirects, absent and partial offsets, dynamic inputs and malformed metadata. All 38 shaders reproduced with the pinned compiler and passed DXV. The independent suite matched 110 direct and 64 redirected cases in both Release and sanitizer builds. Ordinary output matched PR 71 byte for byte in those cases. The RE3 RT comparison again matched 2,648 supplied paths and 195,167 in-memory edit and restore cycles. No SF6 game or GPU validation is implied.

On `codex/sf6-dxil-implicit-sample`, [implicit mip inspection](docs/research/SF6_DXIL.md#implicit-mip-sampling) distinguishes opcode 60's omitted, literal and dynamic clamp from opcode 62's explicit LOD. [Eleven CLI cases](tests/cli/sf6_sample.py) use ten new shaders and malformed controls. All 48 fixtures reproduced with the pinned compiler and passed DXV. An independent set of 30 generated programs covered 30 direct and 90 redirected traces over both MMTR suffixes. The 120 ordinary reports and 608 reports for the previous 38 fixtures matched PR 72 byte for byte. Linux Release passed 68 CTest targets and 212 Python tests. The selected mip, shader execution and retail behavior remain unverified.

On `codex/sf6-dxil-sample-bias`, [biased sampling](docs/research/SF6_DXIL.md#biased-sampling) distinguishes opcode 61's required bias from the optional clamp. [Eleven CLI cases](tests/cli/sf6_sample_bias.py) cover seven new shaders, including a mixed call sequence and two operands that can share a material word. All 55 fixtures reproduced with pinned DXC and passed DXV. Against PR 73, 440 ordinary reports and 384 earlier traces matched byte for byte. An independent set of 112 generated programs passed 158 direct and 66 redirected comparisons in both Release and ASan/UBSan builds. These results concern static inspection only.

On `codex/sf6-dxil-sample-grad`, [explicit gradient inspection](docs/research/SF6_DXIL.md#explicit-gradients) reads opcode 63's two gradient vectors and optional clamp. [Eleven CLI cases](tests/cli/sf6_sample_grad.py) check six texture shapes, shared material inputs and malformed operands. All 62 generated shaders reproduced with pinned DXC and passed DXV. Against PR 74, 496 ordinary reports and 440 earlier traces matched byte for byte. In both Release and ASan/UBSan builds an independent set of 124 generated programs matched 182 direct and 66 redirected expectations across the two MMTR suffixes. These checks cover static inspection only.

On `codex/sf6-dxil-sample-cmp`, [comparison sampling](docs/research/SF6_DXIL.md#comparison-sampling) checks opcode 64, the comparison sampler type, mode and annotation, the reference and the optional clamp. [Twelve CLI cases](tests/cli/sf6_sample_cmp.py) cover eight new shaders and malformed controls. All 70 generated fixtures reproduced and passed DXV. Against PR 75, 560 ordinary reports and 496 earlier traces matched byte for byte. An independent set of 28 shaders passed 28 direct and 84 redirected checks across both suffixes in Release and ASan/UBSan builds. This is static inspection of generated inputs only.

On `codex/sf6-dxil-sample-cmp-level-zero`, [level-zero comparisons](docs/research/SF6_DXIL.md#level-zero-comparisons) keep opcode 65's required reference separate from the optional clamp of opcode 64. A [native test](tests/render/sf6_sampling.cpp) checks the operands before JSON conversion. [Twelve CLI cases](tests/cli/sf6_sample_cmp_level_zero.py) cover both suffixes, per-level redirects, shared references, sampler identity and malformed calls. All 78 generated shaders reproduced with pinned DXC and passed DXV. Against PR 76, 624 ordinary reports and 560 earlier traces matched byte for byte. The 64 newly readable traces included 96 attributed level-zero comparisons. The results cover static inspection only.

On `codex/sf6-dxil-texture-gather`, [texture gathers](docs/research/SF6_DXIL.md#texture-gathers) preserve channel selection, signed or dynamic offsets and the comparison reference for opcodes 73 and 74. The [native test](tests/render/sf6_sampling.cpp) and [15 CLI cases](tests/cli/sf6_gather.py) distinguish integer sources, float bitcasts, mixed operations and malformed calls. All 89 generated shaders reproduced with pinned DXC and passed DXV. Against PR 77, 712 ordinary reports and 624 earlier traces matched byte for byte. Across both suffixes and four placements the 88 new traces contained 96 ordinary and 80 comparison gathers. This is static inspection of generated inputs.

On `codex/sf6-dxil-check-access-fully-mapped`, [resource access checks](docs/research/SF6_DXIL.md#resource-access-checks) link each opcode 71 call through field 4 to the exact load, sample or gather. The [native tests](tests/render/sf6_sampling.cpp) and [ten CLI cases](tests/cli/sf6_access_status.py) distinguish repeated checks, unrelated resources and four-offset gathers. All 100 generated shaders reproduced with pinned DXC and passed DXV. Against PR 78, 800 ordinary reports and 712 earlier traces matched byte for byte. The 88 new traces contained 136 attributed checks. Actual tile residency remains unknown.

On `codex/sf6-dxil-calculate-lod`, [LOD queries](docs/research/SF6_DXIL.md#lod-queries) distinguish clamped and unclamped calls and link direct `SampleLevel` consumers. The [native tests](tests/render/sf6_sampling.cpp) and [ten CLI cases](tests/cli/sf6_calculate_lod.py) cover spatial coordinates, sampler bindings, redirects, mixed operations and malformed calls. All 109 generated shaders reproduced with pinned DXC and passed DXV. Against PR 79, 872 ordinary reports and 800 earlier traces matched byte for byte. Across both suffixes and four placements the 72 new traces contained 64 clamped queries, 48 unclamped queries and eight direct links. Numeric mip values remain unknown.

On `codex/sf6-dxil-sampler-heap`, [opt-in sampler heap inspection](docs/research/SF6_DXIL.md#sampler-descriptor-heaps) checks both feature masks, the heap selector, the nonuniform operand and the annotation on each sampler argument. The [CLI tests](tests/cli/sf6_sampler_heap.py) cover direct and redirected words, literal indices, both heaps, finite samplers and missing evidence. All 113 generated programs reproduced with pinned DXC and passed DXV. Across both suffixes and four placements, 904 ordinary reports and 904 default traces matched PR 80 byte for byte. Enabling the option added 80 ordinary and 40 comparison operations across 88 traces. The other 816 traces stayed identical. Heap contents and runtime selection remain unknown.

On `codex/sf6-dxil-resource-heap-flags`, [opt-in resource heap flags](docs/research/SF6_DXIL.md#resource-heap-index-flags) retain the nonuniform operand per creation. The [CLI tests](tests/cli/sf6_resource_heap.py) cover shared indices, separate annotations, both flag values and both option orders. All 117 generated programs reproduced with pinned DXC and passed DXV. Across both suffixes and four placements, 936 ordinary reports, 936 default traces and 936 sampler-only traces matched PR 81 byte for byte. The new option added 256 false and 40 true values across 216 traces. The other 720 traces stayed identical. Actual lane divergence remains unknown.

On `codex/resistance-mdf13-empty-name`, the [Resistance layout inspector](docs/research/MDF2_LAYOUT_REGISTRY.md#resistance-material-names) preserves an explicitly empty name with its raw hash and offset in a single-row file. All 2,790 eligible [Resistance reports](docs/research/ORIGINAL_BINARY_VALIDATION.md#resistance-mdf213-inspection) matched an independent decoder. The 2,776 previously accepted reports stayed byte-identical. The other 14 now pass. The [CLI](tests/cli/mdf13_resistance.py) and [native tests](tests/render/mdf_packed.cpp) keep the RE3 legacy path separate.

On `codex/re3-legacy-mdf13-propertyless`, standalone RE3 legacy inspection accepts the [single named row with no descriptors or values](docs/research/MDF2_LAYOUT_REGISTRY.md#propertyless-re3-legacy-materials). All 2,590 [RE3 reports](docs/research/ORIGINAL_BINARY_VALIDATION.md#propertyless-re3-legacy-materials) matched the independent walk. Three previously rejected files passed and 2,587 reports stayed byte-identical. The [CLI](tests/cli/mdf13_propertyless.py) and [native tests](tests/render/mdf13_edit.cpp) cover exact string boundaries, unchanged fields and rejection of edits and mesh binding.

On `codex/re3-legacy-mdf13-layout`, [RE3 legacy layout inspection](docs/research/MDF2_LAYOUT_REGISTRY.md#re3-legacy-layout-inspection) preserves ordered descriptors, string pointers, raw words and component bits. All 2,590 [original layout reports](docs/research/ORIGINAL_BINARY_VALIDATION.md#re3-legacy-mdf213-layout-reports) matched the independent decoder and all ordinary reports stayed byte-identical to PR 84. The [CLI](tests/cli/mdf13_layout.py) and [native tests](tests/render/mdf13_edit.cpp) cover aliases, malformed offsets, both even value alignments and the propertyless case. Existing write and mesh restrictions remain in effect.

On `codex/re2-dmc5-mdf10-layout`, [MDF2.10 inspection](docs/research/MDF2_LAYOUT_REGISTRY.md#mdf210-layout-inspection) preserves the full 32-bit property offset, descriptor order, string aliases and component bits. All 2,915 [RE2 legacy reports](docs/research/ORIGINAL_BINARY_VALIDATION.md#re2-legacy-mdf210-layout-reports) across 2,789 paths matched an independent decoder. Ordinary reports stayed byte-identical to PR 85. One edit per material gave 9,413 exact restores. The [CLI](tests/cli/mdf10_layout.py) and [native tests](tests/render/mdf10_layout.cpp) cover both profiles with separate dependency versions. DMC5 coverage remains generated.

### Next implementation

The [single-image diagnostic](docs/development/CLI.md#compare-re3-texture-chains) covers one to three additional leading mips in RE3 legacy and RT. The strict `tex pair` command still rejects unequal data. In-game precedence and a matching original three-leading-mip RT DXGI 98 pair remain unverified.

The [array diagnostic](docs/development/CLI.md#compare-re3-rt-bc7-arrays) covers the 32- and 64-image RT BC7 cases. The separate [overlap diagnostic](docs/development/CLI.md#compare-re3-rt-mip-overlap) covers four equal-count single-image RT pairs. Their 12 shared levels all differ. Each companion has one unmatched leading level and each resident has one unmatched tail. Preserve strict pairing and all three comparison modes. If separately labeled RT archive layers become available, check the exact paths and payloads per layer before drawing conclusions about precedence.

The [MDF2.10 creator](docs/research/MDF2_LAYOUT_REGISTRY.md#mdf210-creation) accepts explicit ordered fields. Keep new file creation separate from byte-preserving edits. A next candidate is constrained RE3 legacy MDF2.13 creation. First verify the 32-byte texture records, property offset and count order, lock fields, string placement and padding against [RE3 legacy layouts](docs/research/ORIGINAL_BINARY_VALIDATION.md#re3-legacy-mdf213-layout-reports). Treat the three propertyless originals separately and preserve Resistance inspection. Use generated fixtures and compare newly created files independently before widening the supported set.

Preserve direct file order, per-level redirects, both SF6 layout profiles, both .51 layouts, packed material tests and candidate-only dependency versions. Keep .220720447 and PS4 MDF2.5 unsupported.

No new attributable RE2 RT materials were available. When independently attributable samples arrive, compare `asset materials sample.mdf2.21 --profile re2-rt --layout` against an independent table walk. Verify every component, binding, GPBF descriptor and resource key before considering RE2 RT writes.

For MDF2.19, .21 and .23, keep [the one-pair limit](docs/research/MDF2_LAYOUT_REGISTRY.md#gpbf-inspection) until a named profile or distinguishing input establishes both the order and padding. Test the eight-byte difference for an odd property count. Neither SF6 convention resolves that question. Keep nonempty GPBF writes, document creation and game execution open.

Leave the nine texture filename matches unresolved until exact normalized paths match. Do not bind by basename. Track the separate RE2 RT comparison and Resistance attribution independently. Use the [84-entry registry](docs/research/MASTER_FORMAT_REGISTRY.md), [native coverage](docs/research/NATIVE_IMPLEMENTATION_COVERAGE.md) and [repository instructions](AGENTS.md).

After a [Release build](README.md#try-it-without-a-game-installation), run the focused checks from the repository root.

```sh
ctest --test-dir build -C Release --no-tests=error --output-on-failure -R '^reclone_(mdf.*|mmtr.*|sf6_.*|static_model|tex_.*|dmc5_.*|skeleton|asset_table|resource)_tests$'
```

For the full local checks run `python3 .agents/skills/reclone-quality-security/scripts/verify.py --root .`. Keep all proprietary inputs, sample hashes, local paths and temporary outputs private.

## Source checks

Use the [component review](docs/research/ENGINE_COMPONENTS.md) to find version boundaries, prerequisites and the 210 pinned source trees. Reuse existing pins. For a specific texture layout question, run `python3 tools/check_component_sources.py --changes --area textures`. The [editor history](docs/research/EDITOR_CHANGES.md) groups the verified changes by responsibility.

## Deferred physics and constraints

After the rendering resource milestone, use the [offline evidence](docs/research/ANIMATION_SHADER_EVIDENCE.md#shader-and-physics-probes) for a bounded CHAIN.46 reader, then JCNS.19. Compare numeric fields and joint references against the original meshes before implementing simulation or constraints.

---

The sections below preserve earlier checkpoints. Their priorities and test counts belong to the revisions discussed. Follow the [current task](#current-task) when resuming.

## RE3 RT master materials

The [native MMTR.2109101635 reader](docs/development/RE3_RT_MODELS.md#inspect-a-master-material) exposes indexed shader and resource tables. [Both original files](docs/research/ANIMATION_SHADER_EVIDENCE.md#native-master-material-checks) contained 9,390 payload references sharing 613 distinct ranges apiece. Keep GPU execution, constant layouts, permutation selection and binding validation open. Run `ctest --test-dir build -C Release -R "rt_mmtr|directory" --output-on-failure`.

The [revision comparison](docs/development/ASSET_TABLES.md#compare-reasy-revisions) keeps 16 alternative tables available offline. The RT reader validates specific axis ranges and returns signed sequence IDs. The meaning of `-1` is open.

## Standalone RE3 RT poses

[Sample MOT.492 and pose the body mesh](docs/development/RE3_RT_MODELS.md#sample-a-standalone-motion) with `--profile re3-rt`. The [original comparison](docs/research/ANIMATION_SHADER_EVIDENCE.md#standalone-sampling) checked all 5,590 keys including joint 114 and five full mesh poses. The body used 362 of 366 channels. Keep the two missing joints explicit when testing other parts. Run `ctest --test-dir build -R "mot492|mot78|rt_motion|character" --output-on-failure` with the appropriate build path.

## RE3 RT motion directories

The [RT slot and multipart commands](docs/development/RE3_RT_MODELS.md#sample-a-list-slot-and-pose-parts) accept local and verified shared skeletons. [Original checks](docs/research/ANIMATION_SHADER_EVIDENCE.md#shared-skeleton-and-multipart-checks) sampled 59 local and 806 shared motions. The tested body and two attachments accepted 796 of these poses. Preserve the 69 parent conflicts separately from the 120 hash conflicts and 258 count mismatches. Base-list inheritance remains unimplemented. Use the source slot, number, switch and owner when investigating variants. Run `ctest --test-dir build -C Release -R "rt_binding|rt_motion|mot492|mot78|character" --output-on-failure`.

Two animated joints have no name match on the tested body. Tree execution, playback, shader execution and RT character rendering remain open.

## RE3 RT material textures

[Material and skeleton inspection](docs/development/RE3_RT_MODELS.md#load-textures-from-an-stm-directory) now accepts an explicit STM root. The [private comparison](docs/research/ASSET_VALIDATION.md#rt-material-texture-coverage) found 88 of 126 distinct paths. The 267 unresolved slots reference 36 missing textures and two missing descriptors. Keep pending resources separate from corrupt inputs and preserve the two physical files behind each verified pair.

## RE3 RT skeletal meshes and materials

Based on `d645d47` after PR #51. [Native inspection](docs/development/RE3_RT_MODELS.md) now supports single-LOD inline MESH.2109108288 skeletons and matching MDF2.21 materials with empty GPBF tables. [Original file checks](docs/research/ASSET_VALIDATION.md#rt-skeletal-models-and-materials) covered six skeletal meshes, 17 material files and 12 pairings. Both the body and a smaller part have now been compared across versions. An independent binary read verified the RT body, including all 52,055 vertices and 190 bones.

Keep the implicit final RT influence and the explicit legacy weights separate. Bind materials by name. The material table defines virtual names. Texture files require the explicit mount above.

## Shared archive entries

The [KPKA reader](docs/development/RESOURCE_MOUNTS.md#shared-deflate-payloads) accepts the verified raw DEFLATE records in a plain 4.0 patch. All 116 native reads matched a separate decode, including four hash-only rows. Keep the [two RT manager CRC variants](docs/research/ASSET_VALIDATION.md#rsz-compatibility) separate. Path-list matches alone cannot select a schema.

## BC1 UNORM textures and RT sample checks

The [TEX.34 reader and writer](docs/development/RE2_TEXTURES.md#tex34-arrays-and-companions) accept DXGI 71 and preserve its format code. Both original RT companion pairs passed the [native checks](docs/research/ASSET_VALIDATION.md#tex34-bc1-unorm-and-original-companions). Keep the exact format and flag checks when adding new layouts.

A separate offline comparison resolved all 20 direct dependencies of four RT motion banks in a reconstructed mount. Seven lists were assigned to the SectionRoot paths declared by the two new banks. Four differed from their same-named Escape counterparts. Preserve both sets of paths. Native bank traversal still uses the legacy profile. RT playback remains open.

## TEX.34 and single-UV static meshes

Branch `feature/legacy-mesh-review` starts at `ba5ecee` after PR #48. [The asset audit](docs/research/ASSET_VALIDATION.md#asset-source-audit-after-pr-48) covers 80 trees and records the exact source selection. All reference pins were retained. [Private controls](docs/research/ASSET_VALIDATION.md#tex34-and-legacy-static-meshes) verified seven original texture documents and two static model pairs. The [CLI](docs/development/CLI.md) now supports encoded TEX.34 level replacement and read-only legacy RE3 static models and MDF2.13 materials.

For RT characters, test the original skinned mesh and MDF2.21 offsets separately, including the five-target master material. Retain the distinct UVAR candidates until the bank dependency resolves to an identified build. These checks have priority over importing more source trees.

## Scene posing, lit meshes and texture compression references

Branch `feature/scene-pose-texture-references` starts at [05164e7](https://github.com/REClone-ART/REClone/commit/05164e7fe2042f122c248859e51a98197819a382) after PR #47. [36af3a5](https://github.com/REClone-ART/REClone/commit/36af3a5a4e4c2d19d6c967490a189c220c124740) adds the scene and resource lookup references. [fe9c5f9](https://github.com/REClone-ART/REClone/commit/fe9c5f96aba17d0d3845101ed990407db4ad4f6e) adds the GDeflate wrapper. [4ead960](https://github.com/REClone-ART/REClone/commit/4ead9609d0a1e4c4bf965d954cc6a169b7baab65) records [RT material checks](docs/research/ASSET_VALIDATION.md#re3-rt-body-material-checks) and [dependency boundaries](docs/research/ENGINE_SOURCE_SELECTION.md#scene-posing-lit-draws-and-compressed-texture-pages). All four files match the pinned MIT source. The build remains native. Release validation passed 35 CTest targets and 195 Python tests.

- The two RE3 RT body materials reference all six requested logical resources. Eight distinct files cover them. Both texture pairs have identical overlapping levels. Start native TEX.34 work with the 40-byte header, 16-byte mip records, arrays and companion validation. GDeflate still needs a confirmed compressed sample and a native decoder.
- The RT and legacy body meshes had identical position, normal/tangent, UV, weight, index and bind matrix bytes. The RT container and material offsets differ. Match materials by name. Keep the five-target RT master separate from the four-target legacy reader.
- Two different UVAR.2 payloads each closed five reconstructed bank graphs at the same virtual path. Ten variable GUIDs unique to the 93-record sample appeared in an RE3 motion list. Path resolution alone cannot identify the 47-record sample or prove variable semantics.

## RE2 physics chains and cross-game validation

Branch `feature/legacy-asset-validation` starts at [5f8f922](https://github.com/REClone-ART/REClone/commit/5f8f922587c5013926ecf1b5e7e3b02a897b7de7), the merge of PR #46. [0ed9f54](https://github.com/REClone-ART/REClone/commit/0ed9f54354d86b3480a16bd7cffad5eb1d0ece5a) adds the [CHAIN.21 directory and joint comparison](docs/development/LEGACY_DIRECTORIES.md#re2-chain21-layout-comparison). The two original pairs covered 11 groups, 30 nodes and three collisions. The ten disputed bytes remain opaque. Physics and writes remain open.

Release verification passed 35 CTest targets and 193 offline Python tests. The installed CLI repeated the original chain and motion dependency checks. AddressSanitizer and UndefinedBehaviorSanitizer reported no diagnostic on 3,488 strict prefixes and 20,000 single-byte mutations of the chains. Generated tests cover ambiguity, bad offsets, overlaps, version mismatches and truncated records.

The [asset review](docs/research/ASSET_VALIDATION.md) compares 66 upstream trees, 30 schemas and the archive with prior loose inputs. No schema or upstream snapshot changed. The [bank checks](docs/development/RESOURCE_MOUNTS.md#original-bank-checks) now cover 18 original banks including nonzero UVAR pointers. Five RE3 banks resolved all list rows in reconstructed mounts. UVAR targets and an original nonzero JMAP pointer are still missing.

### Validation plan after PR #46

1. Start with the seven TEX.34 controls. Check the 40-byte header and every image and mip extent independently before enabling decoding. Preserve the legacy readers.
2. Use original relative paths to close one bank graph with its UVAR and verify motion selection. Keep the Resistance names separate. Leave the three disputed vector encodings unsupported.
3. For physics, obtain a known nonzero collision filter and controlled joint transforms before assigning hit flags or applying JCNS drivers. The current reader reports candidates only. Keep the RT manager differences and the existing RE2 CRC questions separate.

## Checkpoint after PR #45

Base [ca471bc](https://github.com/REClone-ART/REClone/commit/ca471bc497106ecae452e23de5d522c1487708aa) merged the bank reader. All 62 upstream default branch heads matched the previous review. [The new loader](https://github.com/REClone-ART/REClone/commit/7c095d85bc934affccf7d212e0f1e77994db75ba) extends the native dependency API and `resource deps` with RE3 MOTBANK.3 to MOTLIST.99 traversal. It keeps JMAP and UVAR as indexed leaves. No new runtime dependency, upstream source copy or game file was added.

Release validation passed 35 CTest targets and 193 offline Python tests. The 14 resource CLI cases include compressed mounts, ambiguous and shared references, limits and rejected layouts. The [four public mod banks](docs/development/RESOURCE_MOUNTS.md#evidence) supplied 241 distinct paths. An independent read agreed on all rows. All paths resolved to generated lists in test archives. No matching original banks or lists were available.

### Follow-ups recorded after PR #45

1. Recheck an original RE3 non-RT bank with a nonzero UVAR or JMAP pointer and its matching MOTLIST. Compare every row, path and mask. The community bank pointers were zero.
2. With one matching RE2 rig, measure local transforms before and after a single JCNS driver. Compare the [REasy target operations](third_party/references/asset_formats/native/fastjcns.cpp#L1595-L1633) against the measured transforms before changing skinning. The scalar evaluator alone cannot establish composition order.
3. Without rig controls, start with the [CHAIN.21 table bounds and malformed cases](docs/development/LEGACY_DIRECTORIES.md#re2-chain21-layout-comparison). Preserve the disputed header bytes. Keep the two alternate CRCs and three vector layouts isolated until their own evidence is available.

## Checkpoint after PR #44

The previous baseline was [2ad8646](https://github.com/REClone-ART/REClone/commit/2ad8646ebb7b4717c82d1559ba7a9c763e49f273). The merged TEX, CFIL, motion, software preview, character and joint work below supersedes the earlier local experiments. The merged baseline passed 35 Release CTest targets and 192 Python tests.

- [Source comparison](https://github.com/REClone-ART/REClone/commit/4b6245200dc1e7b2974ab012eda5277f453ebd1e) extends the [upstream inventory](docs/research/UPSTREAM_RECOVERY.md#review-after-pr-44) to 62 pinned trees. The external RE3 and RE7 dump names hide RT identities. No new game profile or CRC exception was enabled.
- [Two pinned references](https://github.com/REClone-ART/REClone/commit/9008b3be2bc1d3724120dd5bf227bb029f3e5af3) and [the native reader](https://github.com/REClone-ART/REClone/commit/7aa8c7d81d6474e3adaee9850b6a7275e373c6bc) cover [RE3 MOTBANK.3 records](docs/development/LEGACY_DIRECTORIES.md#re3-motion-bank-records). Tests use generated banks. Earlier retail evidence covers list names only.
- Validation passed all 35 Release CTest targets, including ten directory cases, and 193 Python tests. The shared UTF-16 reader also passed the private 48-scene RE3 regression with both schema sources, including 44 populated scenes and four empty scenes. This checks scene reading only.

## PR #44 history

Branch `feature/asset-roundtrip-and-motion` starts at [afabd11](https://github.com/REClone-ART/REClone/commit/afabd118ed022371b491bde22051a3bc7edca8fc), the merge of PR #43. No private inputs belong in the repository. Each linked commit lists its exact changed files. Build with the README commands and run both CTest and `python -m unittest discover -s tests/tools`.

## Upstream verification

[7217c40](https://github.com/REClone-ART/REClone/commit/7217c40fbfeb5fbd818851530eb567e13872d08d) adds the [reconstructed audit](docs/research/UPSTREAM_RECOVERY.md), repository and file manifests, 246 MIT references under `third_party/references/asset_formats` and an inventory test. Fourteen additional layout sources remain external. Release build, 31 CTest targets and 192 Python tests passed. Byte identity does not demonstrate runtime behavior.

## TEX document

[3c3cdcf](https://github.com/REClone-ART/REClone/commit/3c3cdcfb79e712057169cbe59de80f0a1dbea94a) adds the native TEX document API, RGBA8 creation, CLI commands and independent format tests. All 32 CTest targets passed. All 80 private TEX inputs reopened identically, including the ten RE2 and separate nine RE3 cases. See [layout limits](docs/development/RE2_TEXTURES.md). No new upstream code.

## MOT.78 sampling

[9bc4280](https://github.com/REClone-ART/REClone/commit/9bc4280b4781b224bb77f7db77f421302bbf274a) adds the C++ sampler, source offsets, CLI and curve tests. All 33 CTest targets passed. Compared 127,174 supported channels per frame at 0, 12.5 and a clamped endpoint. The 425 [disputed vector channels](docs/development/MOT78.md) remain explicit. No additional import.

## CFIL serialization

[ebd20a1](https://github.com/REClone-ART/REClone/commit/ebd20a1f26856d36e32206db5cca03e7ecf2fa6a) adds the [versioned CFIL API](docs/development/CFIL.md), CLI and preservation tests. All 34 CTest targets passed. No CFIL retail sample was available. No additional import.

## Software renderer

[41b21bf](https://github.com/REClone-ART/REClone/commit/41b21bf86749c40242174750f037fa5788c188a5) adds the [native preview](docs/development/SOFTWARE_RENDERER.md), PNG encoder, CLI and synthetic render regression. All 34 CTest targets passed. The private RE2 prop rendered twice identically, with both materials and four streaming pairs. Five independent lighting and parameter changes affected pixels with constant coverage. No new upstream code. Full MMTR execution and interactive rendering remain open.

## Character poses

[19bf5ae](https://github.com/REClone-ART/REClone/commit/19bf5aed36c573cd47ea34a0e8b7a953552faa72) adds [MOT-to-MESH pose evaluation and explicit attachment binding](docs/development/CHARACTER_POSES.md), CLI commands and regressions. All 35 CTest targets passed. Private checks covered 24 RE2 assembly and LOD combinations and four partial RE3 poses. No new imports. The standalone motion still has four unmatched channels and one disputed translation. Mesa independently verified all 16 BC6H planes.

## JCNS driver evaluation

[1d53b1d](https://github.com/REClone-ART/REClone/commit/1d53b1dcaef6321c8d66a4d4a1168a6e0c41aa93) adds the [native RE2 scalar evaluator](docs/development/LEGACY_DIRECTORIES.md#evaluate-re2-joint-drivers), CLI and inputs for positive and negative controls. All 35 CTest targets and 192 Python tests passed. A separate calculation agreed on 4,621 values across three original files and 22 evaluations. No new imports. Output composition and simulation remain open.


## Compatibility evidence

[cae149a](https://github.com/REClone-ART/REClone/commit/cae149a37509450e384ee9e19524867ca8dfbeb8) records the [version and operation matrix](docs/research/COMPATIBILITY.md) and CRC exclusions. No new imports. The installed Release CLI repeated all 80 TEX copy checks, 16 independent HDR comparisons, 367 motion entries, 24 assemblies, 22 constraint evaluations, 46 EFX and 14 MMTR directory reads and the exact local static preview. All 35 CTest targets and 192 Python tests passed. Documentation links and table widths were checked.
