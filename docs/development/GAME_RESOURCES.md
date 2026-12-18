# Identify resource headers and inspect game metadata

REClone can narrow down game candidates from a versioned behavior or timeline file. It can also look up enum values, rendering inputs, behavior defaults and timeline rules without a network connection. These commands are read-only.

## Quick start

After [building REClone](../../README.md#requirements), run these commands from the repository root in PowerShell. For Ninja use `.\build\apps\cli\reclone.exe`. For Linux or WSL use `./build/apps/cli/reclone` in place of `& $cli`.

```powershell
$cli = '.\build\apps\cli\Release\reclone.exe'
& $cli metadata games
& $cli metadata identify --resource-version 1905100741
& $cli metadata inspect --game RE4 --enum chainsaw.PlayerCommonParamUserData.Interaction.InteractionState
& $cli metadata behavior --game RE3 --class offline.FigureMotionChangeAction
& $cli metadata clip --game RE3 --class via.motion.CppSampleTracks
$pass = & $cli metadata render --game RE3 --pass ADeferredSkinning | ConvertFrom-Json
$pass.stages.'dxbc-container'.vertex.layouts | Select-Object buffer, byte_size
```

The example resource version matches **RE3 and RE Resistance**. A resource version alone cannot establish the game or retail build. Pick an explicit game key from `metadata games` when requesting a lookup. The RE3 example has four vertex buffers named `SceneInfo`, `RootConstant`, `EnvironmentInfo` and `World`.

## Check a file header

Use the original filename ending in `.type.version`. Replace the illustrative paths with local files.

```bash
./build/apps/cli/reclone metadata identify /path/to/scene.clip.34
./build/apps/cli/reclone metadata identify /path/to/action.bhvt.34
```

For behavior and timeline resources, the [header reader](../../src/resource/game_profile.cpp) uses the first eight bytes and checks the file length against the selected layout. For an additional 47 motion, constraint, GUI and render target rules, see the [asset header guide](ASSET_TABLES.md). It uses the suffix, signature and version word when present. A BHVT or FSMv2 header has a tree ID in the second word, so the version comes from the suffix alone. A CLIP v34 header needs at least 152 bytes and matches RE3 and RE Resistance. A BHVT v34 header needs at least 152 bytes and maps to RE3 in these tables.

Supported suffix families are `clip`, `bhvt`, `fsmv2`, `fsm`, `motfsm`, `motfsm2` and `tmlfsm2`. Timeline FSM candidates must occur in both the tree and timeline profiles. An unknown layout, signature mismatch, inconsistent version or short header fails. A successful result identifies compatible header rules only. The reader does not parse the remaining payload, detect installed games or authorize editing.

## What the tables supply

| Tables | C++ use |
| --- | --- |
| 21 enum files | `metadata inspect --game <key> --enum <name>` returns named values. The files contain 106,714 enum definitions counted across profiles. Seven profiles also have [bundled RSZ schemas](OFFLINE_METADATA.md). |
| 20 engine input files | `metadata render --game <key>` reports layout and pass counts. Add `--pass <name>` for stage-specific buffer layouts, resource bindings and material names under each backend. |
| 14 draw rule files, six draw order files and one RE4 effect mesh file | The rendering report includes the available rules for that exact game and resource version. The engine does not execute shaders or draw a frame here. |
| Five behavior files | Header layouts and versions, class-specific constructor defaults and static or refused listings. A missing constructor row yields `null`. Absence from the refusal list cannot prove that a class can be constructed. |
| Six timeline files | CLIP layouts, versions, player rules, property types, interpolation definitions, optional class attributes and dialogue tracks where available. |

## Source and verification

The [game catalog](../../resources/metadata/game_resources.json) pins 73 JSON tables to [REasy at d061841](https://github.com/seifhassine/REasy/tree/d0618418a05c03bb94f766570e4a5d73adf67c2a/resources/data) under its [MIT license](../../resources/metadata/LICENSE.txt). The import restored upstream LF line endings and matched each Git blob by content. Keeping source subdirectories separates identical filenames such as `bhvt/layouts.json` and `clip/layouts.json`.

Six files differ from the [other snapshot](../../resources/metadata/inventory.json). They are the behavior constructors, both layout files and the Onimusha WotS, RE4 and SF6 enum tables. The game and scene catalogs share only the byte-identical RE3 enum file. Existing scene and USER schema pins remain unchanged.

CMake packages the union of the scene, game and asset manifests. The compiled catalogs determine filenames, lengths and SHA-256 digests. The CLI verifies the bytes before parsing. Use `--root <dir>` on a file lookup to select another resource directory with the same pinned bytes. Keep the executable and its `resources` folder together.

```bash
ctest --test-dir build -R reclone_game_resource_tests --output-on-failure
python3 -m unittest discover -s tests/tools -p test_game_resources.py
```

The [CLI tests](../../tests/cli/game_resources_tests.py) exercise all 36 version rules with generated headers. The [data checks](../../tests/tools/test_game_resources.py) verify all files, game associations and pass indices. Retail behavior graphs, animation playback and rendered output require separate validation.
