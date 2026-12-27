# Inspect asset headers and metadata offline

Use the [terminal build instructions](../../README.md#requirements). After building, the CLI reads the installed tables beside the executable. It needs no network connection or original game files for the lookup examples.

## Compare REasy revisions

```sh
reclone metadata tables --revision 51336e7
reclone metadata table --revision d061841 --name motion.versions --pointer /mot/492
reclone metadata table --revision 51336e7 --name motion.versions --pointer /mot/492
reclone metadata table --revision 51336e7 --name clip.layouts --pointer /families/mot43/records/node/fields/4
reclone metadata tables --revision 51336e7 --game DMC5
reclone metadata table --revision d061841 --game DMC5 --name gui_passes --pointer /format
reclone metadata table --revision 51336e7 --game DMC5 --name gui_passes --pointer /format
```

Use the seven characters shown or the full pinned revision. Only `tables` and `table` accept `--revision`. Without it the original catalog selections still apply. The last two queries return 1 and 2, respectively. Listing and reading a variant never changes the active decoder.

The [comparison catalog](../../resources/metadata/variants.json) pairs nine shared tables and seven game-specific tables. Omit `--game` for the shared tables. For a game, use DD2 (`light_passes`), DMC5 (`gui`, `gui_passes`), ONIMUSHAWOTS (`enums`), RE4 (`enums`, `view_fields`) or SF6 (`enums`). A missing scope, unknown revision or altered file fails without fallback. Both revisions use compiled digests and local files. The [comparison notes](../research/ENGINE_COMPONENTS.md#offline-metadata) describe the differences and limits.

## Inspect game settings

```bash
reclone metadata config --game RE3
reclone metadata table --name skeletons.layouts --pointer /versions/3
reclone metadata table --name efx.playback --pointer /versions/2228526
```

`config` selects the game's character catalogs, joint rules, clip box keys, model and material options, startup settings and effect mappings when present. For RE3 it also checks the six character catalog paths and two effect paths against the legacy Ekey list using the RE3 version hints. A listed path can still be absent from a local mount. The selected effect container and family names describe file layouts. Effect playback and simulation remain open.

## Find a table

In PowerShell with a single-configuration Ninja build, run these commands from the repository root. For a multi-configuration build use `.\build\apps\cli\Release\reclone.exe`. In Linux or WSL replace `& $cli` with `./build/apps/cli/reclone`.

```powershell
$cli = '.\build\apps\cli\reclone.exe'
& $cli metadata tables
& $cli metadata tables --game RE3
& $cli metadata table --game RE3 --name sampler_states --pointer /states/AutomaticWrap
& $cli metadata table --name skeletons.roles --pointer /anchors/neck
& $cli metadata table --game MHWS --name rcol_names --pointer /001F85A5
```

The first command lists shared tables. The second lists the tables for one profile. Use the same scope for `metadata table`. A missing key fails instead of falling back to another game. `--pointer` selects a JSON Pointer within the document. Omit it for the complete JSON value. The sound index has its own command.

## Inspect a local header

```powershell
& $cli metadata identify 'D:\samples\animation.mot.78'
& $cli metadata identify 'D:\samples\collection.motlist.99'
& $cli metadata identify 'D:\samples\target.rtex.6'
```

Use paths from your own extraction. The CLI reads a bounded prefix. The [core reader](../../src/resource/game_profile.cpp) resolves inherited headers, checks the suffix version and signature, and rejects truncated records, nonzero reserved words or nonzero padding. Field offsets are relative to the start of the file. Floating-point values keep the raw bits even if the numeric value cannot be represented in JSON.

| Family | Version rules | Result |
| --- | ---: | --- |
| MOT | 11 | Motion header fields, including frame rate, and candidate games |
| MOTLIST | 11 | Collection header and candidates from the referenced MOT version |
| MOTPACK | 3 | Pack header and candidates from its MOT version |
| MOTTREE | 9 | Tree header and counts |
| JCNS | 8 | Joint constraint header and candidates |
| GUI | 1 | GUIR header shared by DMC5 and RE2 |
| JNTEXPRGRAPH | 1 | Joint expression graph header |
| RTEX | 3 | Render target dimensions, format and version-specific fields |

MOT 78 and MOTLIST 99 both list RE3 and RE Resistance. MOTTREE, JNTEXPRGRAPH and RTEX have no game lists in these layouts, so `candidates` is empty. Header recognition does not verify payloads, follow offsets or authorize writing. The [36 behavior and timeline rules](GAME_RESOURCES.md) remain available separately.

## Legacy render assets

Use a local file ending in a numeric suffix. The following names are placeholders.

```powershell
& $cli metadata identify 'C:\samples\model.mesh.1902042334'
& $cli metadata identify 'C:\samples\material.mdf2.13'
& $cli metadata identify 'C:\samples\albedo.tex.190820018'
```

| Candidate | MESH | TEX | MDF2 |
| --- | ---: | ---: | ---: |
| RE2 | 1808312334 | 10 | 10 |
| DMC5 | 1808282334 | 11 | 10 |
| RE3 and RE Resistance | 1902042334 | 190820018 | 13 |
| RE2RT and RE3RT | 2109108288 | 34 | 21 |
| RE7RT | — | — | 21 |
| RE8 | — | — | 19 |
| MHRise (Sunbreak) | — | — | 23 |
| SF6 (generated Viewer and REasy profiles) | — | — | 31 |

The [render header reader](../../src/resource/game_profile.cpp) reads the fixed header and uses the actual file length to check declared ranges. It leaves all file offsets unfollowed. The JSON `version` is the suffix. Only TEX repeats it in the header.

- Legacy MESH uses a 136-byte header with internal version `386270720`. The final eight bytes are raw data. [MESH.2109108288](RE3_RT_MODELS.md) uses 128 bytes and revision `21041600`. Both checks require a matching file size, in-range section starts and space for the name offsets. MPLY remains unsupported.
- TEX requires a 32-byte header (40 for [TEX.34](RE2_TEXTURES.md#tex34-arrays-and-companions)), positive dimensions and space for one 16-byte entry per mip and image. The report includes the numeric DXGI format and raw flags.
- For the MDF2 header routes above, the suffix selects a row width independently of the raw revision at byte 4. The material table must fit after the 16-byte header at 64 bytes per entry for versions 10 and 13, 80 for 19, 21 and 23, or 100 for 31. Header identification reports SF6 once for .31. Select the [aligned Viewer](CLI.md#inspect-generated-sf6-viewer-materials) or [packed REasy](CLI.md#inspect-packed-sf6-reasy-materials) convention explicitly. The [additional packed profiles](CLI.md#inspect-packed-materials-across-games) require a profile even to select a row width for .51. They are available through `asset materials` and leave this header catalog unchanged.

These [rules](../research/ENGINE_SOURCE_SELECTION.md#legacy-asset-profiles-and-remaining-dependencies) have generated positive and negative tests. See [sample checks](../research/ASSET_VALIDATION.md#native-results) for the subset with original files. Header recognition cannot establish correct vertex data, mip contents or material bindings.

## Resolve motion, rendering and sound references

```powershell
& $cli metadata motion --game RE3
& $cli metadata render --game RE3 --pass ADeferredSkinning
& $cli metadata render --game RE3 --pass DeferredLight
& $cli metadata sound --game RE3 --source 100006688
```

- **Motion** returns the matching MOT encodings, MOTLIST and MOTPACK associations, recorded controllers and available sequence tracks. Derived families replace the rules together and override key codes individually. A shared version does not grant another game's sequence tracks.
- **Rendering** looks up each sampler by exact name in the same game. An unlisted name has a null state. RE3's `AutomaticWrap` uses anisotropy 16. A lighting descriptor such as `DeferredLight` can exist without a corresponding stage binding. The CLI never invents a stage.
- **Sound** locates a decimal unsigned 32-bit source ID in `source_events` and resolves the indices in order through `source_event_records`. The RE3 example maps to bank `pl2000_se` and event `493600929`. An absent ID returns `found: false`. Omit `--source` to read counts. The [C++ reader](../../src/resource/sound_index.cpp) verifies a single gzip member and the pinned decompressed size. It caps compressed and expanded bytes at 32 and 160 MiB and uses SAX parsing to avoid building an entire JSON tree.

These commands inspect metadata. They do not play motion or sound, execute shaders or instantiate a GUI.

## Inspect RE3 rendering inputs

The [C++ render profile](../../include/reclone/render/re3_render_profile.hpp) reads the four offline tables for RE3 non-RT resource version `1905100741`. The two additional render options are specific to `RE3`.

```powershell
& $cli metadata render --game RE3 --pass DeferredLight --texture NRMR --rgb 3,20,127
& $cli metadata table --game RE3 --name texture_kinds --pointer /kinds/ALBM
& $cli metadata table --game RE3 --name surface_outputs --pointer /targets/2
& $cli metadata table --game RE3 --name display_response --pointer /levels/b/127
& $cli metadata table --game RE3 --name sss_profiles --pointer /bake
```

- `--texture` selects one of 28 exact codes. `NRMR` stores normal data in RGB and roughness in alpha. The report leaves unknown channel layouts null.
- `--rgb` takes three decimal bytes. It indexes the red, green and blue response curves separately. The example returns `[0.001630178, 0.012214785, 0.384178705]`. Values may exceed 1.
- `DeferredLight` links three G-buffer reads to their named surface slots. G-buffer and forward targets can reuse indices. The reader matches purpose, index and read alias and leaves missing blend formats null.
- The subsurface scattering table describes 32-byte records and 16 bake slots. Its record map is empty. The CLI reports zero records and leaves the referenced binary unopened.

These lookups provide metadata for rendering. They do not execute a shader or draw a frame.

## Data and review

The [asset catalog](../../resources/metadata/asset_tables.json) pins **198 files**. 73 game-specific tables and 25 shared tables use [REasy 51336e7](https://github.com/seifhassine/REasy/tree/51336e71740970d350af1a2827ce82d8bdfaf2da/resources/data) through per-file revision overrides. The other 100 use [REasy d061841](https://github.com/seifhassine/REasy/tree/d0618418a05c03bb94f766570e4a5d73adf67c2a/resources/data). The [upstream MIT notice](../../resources/metadata/LICENSE.txt) credits Battlezone. Matching used Git blob IDs after restoring upstream LF text. Compressed bytes are unchanged. The six motion files occur once each. No game binaries are included.

| Scope | Content |
| --- | --- |
| 40 shared JSON tables | Configuration, effects, GUI, HTEX, JCNS, joint expression graphs, motion, RTEX, skeleton settings and UVAR expression nodes |
| 143 game-specific JSON tables | MHWA enums, SF6 FCHAR, SpeedTree, hair strands, texture kinds, surface outputs, display response, subsurface profiles, frame clocks and constants, G-buffer order, GUI authoring and passes, lighting, meshlets, pretransform, primitives, collision names, samplers, shallow water, shell fur, render targets, view fields, decals and water meshes |
| 15 compressed JSON indexes | Sound source and event metadata for 15 profiles |

Each non-dump, non-list JSON path in the [348-file inventory](../../resources/metadata/inventory.json) is represented across the offline catalogs. File revisions remain independent. This count excludes the Vorbis codebook binary, which is outside the scope of sound index inspection. The seven bundled RSZ schemas retain their existing identities.

```bash
reclone metadata table --game RE4 --name strands --pointer /generation
reclone metadata table --game SF6 --name fchar --pointer /action_names
reclone metadata table --name skeletons.editor --pointer /mirror/tolerance
reclone metadata table --game MHWA --name enums --pointer /BigIntegerLibrary.Sign/0/name
```

The expected values are `spring`, `nBattle.ACT_ID`, `0.001` and `Positive`. MHWA is an enum-only table scope. No RSZ profile is inferred. Additional rendering tables are available for inspection. The specialized texture and display calculations remain limited to RE3 non-RT.

The [packaging rules](../../apps/cli/offline_data.cmake) combine independently pinned catalogs and preserve category paths. The executable verifies the selected bytes with compiled SHA-256 values before parsing. A replacement manifest under `--root` cannot update those values. The [CLI implementation](../../apps/cli/asset_tables.cpp) uses the existing profile keys, including `MHWS` for the MH Wilds tables.

The [native sound tests](../../tests/resource/sound_index_tests.cpp) check length limits, corruption, trailing members, bad indices and order. The [installed CLI tests](../../tests/cli/asset_table_tests.py) exercise all 47 layouts with generated binary headers, plus profile isolation and exact lookups. The [Python checks](../../tests/tools/test_asset_tables.py) verify every packaged digest, gzip length and motion association.

```bash
cmake --install build --prefix out/reclone --config Release
python3 tests/cli/asset_table_tests.py --cli out/reclone/bin/reclone
python3 -m unittest discover -s tests/tools -p test_asset_tables.py
ctest --test-dir build --output-on-failure
```

Upstream references include the [record codec](https://github.com/seifhassine/REasy/blob/d0618418a05c03bb94f766570e4a5d73adf67c2a/file_handlers/layout_codec.py), [motion rules](https://github.com/seifhassine/REasy/blob/d0618418a05c03bb94f766570e4a5d73adf67c2a/file_handlers/motion/rules.py) and [sound index](https://github.com/seifhassine/REasy/blob/d0618418a05c03bb94f766570e4a5d73adf67c2a/file_handlers/sound/indexed_sound_metadata.py).
