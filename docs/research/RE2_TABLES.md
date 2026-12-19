# Check legacy RE2 container tables

Run the [offline checker](../../tools/rsz/check_re2_tables.py) from a source checkout with Python 3 and your own local samples. Keep samples outside the repository. This example uses placeholder paths.

```powershell
python tools/rsz/check_re2_tables.py C:\samples\one.scn.19 C:\samples\two.pfb.16 C:\samples\three.wcc.2 C:\samples\four.uvar.2
```

The checker reads regular files up to 64 MiB each, limits nesting to 16 levels below the root and counts identical contents once per format. It accepts a download copy number such as `example.scn (1).19`. A failed check reports the input number, exits with an error and emits no partial totals. The command writes no game data and prints aggregate counts only.

The [82-entry RE2 version map](../../resources/format_profiles/re2/file_extensions.json) comes from [REE-Lib-Resources](https://github.com/kagenocookie/REE-Lib-Resources/blob/3f14ace91dff014b3767f124e5c67212e35c02e1/re2/file_extensions.json) under the [existing MIT notice](../../resources/format_profiles/LICENSE). Its [pin](../../resources/format_profiles/re2/manifest.json) is separate from the installed RE3 profile. The checker verifies the map and the bundled RE2 schema by SHA-256. The Ekey [RE2 dictionary](../../resources/metadata/path_lists/RE2_STM_Release.list) agrees on all four suffixes. WCC.2 and UVAR.2 also occur in RE3.

## Manager CRC compatibility

The checker accepts one additional CRC each for `MainFlowManager`, `NetworkManager` and `RogueManager` in the outer RSZ v8 table of SCN.19 and PFB.16 files. The [compatibility table](../../tools/rsz/re2_manager_crcs.json) records each type ID, full class name, original schema CRC and observed alternate CRC. The checker verifies the first three against the pinned RE2 schema. The original CRC remains valid. Embedded blocks and WCC files still require the original CRC.

The report includes `compatible_manager_records` only when an alternate matched. A private scene and eight prefabs contained 13,506 instance records across 276 blocks. Each manager matched twice, once in the scene and once in its owning prefab. A separate field comparison agreed on the manager values and reference targets after resolving file-local indices. The checker validates table identities only. Other CRC mismatches, including the observed `ContextSteam` variant, remain errors.

## Resource paths

The checker reads UTF-16 resource entries from the scene offset table and inline prefab strings. It normalizes ASCII case and separators, prefixes `natives/x64/` and adds a version from the RE2 map for a known unversioned extension. It checks each resulting candidate against the SHA-256 verified [Ekey list](../../resources/metadata/ekey.json). Non-ASCII names and absent candidates count as unlisted. No extracted name is opened as a file. Each path is limited to 4,096 UTF-16 units including the terminator, with a 64 MiB total scan budget per input.

All 59 sampled resource entries matched the dictionary, including eight MESH and eight MDF2 candidates. This establishes name coverage only. It cannot prove file availability, asset bindings or payload validity.

## What was checked

| Input | Structural evidence |
| --- | --- |
| [SCN.19](../../third_party/references/serialization/REE-Lib/RszFile/ScnFile.cs) | 64-byte header, user count before prefab count, outer table ranges and RSZ offset at byte 56 |
| [PFB.16](../../third_party/references/serialization/REE-Lib/RszFile/PfbFile.cs) | 40-byte header, object and reference extents, inline UTF-16 resource terminators and RSZ offset at byte 32 |
| WCC.2 | The tested variant starts directly with RSZ v8. Other possible wrappers are unsupported. |
| [RSZ v8](../../third_party/references/serialization/REE-Lib/RszFile/RSZFile.cs) | Relative offsets, object indexes, null slot, instance type IDs and CRCs, child owner and bounds for 24-byte embedded user data records |
| [UVAR.2](../../third_party/references/serialization/REE-Lib/RszFile/UVarFile.cs) | [Independent layout](../../third_party/references/binary_layouts/RE_Engine_UVAR.bt), 56-byte header, 48-byte variable records, child extents, GUID and name-hash index permutations and their record targets |

A private sample check covered nine scenes, one prefab, one distinct WCC and two UVAR files. One duplicate WCC was excluded. The 11 outer RSZ blocks contained six embedded blocks. All 1,057 non-null instance records matched the legacy RE2 schema, including 44 nested records. As a negative control the RE2 RT schema disagreed on 907 CRCs. The two UVAR roots and 141 embedded blocks contained 4,093 variable records.

These checks cover the sampled layouts and supported table order. They do not decode field payloads, execute variable expressions, validate every string or establish full game compatibility. The native RE3 SCN.20 reader remains separate. Only generated test data is used in [automated tests](../../tests/tools/test_re2_tables.py).
