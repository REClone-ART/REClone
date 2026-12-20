# Collision filters

The [reader and writer](../../src/resource/cfil.cpp) require both the little-endian `CFIL` magic and a supported external suffix. No in-band version distinguishes the layouts. The CLI writes to new destinations only. It compares a freshly parsed and serialized copy before publishing. Mask indices are zero-based.

```sh
reclone cfil create first.cfil.3 7 11 12
reclone cfil edit first.cfil.3 mask:1 13 changed.cfil.3
reclone cfil create layer.cfil.7 00112233-4455-6677-8899-aabbccddeeff
reclone cfil inspect layer.cfil.7
reclone cfil copy layer.cfil.7 duplicate.cfil.7
```

## Version 3

Offsets 4 and 5 contain a byte-sized layer and mask count. Two reserved bytes precede the IDs at byte 8. The verified writer shape aligns nonempty masks to four bytes or stores a signed -1 for no masks. A 16-byte trailer follows. Reads retain reserved bytes, alignment bytes and the trailer. The strict reader rejects missing sentinels, truncated trailers and suffix mismatches. Creation uses zero padding. RE7 dictionary paths identify this version.

## Version 7

| Byte offset | Size | REasy | REE-Lib |
|---|---:|---|---|
| 4 | 4 | Mask count | Mask count |
| 8 | 4 | Material attribute count | Reserved |
| 12 | 4 | Status | Reserved |
| 16 | 16 | Layer GUID | Layer GUID |
| 32 | 16 | Material ID | Reserved |
| 48 | 8 | Mask array offset | Reads the offset, then consumes masks sequentially |
| 56 | 8 | Material attribute offset | End of file |

[REasy](../../third_party/references/asset_formats/file_handlers/cfil/cfil_file.py) writes two contiguous GUID arrays. [REE-Lib](../../third_party/references/serialization/REE-Lib/OtherFiles/CfilFile.cs) writes only the first and zeroes the extra fields. Both agree when masks start at 64 and the second pointer is EOF. A nonempty second array is accepted only when its explicit count and both offsets describe contiguous, disjoint, complete tables ending exactly at EOF. Ambiguous gaps, overlaps, negative counts and extra bytes fail. The status and material bytes stay opaque. The CLI edits only layer, mask or existing attribute GUIDs with standard mixed-endian GUID serialization. Its creation output uses the common subset. The native API can also construct the explicit two-table form.

[Tests](../../tests/cli/cfil.py) use independent Python struct and UUID packing. No original CFIL binary was available. These results establish agreement with the tested serialization layouts. Collision behavior and retail acceptance remain unverified.
