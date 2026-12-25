# Development handoff

## Current task

**25 December 2026 · Validate one original Devil May Cry 5 (DMC5) model, material and texture together.** MESH, MDF2 and TEX support across games takes priority. The missing input is a matching set from one identified DMC5 build.

| State | Verified scope |
|---|---|
| Repository at [0e6c043](https://github.com/REClone-ART/REClone/commit/0e6c0437fc3b341fb2cb67313bd7c6af981afa09) | [CI run 152](https://github.com/REClone-ART/REClone/actions/runs/51000658124) passed 39 CTest targets on both Windows and Ubuntu. See [merged capabilities](docs/research/COMPATIBILITY.md). |
| Local DMC5 review patch | Linux Release passed 41 CTest targets and 212 Python tests. The DMC5 API, DMC5 CLI and skeleton suites also passed under ASan and UBSan with leak detection disabled. Windows and Ubuntu CI for the patch remain pending. |

This update changes documentation only. The local patch adds DMC5 inspection, fixed-size triangle index edits and TEX.11 copy and mip replacement. These operations have passed tests on generated DMC5 inputs. The local registry tracks 37 MESH, 20 MDF2 and 27 TEX suffix candidates. Track support per operation for each game.

### Validate the first original set

1. Check new private inputs for a static `.mesh.1808282334` (internal version `386270720`), its matching `.mdf2.10` and a referenced `.tex.11` from the same build and platform. Record provenance privately. RE2 shares the internal mesh version and MDF2 suffix. Require the physical suffixes and explicit `dmc5` profile.
2. Select one static LOD with zero flags, one or two UV planes and 16-bit draw-local indices. Independently compare positions, packed normals and tangents, UVs and indices without alignment padding. Check material order and MMTR and texture paths. A catalog match confirms a name only.
3. For a tightly packed 2D BC1, BC4 or BC7 texture, compare mip offsets, byte counts and decoded pixels against an independent reader. Reopen unchanged MESH and TEX copies and require byte equality. Edit one triangle and replace one encoded mip with an equal-size payload in separate new files. Reopen both and verify that only the intended bytes changed.
4. Record the outcome per operation. Keep MDF2 read-only. Leave skinning, streaming, rendering and game execution open for DMC5. If the set is missing, retain the generated-test status and record the missing inputs. Keep game files, private paths and sample hashes outside Git.

### Resume the local review

If `tests/cli/dmc5_cli.py` is already present, check the working tree and skip reapplying the patch. Otherwise, compare the checkout with `0e6c043` before applying the 25 December cumulative patch. The commands below assume a clean baseline plus this documentation update. They exclude the older handoff bundled with the patch.

```sh
patch=/path/to/REClone_DMC5_CLI_2026-12-25.patch
git apply --check --whitespace=error-all --exclude=DEVELOPMENT_HANDOFF.md "$patch"
git apply --whitespace=error-all --exclude=DEVELOPMENT_HANDOFF.md "$patch"
```

In the patched tree, read `docs/research/NATIVE_IMPLEMENTATION_COVERAGE.md` and `docs/research/ORIGINAL_BINARY_VALIDATION.md`. After a [Release build with tests enabled](README.md#try-it-without-a-game-installation), run the focused checks from the repository root.

```sh
ctest --test-dir build -C Release --no-tests=error --output-on-failure -R '^reclone_(dmc5_static|dmc5_cli|skeleton)_tests$'
```

The four RE3 legacy layout comparisons and 46 RT regression inputs exercise other profiles. The separate RE2 RT set still needs 36 build-labelled files (9 meshes, 9 matching materials, 15 textures including 3 resident/streaming pairs, and 3 master materials).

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
