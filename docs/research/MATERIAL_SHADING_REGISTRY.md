# Material shading values

Select via.render.MaterialShadingType by the exact enum dataset in [material_metadata.json](material_metadata.json). The 22 repository files yield 12 distinct ordered layouts. Keep the Max sentinel in the raw mapping and exclude it from the usable count. The only name and integer pairs shared by all datasets are Standard at 0 and Decal at 1. Same counts can hide different layouts.

| Layout | Datasets | Usable values |
|---|---|---|
| S01 | dd2, re9 | 41 |
| S02 | dmc5, re2 | 12 |
| S03 | drdr, kunitsugami | 36 |
| S04 | mhrise | 23 |
| S05 | mhst3, o2, oniwots, pragmata | 40 |
| S06 | mhwa, mhws | 41 |
| S07 | re2rt, re3rt, re7rt | 22 |
| S08 | re3, reresistance | 14 |
| S09 | re4 | 33 |
| S10 | re7 | 11 |
| S11 | re8 | 20 |
| S12 | sf6 | 31 |

Keep original integer values and game identifiers on read. Convert by explicit names and validated semantics. Report unmapped values. A resolved enum alone provides no proof of actual shader execution or matching GPU bindings.
