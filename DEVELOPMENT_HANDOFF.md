# Development handoff

Branch `feature/asset-roundtrip-and-motion` starts at [afabd11](https://github.com/REClone-ART/REClone/commit/afabd118ed022371b491bde22051a3bc7edca8fc), the merge of PR #43. No private inputs belong in the repository. Each linked commit lists its exact changed files. Build with the README commands and run both CTest and `python -m unittest discover -s tests/tools`.

## Upstream verification

[7217c40](https://github.com/REClone-ART/REClone/commit/7217c40fbfeb5fbd818851530eb567e13872d08d) adds the [reconstructed audit](docs/research/UPSTREAM_RECOVERY.md), repository and file manifests, 246 MIT references under `third_party/references/asset_formats` and an inventory test. Fourteen additional layout sources remain external. Release build, 31 CTest targets and 192 Python tests passed. Byte identity does not demonstrate runtime behavior.

Next task is to implement the missing TEX surface reader and canonical writer, then sample MOT.78 and resolve CFIL version differences. Keep unverified revisions and layouts separate from the strict readers.
