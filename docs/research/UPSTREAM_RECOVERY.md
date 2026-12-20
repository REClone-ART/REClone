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
