# Development handoff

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

Next task is to compare JCNS target composition against controlled before-and-after transforms for one supported RE2 rig, then apply validated results before skinning. Keep the two alternate CRCs and three vector layouts isolated. Check original CFIL files when available.
