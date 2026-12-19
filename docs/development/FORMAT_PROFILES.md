# Game formats and offline references

REClone can compare 1,592 filename versions across 18 game profiles. The native [format API](../../include/reclone/resource/format_versions.hpp) supplies the RE2 material dependency names and the RE3 dependency resolver. Binary readers still require the appropriate game, header, section sizes and layout checks. For example, RE2, RE3 and DMC5 can share a MESH header version while using three different filename versions.

## Inspect the installed data

Run these commands after [building](../../README.md#requirements). Each command prints JSON and leaves the input files unchanged.

```bash
reclone resource formats
reclone resource formats --game dd2
reclone reference verify --bundled
reclone reference inspect --bundled --game re2 --lookup via.Transform
reclone reference inspect --bundled --game mhrise --lookup FixRandomGenerator
```

- `resource formats` lists the exact lowercase game keys. Add `--game` to see the global and per-game entries, their corresponding `Info.Version` fields and the resulting candidate. A missing entry appears as `null`. These keys are independent of [Ekey mount names](RESOURCE_MOUNTS.md) and [REasy metadata keys](GAME_RESOURCES.md).
- `reference verify` checks all 75 installed upstream files against compiled lengths and SHA-256 values. Supply a directory instead of `--bundled` to check a local copy. The executable ignores any replacement catalog in that directory.
- `reference inspect` verifies the global table and all files in the chosen game folder before returning any result. It reports available groups only. For example, MH Rise has separate base and game effect tables. DD2 and SF6 support exact string IDs in `schema_ids`. Path lists supply line counts. A lookup returns raw matching records from every available group. Use `resource formats` for the version decision. A missing key exits with 3, invalid arguments with 2 and a verification failure with 1.
- The [RE3 command](RE3_REFERENCES.md) using `--profile re3-legacy` still checks just its five original files. No command follows URLs, applies patches, changes a schema or adds entries to Ekey dictionaries.

## Version decisions

The [global catalog](../../resources/format_profiles/global/file_extensions.json) contains 18 games. Thirteen also have individual extension tables. The current snapshot has 1,043 matching positive versions and 444 positive global hints without a per-game value. The latter are single-source hints. The caller must supply the game explicitly. Unknown games and extensions have no fallback.

**105 entries have no candidate.** The individual and global tables disagree on 88 values, including the signed SF6 `lmap` versions. Another 16 entries are zero. Within the global table itself, `oniws` lists MMTR as 260605155 in `Versions` and 260213795 in `Info`. REClone preserves the evidence without guessing a release, casting negative values to unsigned or adding a zero suffix.

| Game | Filename hints | Unresolved | Game files excluding global table |
| --- | ---: | ---: | ---: |
| dd2 | 34 | 70 | 7 |
| dmc5 | 80 | 0 | 5 |
| mhrise | 81 | 2 | 4 |
| mhsto3 | 92 | 2 | 0 |
| mhwilds | 106 | 12 | 3 |
| oni2 | 39 | 0 | 0 |
| oniws | 112 | 4 | 2 |
| pragmata | 91 | 1 | 4 |
| re2 | 82 | 0 | 5 |
| re2rt | 88 | 0 | 5 |
| re3 | 81 | 0 | 5 |
| re3rt | 85 | 0 | 4 |
| re4 | 89 | 1 | 5 |
| re7 | 72 | 0 | 5 |
| re7rt | 77 | 0 | 4 |
| re8 | 93 | 1 | 5 |
| re9 | 102 | 1 | 3 |
| sf6 | 83 | 11 | 5 |

## Physical path check

The eight bundled [Ekey dictionaries](../../resources/metadata/ekey.json) contain 359,722 paths. Comparing the numeric suffix of each file with the corresponding table gives 359,140 matches. The 582 exceptions are 580 `msg.17` and two `gcf.24` paths across RE2 and RE3 RT releases, including separate Z lists compared with the closest RT tables. For example, the regular RE2 RT list contains both `msg.17` and `msg.50397457`.

The catalog therefore supplies filename hints only. Keep explicit archive names intact. All 43,219 legacy RE2 and 40,405 legacy RE3 paths agree with the corresponding filename versions. This check compares published names and does not establish that a specific archive contains those files.

## Scope of the snapshot

The [catalog](../../resources/format_profiles/catalog.json) records all 78 Git objects from [REE-Lib-Resources](https://github.com/kagenocookie/REE-Lib-Resources/tree/3f14ace91dff014b3767f124e5c67212e35c02e1). The installation includes 70 JSON files, four path lists and the MIT notice, about 292 MB in total. The upstream README, ignore file and local setup script stay in source control. The build never runs the script. REClone reuses the existing RE2 and RE3 files and preserves their original manifests.

[Resource information](../../resources/format_profiles/resource-info.json) also contains external links and paths inside game installations. These are separate from the 78-file snapshot. The [22 REasy dump pins](../research/METADATA_VALIDATION.md) and [Ekey dictionaries](RESOURCE_MOUNTS.md) retain their own selection and download rules. The referenced REasy demo list `MHST3_DEMO_STM.list` is absent from the pinned REasy tree. No retail list is substituted. Private game dependencies such as collision definitions are outside this repository.

The [serialization references](../../third_party/references/README.md) include all 172 tracked files of RE-Engine-Lib. The 12 REasy serialization modules add a second account of the container layouts. The shared [Monster Hunter field patches](../../third_party/references/scene_binding/addons/ReachForGodot/game_config/global/rsz_patches.json) are a single review copy for Rise and Wilds.

### Schema boundaries

The DD2 [template](../../resources/format_profiles/dd2/rsz_template.json) and the [schema linked from resource-info](../../third_party/references/schema_variants/resources/data/dumps/rszdd2.json) share 150,909 class IDs. Across these, 48,417 CRC values differ. The linked schema also differs from the independently pinned REasy dump on 2,741 field lists. A matching name alone cannot select a layout.

The native research loader parsed the three additional schema inputs with the following results. Unknown field types remain unresolved. None of these files replaces a scene decoder's default schema.

| Input | Class records | Serialized fields | Unknown field types |
| --- | ---: | ---: | ---: |
| DD2 template | 175,562 | 100,671 | 30 |
| DD2 linked schema | 202,029 | 125,324 | 25 |
| SF6 schema | 214,902 | 74,478 | 302 |

```bash
reclone schema inspect resources/format_profiles/dd2/rsz_template.json --format reasy --research
reclone schema inspect third_party/references/schema_variants/resources/data/dumps/rszdd2.json --format reasy --research
reclone schema inspect resources/format_profiles/sf6/rszsf6.json --format reasy --research
```

### Binary compatibility

- [SCN.19 and SCN.20](../../tests/tools/test_serialization_references.py) both use 64-byte headers. The userdata and prefab counts change order. PFB.16 uses 40 bytes and the later PFB header uses 56. [RE2 checks](../research/RE2_TABLES.md) cover container tables, embedded RSZ and UVAR structures. The native [RE3 scene reader](RE3_SCENE_FIELDS.md) decodes a different layout.
- [REE-Lib](../../third_party/references/serialization/REE-Lib/RszFile/RSZFile.cs) models the RSZ userdata count as 64 bits for versions above 3. [REasy](../../third_party/references/asset_formats/file_handlers/rsz/rsz_file.py) splits the same bytes into a count and a reserved word. REClone preserves the upper word in its standard header. [USER.2](RE3_USER.md) also has a trailing word that needs preservation. Repeated field names retain their ordinals.
- [RE2 static geometry and materials](RE2_STATIC_MODELS.md) and [BC7 textures](RE2_TEXTURES.md) have sample-backed checks. The RE2 reader now decodes normals, tangents and two UV sets. Shader execution and scene rendering remain open. Other game profiles need version-specific samples and negative controls before payload readers can be enabled.

[Catalog tests](../../tests/tools/test_format_catalog.py) check every source object. [CLI tests](../../tests/cli/offline_data_tests.py) independently compare every compiled version with both tables. [Reference tests](../../tests/cli/reference_tests.py) exercise installed lookups, missing data and tampered files.
