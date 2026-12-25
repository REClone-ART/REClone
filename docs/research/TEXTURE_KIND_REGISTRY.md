# Texture channel semantics

The 14 game and resource-version catalogs hold 684 entries. [The index](material_metadata.json) names the original repository blobs. Select by game, resource version, slot and observed format. Keep lanes unknown where the catalog lacks an interpretation.

| Game | Resource version | Definitions | Catalog |
|---|---|---|---|
| DD2 | 260511270 | 67 | [dd2.260511270.json](../../resources/metadata/texture_kinds/dd2.260511270.json) |
| DMC5 | 1808168797 | 50 | [dmc5.1808168797.json](../../resources/metadata/texture_kinds/dmc5.1808168797.json) |
| MHWS | 240906211 | 73 | [mhws.240906211.json](../../resources/metadata/texture_kinds/mhws.240906211.json) |
| ONIMUSHAWOTS | 260605155 | 59 | [onimushawots.260605155.json](../../resources/metadata/texture_kinds/onimushawots.260605155.json) |
| PRAGMATA | 251112995 | 42 | [pragmata.251112995.json](../../resources/metadata/texture_kinds/pragmata.251112995.json) |
| RE2 | 1808160001 | 31 | [re2.1808160001.json](../../resources/metadata/texture_kinds/re2.1808160001.json) |
| RE2RT | 2109101635 | 32 | [re2rt.2109101635.json](../../resources/metadata/texture_kinds/re2rt.2109101635.json) |
| RE3 | 1905100741 | 28 | [re3.1905100741.json](../../resources/metadata/texture_kinds/re3.1905100741.json) |
| RE3RT | 2109101635 | 28 | [re3rt.2109101635.json](../../resources/metadata/texture_kinds/re3rt.2109101635.json) |
| RE4 | 221007879 | 51 | [re4.221007879.json](../../resources/metadata/texture_kinds/re4.221007879.json) |
| RE7RT | 220128762 | 36 | [re7rt.220128762.json](../../resources/metadata/texture_kinds/re7rt.220128762.json) |
| RE8 | 2102188797 | 55 | [re8.2102188797.json](../../resources/metadata/texture_kinds/re8.2102188797.json) |
| RE9 | 251112994 | 54 | [re9.251112994.json](../../resources/metadata/texture_kinds/re9.251112994.json) |
| SF6 | 250109895 | 78 | [sf6.250109895.json](../../resources/metadata/texture_kinds/sf6.250109895.json) |

In the checked DMC5 and RE2 catalogs NRMR maps RGB to normal and A to roughness. ALBM maps RGB to base color and A to metal. ATOS alpha is specular for DMC5 and SSS for RE2. Keep the source slot and color space available to the consumer. Texture decoding, material binding, CPU preview and original shader execution have separate tests.
