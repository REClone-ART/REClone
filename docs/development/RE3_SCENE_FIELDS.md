# Read RE3 scene field values

Use `--fields` to read stored values from a non-RT RE3 SCN.20 file with an RSZ v16 payload. The C++ reader uses the [bundled REasy metadata](OFFLINE_METADATA.md) offline. It leaves the scene unchanged. Omitting both `--fields` and `--graph` keeps the existing [table inspection](RE3_SCENES.md).

## Reconstruct a hierarchy

```bash
reclone scene inspect sample.scn.20 --profile re3-legacy --graph
reclone resource inspect sample.scn.20 --profile re3-legacy --stm /path/to/stm --scene --graph
```

`--graph` runs the same schema and field checks as `--fields`. Combine them to include the full byte trace. The [native graph](../../include/reclone/scene/scene_graph.hpp) preserves folder and object slots, component instance IDs, camera values, prefab indices and repeated non-null instance edges. Each edge carries the source instance, field ordinal and element. External rows refer to the scene's UserData table. The mounted command also resolves nonempty Resource fields against the open catalog without reading target payloads. Missing paths remain visible.

Transforms use row vectors and normalized XYZW quaternions. Local matrices multiply scale, rotation and translation in that order. Translation occupies indices 12 through 14. Call `update_transforms()` after changing local values. Folders use the scene origin. When an object parent requires a joint binding, absolute scaling or an unavailable parent matrix, the child keeps its local values and reports a null world matrix with a reason. The graph does not instantiate prefabs, run scripts or render frames. Generated scenes exercise this path. Validation against a build-identified game scene remains open.

## Inspect a local scene

After [building REClone](../../README.md#requirements), point PowerShell at an extracted scene. For a Ninja build, remove `Release\` from the executable path.

```powershell
$cli = '.\build\apps\cli\Release\reclone.exe'
$scenes = 'D:\RETOOL\re_chunk_000\natives\stm\escape\scene\location\clocktower'
$report = & $cli scene inspect "$scenes\aimap.scn.20" --profile re3-legacy --fields | ConvertFrom-Json
$report.rsz.field_trace
$report.rsz.instances | Where-Object reasy_name -eq 'via.Transform' |
    ForEach-Object { $_.fields | Select-Object ordinal, name, value, file_offset }
```

With a [mounted resource](RESOURCE_MOUNTS.md), use a path relative to the STM root. The same report appears under `inspection`. Replace `--stm /path/to/natives/stm` with `--pak /path/to/archive.pak` for a supported archive.

```bash
./build/apps/cli/reclone resource inspect escape/scene/location/clocktower/aimap.scn.20 \
    --profile re3-legacy --stm /path/to/natives/stm --scene --fields
```

## Try a generated scene

Run from the repository root in Linux or WSL. This writes an [independently packed example](../../tests/cli/scene_field_tests.py) to a fresh directory.

```bash
mkdir -p validation
demo=$(mktemp -d validation/fields.XXXXXX)
PYTHONPATH=tests/cli python3 - "$demo" <<'PY'
from pathlib import Path
import sys
from scene_field_tests import field_scene
Path(sys.argv[1], "sample.scn.20").write_bytes(field_scene())
PY
cli=./build/apps/cli/reclone
"$cli" scene inspect "$demo/sample.scn.20" --profile re3-legacy --fields
```

The example has 70 fields, 73 scalar or array values and 39 alignment bytes in a 420-byte payload. Check `rsz.instances[i].fields[j]` against these expected values.

| Instance | Class | Ordinal | Field | Value | Payload offset |
| ---: | --- | ---: | --- | --- | ---: |
| 3 | via.Transform | 0 | Position | `[4, -7, 1.5]` | 64 |
| 4 | via.Camera | 0 | FOV | `63.5` | 128 |
| 5 | via.render.ToneMapping | 20 | EchoPrevRate | `0.125` | 236 |
| 5 | via.render.ToneMapping | 24 | EchoPrevRate | `0.875` | 252 |

Names can repeat. Keep the instance index, field ordinal and element index together. Array fields report the count word and ordered `elements`. Every scalar, count and element carries its `size`, `file_offset`, `rsz_offset`, `payload_offset`, original `raw_hex` and preceding `gap_hex`. The last two preserve padding, signed zero, non-finite float encodings and unused vector lanes. JSON represents non-finite numbers as `null`.

## Verify a folder privately

The [folder audit](../../tools/rsz/validate_re3_scenes.py) checks file hashes before and after each read. A [Python verifier](../../tools/rsz/check_scene_fields.py) checks the source schema digest, reconstructs the cursor from the binary headers, then compares each identity, span, value and reference target to the C++ report. Run it from the checkout. The summary contains relative paths, digests, counts and errors. Keep the report and scene files private.

```powershell
New-Item -ItemType Directory -Force validation | Out-Null
python tools/rsz/validate_re3_scenes.py "$scenes" --cli "$cli" --fields > validation/scene-fields.json
```

Look at `failed`, `totals.verified_field_traces`, `totals.empty_scenes` and `totals.opaque_count`. A scene without non-null instances or payload is counted separately and cannot demonstrate a successful decode. Zero counts may be absent. Any failed file or an empty directory gives a nonzero exit status. The [48-scene study](../research/RE3_SCENE_EVIDENCE.md#private-field-verification) verified 44 field traces and identified four empty scenes. The game build remains unidentified.

## Decoding rules and limits

- The CLI verifies the bundled schema digests and requires every non-null type ID and CRC to match RE3 non-RT while excluding RT. `--fields` includes `--bundled`. The separate CLI `--catalog` comparison cannot select a field layout. Exit 3 returns the structural report with `fields_decoded` false for ambiguous, missing, mixed or RT-only evidence.
- The [C++ reader](../../src/scene/re3_scene_fields.cpp) walks schema order in instance order. Absolute file positions determine alignment. A four-byte array count aligns to four. Each element uses its descriptor alignment. A zero count consumes no element padding. String and resource fields use a four-byte UTF-16LE unit count, including the final zero when present.
- Supported values include booleans, integers, floats, vectors, quaternions, matrices, ranges, byte colors, text and identifiers. Object and UserData indices retain nulls, repeated targets, target class and available inheritance evidence. External UserData has no inline fields. Referenced files stay closed.
- The reader retains known fixed-width data such as bounding volumes as `opaque` with the original bytes. `fields_decoded` means the trace consumed the entire payload. Check `opaque_count` for values without a semantic interpretation. Uncertain extents, invalid indices, truncated data, malformed strings and unexplained tail bytes stop decoding. Exit 1 reports an error on standard error with available field and byte positions. Invalid options return 2.
- The 64 MiB input budget also applies here. A trace allows 65,536 field descriptors, 131,072 values, 65,536 elements per array and 65,536 UTF-16 units per string, up to 2,097,152 field string units per scene.

## Test coverage

[Native tests](../../tests/scene/re3_scene_fields_tests.cpp) exercise all 16 alignment residues, truncated prefixes, unsupported layouts and invalid references. CLI tests compare direct, STM and PAK reads and change one camera value. Run the broader generated inventory with the Release executable.

```bash
python3 tests/cli/scene_field_inventory.py --cli ./build/apps/cli/reclone
```

The inventory covers 13,258 classes with 48,267 descriptors and 50,734 generated values, including 449 opaque values. It lists eight excluded classes with nested structures, a malformed quaternion token or a four-byte U64 declaration. This exercise checks agreement between implementations using the same metadata. A known field difference on an identified retail build is still needed to verify game-specific behavior.

The layout review used [REasy's RSZ reader](https://github.com/seifhassine/REasy/blob/51336e71740970d350af1a2827ce82d8bdfaf2da/file_handlers/rsz/rsz_file.py) and [REE-Lib's instance reader](https://github.com/kagenocookie/RE-Engine-Lib/blob/b207aebb3fd29b5c39096ca69ff5691bc8bdd2f9/REE-Lib/RszFile/RszInstance.cs#L136-L175). The [public API](../../include/reclone/scene/re3_scene_fields.hpp) accepts a validated scene and authenticated registry. It provides observations for future object reconstruction. Editing, rendering and running a scene remain separate work.
