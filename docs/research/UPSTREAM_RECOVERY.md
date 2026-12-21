# Upstream inventory and recovery evidence

At [afabd11](https://github.com/REClone-ART/REClone/commit/afabd118ed022371b491bde22051a3bc7edca8fc), 22 branch tips and all 43 PR heads yielded 315 reachable commits. Main included 310. The five outside main concerned old documentation and schema acquisition. All PRs were merged. The latest main build and all four checks on PR #43 passed. The 302 Actions artifacts were schema and regression products. No published release, tag, branch, PR or artifact identified a newer TEX writer, MOT sampler or CFIL implementation.

The [replacement inventory](upstream_inventory.json) records 48 pinned trees with 10,325 blob paths and 7,501 distinct Git blob IDs. The reported earlier 10,259-path selection could not be recovered from GitHub or the shared transcript. This reconstruction uses the repository citations, the earlier 39 project pins, the texture decoder, the additional tools from the recovery request and cited related projects. It does not claim that the two sets of revisions or files are identical.

## How to verify

1. Request the recursive Git tree at each revision. Reject truncated trees. Keep blobs only. Sort by path and hash the UTF-8 concatenation of each path, a tab, the lowercase blob ID and a newline with SHA-256. Compare with `tree_index_sha256`.
2. Compute membership by Git blob ID against `git ls-tree -r afabd11`. A renamed file still counts. The 260 selected records are distinct and absent by exact content at that base. Their bytes were independently fetched and verified against the pinned tree. A path or byte comparison alone cannot establish semantic compatibility.
3. Run `python -m unittest discover -s tests/tools` to check offline identities, notices, expected duplicate exceptions and the differential manifest. No upstream module is imported into the engine or executed by this check.

## Selection and licenses

- The [REasy selection](../../third_party/references/asset_formats/file_handlers) adds 246 MIT-licensed source references under the [existing notice](../../resources/metadata/LICENSE.txt). It includes binary I/O, TEX authoring, motion curves and codecs, joint constraints, CFIL, geometry, material and shader structures, effects, GUI, audio, behavior and scene dependencies. Dependencies on the editor, Python and native modules remain outside the C++ build.
- The other 14 records are links by revision, path and blob ID. The [CHAIN editor](https://github.com/NSACloud/RE-Chain-Editor/blob/54ed5d41a6360511b4b314c80e9b459032b32688/LICENSE.GPL) and [mesh editor](https://github.com/NSACloud/RE-Mesh-Editor/blob/622daa75b41ec622c3444ecb44ef31a651692687/LICENSE.GPL) include GPL v3 notices. Keep CHAIN, CHAIN2, CLSP, MESH, MPLY, TEX, MDF and FBXSKEL code in those projects. The EFX Unified templates and Noesis plugin have no verified redistribution grant in this review. Their sources are also link-only. The manifest's license file list is an identity index, not a license determination for every nested component.
- All 75 files of the REE-Lib resource payload already matched, together with the root license, README and ignore file. Both REasy native effect references were already pinned. The full REE-Lib snapshot, shader and editor references and earlier CRC rules remain in place.

## Review after PR #44

The [supplement](upstream_inventory.json) at [2ad8646](https://github.com/REClone-ART/REClone/tree/2ad8646ebb7b4717c82d1559ba7a9c763e49f273) keeps the original 48-tree comparison intact. All 48 tree digests matched fresh recursive GitHub tree listings. All 1,111 entries in the baseline source manifest, including notices, matched their paths and Git blob IDs at those revisions. Only REFramework had a different default branch tip during this check. [Seven paths changed](https://github.com/praydog/REFramework/compare/19a0010086fe5a9d03288cfa69e88e1ccfe96ef5...d8f215acbb7c69edfe959a8c60730f6910b12e52), all outside the pinned selection.

Thirty of the 38 requested projects were already indexed. The supplement covers the other eight and six additional projects from the earlier workspace. The combined 62 pinned trees contain 11,211 blob paths and 8,034 distinct blob IDs. This is a path and identity comparison with selected source review. It does not measure ecosystem completeness. Each additional record links one inspected file by repository, revision, path and blob ID. Use the same digest procedure above for the new trees. License hints reflect GitHub detection at review time. An unknown or unclassified license remains unresolved. All 14 projects stay external.

### Avoid variant substitution

[The save editor](https://github.com/kvasszn/ree-save-editor/blob/3de477f22352fcdd2a88751e794844947f3ebae9/src/rsz/dump.rs) supplies an RSZ schema reader and a separate set of dumps. Compare the supplement's Git IDs against the [eight pinned RE_RSZ entries](../../tools/rsz/schema_manifest.json). Four match exactly. RE2 matches non-RT and RE8 matches RE8. The plain RE3 and RE7 filenames match the **RT** variants. Never infer the build from the basename alone. The [offline regression](../../tests/tools/test_recovery_inventory.py) records these matches. It does not install a schema or change automatic selection.

The CHAIN template includes a version 21 branch worth comparing against original RE2 samples. The DD2 effect template and MSG converter are comparison sources for different families. The Lua integrations, live tools and Blender wrapper rely on other software. None of the reviewed entries establishes how to compose RE2 joint driver outputs or resolves the three disputed MOT vector parameter lengths.

## Animation and shader comparison

The [targeted review](ANIMATION_SHADER_EVIDENCE.md) adds 15 REasy source files and five separately pinned data variants. The reference manifest now has 1,132 paths and 1,128 distinct blobs including notices. The earlier tree selection stays fixed. Two of its selected blobs are now present locally, bringing the overlap to 193. The [source map](animation_shader_sources.json) records the analysis boundary.
