# Offline metadata

REClone can inspect a class and match scene type IDs without downloading a catalog or running REasy. The C++ core resolves scene roles, the first available default alias and a single level of prefab rule inheritance. These are inspection hints. The [scene field reader](RE3_SCENE_FIELDS.md) and [game-rank reader](RE3_RANK_FIELDS.md) use the verified RE3 schema to read stored values.

The separate [game resource catalog](GAME_RESOURCES.md) adds header identification, rendering inputs, behavior and timeline rules and enum lookups for 21 game profiles.

## Quick check

Follow the [terminal build steps](../../README.md#requirements). Run from the repository root in Linux or WSL.

```bash
cli=./build/apps/cli/reclone
"$cli" metadata inspect --game RE3 --class via.Transform
"$cli" metadata inspect --game RE3 --class via.render.ToneMapping
"$cli" metadata inspect --game RE3 --enum offline.OptionManager.GraphicsPresetType
"$cli" metadata inspect --game RE3 --class offline.enemy.em0100.Em0100Param
"$cli" metadata inspect --game RE3RT
```

Look for `EchoPrevRate` at zero-based ordinals 20 and 24. Both must survive. In RE3, the folder startup role resolves to `Standby` at index 4. Rotation and scale hints for `via.Transform` use ordinals 1 and 2. A missing or ambiguous field has no selected ordinal. The spawner example inherits the `montages` record from `offline.enemy.em0000.Em0000Param`. Paths in prefab rules remain inert.

The build places the selected data under `resources/metadata` beside the executable. When upgrading, rebuild and install into a fresh directory. An explicit metadata root must point to the directory containing the catalogs, schemas and `path_lists/`. To stage a local installation, run `cmake --install build --prefix out/reclone --config Release`. Keep `bin/resources` with the executable and retain the license files. System runtime libraries may still be required. `metadata inspect --root <dir>` overrides the resource directory for that command only. The compiled manifest supplies the expected digests even when a local manifest differs.

## Using real resources

Select the profile explicitly. Replace the sample paths with paths from a permitted local extraction.

```bash
stm=/mnt/d/RETOOL/re_chunk_000/natives/stm
scn=escape/scene/location/clocktower/aimap.scn.20
"$cli" scene inspect "$stm/$scn" --profile re3-legacy --bundled
"$cli" resource inspect "$scn" --stm "$stm" --profile re3-legacy --scene --bundled
"$cli" resource list --pak /path/to/archive.pak --profile re3-legacy --bundled-names --limit 10
"$cli" user inspect "$stm/escape/userdata/system/gamerankparameterdata.user.2" --profile re3-legacy --bundled-rank --json
```

With a native single-configuration Windows build, the scene command in PowerShell is

```powershell
$cli = ".\build\apps\cli\reclone.exe"
& $cli scene inspect "D:\RETOOL\re_chunk_000\natives\stm\escape\scene\location\clocktower\aimap.scn.20" --profile re3-legacy --bundled
```

- `--bundled` compares all non-null scene instances against the bundled RE3 and RE3RT inventories. Only a complete, unambiguous non-RT candidate can supply class labels. The alternate RT inventory can veto a match. Exit code 3 includes a structural report when evidence is empty, mixed, ambiguous or RT-only. The optional [four-snapshot check](RE3_SCENES.md) remains separate under `--catalog`.
- `--fields` includes the bundled scene comparison and reads the ordered field payload for a matching non-RT scene.
- `--bundled-names` passes the selected [Ekey profile](RESOURCE_MOUNTS.md#choose-the-native-root) to the existing archive index. Paths remain candidates. Use `--names <file>` separately for another list. [Archive limits](RESOURCE_MOUNTS.md) still apply.
- `--bundled-rank` uses the same fixed SHA-256 and layout checks as `--rank-fields`. A private game-rank sample yielded `RankLimit` 20 at absolute offset 2,008. The synthetic regression fixture deliberately uses 19. [Export and restoration](RE3_RANK_EXPORT.md) retain their explicit schema and original-digest requirements.

## Compatibility and provenance

The [inventory](../../resources/metadata/inventory.json) covers all 348 files in [REasy resources/data at 51336e7](https://github.com/seifhassine/REasy/tree/51336e71740970d350af1a2827ce82d8bdfaf2da/resources/data). The [scene and schema manifest](../../resources/metadata/manifest.json) selects 16 data files. Five are existing schema blobs from [REClone at 690b5e8](https://github.com/REClone-ART/REClone/tree/690b5e8bc38c2d46da2c3d736b32d2dfb44f53d3/resources/reeasy/schemas). Two additional schemas preserve the RE7 and RE7RT uploads. Nine other files retain upstream bytes. [MIT notice](../../resources/metadata/LICENSE.txt) © 2025 Battlezone. See [credits](https://github.com/seifhassine/REasy/blob/51336e71740970d350af1a2827ce82d8bdfaf2da/readme.md#credits) and [name policy](https://github.com/seifhassine/REasy/blob/51336e71740970d350af1a2827ce82d8bdfaf2da/TRADEMARKS.md).

### Schema comparison

Compare parsed records by class ID after excluding the metadata header. Count each differing definition once. Type and CRC columns count classes with different ordered type tokens or CRC values. A formatting change alone does not affect these columns.

| Game key | Classes | Changed definitions | Type differences | CRC differences | Digest against upstream |
| --- | ---: | ---: | ---: | ---: | --- |
| RE3 | 81,952 | 0 | 0 | 0 | Exact |
| RE3RT | 88,437 | 246 | 219 | 1 | Alternate |
| RE2 | 56,763 | 1,789 | 4 | 0 | Alternate |
| RE2RT | 80,239 | 310 | 46 | 0 | Alternate |
| DMC5 | 62,970 | 199 | 4 | 1 | Alternate |
| RE7 | 48,451 | 0 | 0 | 0 | Alternate, CRLF only |
| RE7RT | 79,447 | 1,492 | 122 | 0 | Alternate |

Each pair had equal sets of class IDs and equal ordered size, alignment and array declarations. These properties alone cannot establish binary compatibility. For example, RE3RT `offline.OptionManager` has CRC `40cb3143` upstream and `319f47a9` in the bundled file. The independent [research catalog](METADATA_CATALOG.md) still requires its original exact hashes. Neither producer's field corrections are applied.

The [asset table snapshot at d061841](https://github.com/seifhassine/REasy/tree/d0618418a05c03bb94f766570e4a5d73adf67c2a/resources/data/dumps) provides an additional provenance check. After converting CRLF to LF, the bundled DMC5, RE2, RE2RT, RE3RT and RE7RT schemas match its Git blob IDs. RE3 differs at this revision. The [regression test](../../tests/tools/test_asset_tables.py) checks those identities. This comparison does not change any original blob, runtime digest, alternate status or decoding permission.

### Data selection

| Data | Current use |
| --- | --- |
| [Scene fields](../../resources/metadata/scene_fields.json) | Return the selected game row. RE3 has 29 populated roles and five null entries. Bind six roles to explicit owners. A label occurring anywhere in a dump cannot establish field ownership. |
| [Default aliases](../../resources/metadata/rsz_instance_defaults.json) | Keep eight typed suggestions for GameObject, Folder and Transform. Never fill gaps in serialized data. |
| [Prefab rules](../../resources/metadata/spawned_prefabs.json) | Resolve same-game `like` records with a shallow overlay. RE3 has 13 rules. PFB loading and instantiation are separate work. |
| [RE3 enums](../../resources/metadata/enums/re3_enums.json) and [Ekey names](../../resources/metadata/ekey.json) | Keep all 3,350 enum tables separate from the [REE-Lib cache](RE3_REFERENCES.md). Supply 40,405 RE3 legacy resource candidates. |
| [Wrinkle tables](../../resources/metadata/wrinkle/) | Validate the game, resource version, target and bytes. RE2RT and RE3RT both specify `2109101635` and target 3. RE7RT has a wrinkle table. RE7 and DMC5 have no bundled wrinkle table. Program names describe shader references. No shaders are executed. |

The five supplied wrinkle tables match the upstream files after CRLF normalization. Runtime byte verification remains exact. The C++ behavior follows REasy's [scene field generator](https://github.com/seifhassine/REasy/blob/51336e71740970d350af1a2827ce82d8bdfaf2da/tools/scene_fields_catalog.py), [default selection](https://github.com/seifhassine/REasy/blob/51336e71740970d350af1a2827ce82d8bdfaf2da/file_handlers/rsz/utils/rsz_instance_defaults.py) and [spawner rules](https://github.com/seifhassine/REasy/blob/51336e71740970d350af1a2827ce82d8bdfaf2da/file_handlers/rsz/spawn_rules.py). Scene lookup folds ASCII case. REClone refuses to silently choose between repeated labels.

### Comparing another local data folder

```bash
python3 tools/rsz/audit_reasy_data.py /path/to/REasy/resources/data
```

The optional audit reads files in place. It prints counts and relative names of missing, extra or changed files. Exit 0 means every payload matches. Exit 3 flags differences, including an unexpanded Git LFS pointer. The MHWA archive entry is a 134-byte pointer to 114,505,384 bytes. The pointer and payload have separate digests. Nothing is imported or uploaded by the audit.

## Review and validation

The following commit titles describe the changes. Each link opens the complete file or directory.

1. **Pin offline REasy resources and distinguish the five bundled schemas** adds the [data directory](../../resources/metadata/) and [local audit](../../tools/rsz/audit_reasy_data.py). The five existing dumps remain byte-identical.
2. **Resolve scene roles, defaults and prefab hints in native C++** adds the [public API](../../include/reclone/scene/scene_metadata.hpp), [implementation](../../src/scene/scene_metadata.cpp), [core build entry](../../src/CMakeLists.txt), [offline command](../../apps/cli/offline_data.cpp), [header](../../apps/cli/offline_data.hpp), [packaging](../../apps/cli/offline_data.cmake), [CLI target](../../apps/cli/CMakeLists.txt) and [dispatch](../../apps/cli/main.cpp).
3. **Use verified offline data for RE3 scenes, rank fields and resource names** connects the [scene inspector](../../apps/cli/scene_inspector.cpp), [scene API](../../apps/cli/scene_inspector.hpp), [USER inspector](../../apps/cli/user_inspector.cpp), [catalog comparison](../../apps/cli/user_io.cpp), [pin API](../../apps/cli/user_io.hpp), [mount command](../../apps/cli/resource_command.cpp), [resource catalog](../../src/resource/catalog.cpp) and [catalog API](../../include/reclone/resource/catalog.hpp).
4. **Test offline profiles and distinguish Git LFS pointers from usable dumps** adds [native tests](../../tests/scene/scene_metadata_tests.cpp), [CLI controls](../../tests/cli/offline_data_tests.py), [inventory checks](../../tests/tools/test_offline_data.py) and [test registration](../../tests/CMakeLists.txt).
5. **Carry schema provenance through scene comparisons** keeps alternate snapshots from providing labels. See the [pin checks](../../apps/cli/user_io.cpp) and [bundled selector](../../apps/cli/offline_data.cpp).
6. **Shorten the README and document offline compatibility** moves commands to the [CLI guide](CLI.md), moves the backlog to the [roadmap](DEVELOPMENT_ROADMAP.md) and records [private aggregate checks](../research/RE3_SCENE_EVIDENCE.md) separately from CI.

Run CTest and the Python suite from the [build guide](../../README.md#requirements). For an independent package check, run `python3 tests/cli/offline_data_tests.py --cli out/reclone/bin/reclone` after installation. No game files are required. The [scene field tests](RE3_SCENE_FIELDS.md#test-coverage) check boundaries, alignment and gaps. Scene writing remains open.
