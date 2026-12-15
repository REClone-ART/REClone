# RSZ Extended Field Type Research

## Objective

Extend REClone's metadata type recognition while preserving
the distinction between reported serialized tokens,
semantic interpretations and verified binary layouts.

## Research baseline

The cross-game C++ schema validation introduced in PR #17
successfully loaded all eight pinned Resident Evil schemas.

The validation identified three unsupported serialized
tokens across two schema variants.

| Token | Schema | Occurrences |
|---|---|---:|
| Enum | re7-legacy | 2756 |
| Area | re4 | 2 |
| Cone | re4 | 2 |
| Total | | 2760 |

All other serialized tokens in the eight tested schemas
were recognized by the existing field type resolver.

## Pinned upstream source

Repository:

https://github.com/alphazolam/RE_RSZ

Revision:

56f45a82001a05d6fc9f6c2dc2b97f00a64acf6e

Binary template:

https://github.com/alphazolam/RE_RSZ/blob/56f45a82001a05d6fc9f6c2dc2b97f00a64acf6e/RE_RSZ.bt

## Enum

### Observed metadata

- Serialized token: Enum
- Schema: Resident Evil 7 non-ray-tracing
- Occurrences: 2756

### Upstream implementation

The pinned RE_RSZ binary template declares Enum_tid
as a serialized type identifier.

Its explicit decoding case reads an integer using a
four-byte availability check.

This provides evidence for a 32-bit integer
interpretation in that upstream implementation.

### REClone implementation decision

Introduce FieldKind::Enum as an independent
schema-level identifier.

Do not globally alias Enum to S32 or U32.

Preserve:

- Original serialized token.
- Original engine type name.
- Declared size.
- Declared alignment.
- Array flag.
- Native flag.

The underlying integer representation and enum
semantics must be verified before binary decoding.

## Area

### Observed metadata

- Serialized token: Area
- Schema: Resident Evil 4 Remake
- Occurrences: 2

### Upstream implementation

The pinned binary template declares Area_tid.

No dedicated Area_tid decoding case was identified
in the inspected template.

### REClone implementation decision

Introduce FieldKind::Area as an independent
schema-level identifier.

Do not infer a geometric structure or binary layout
from the reported token alone.

Further investigation must establish the original
type name, declared size, alignment and corresponding
binary representation.

## Cone

### Observed metadata

- Serialized token: Cone
- Schema: Resident Evil 4 Remake
- Occurrences: 2

### Upstream implementation

The pinned binary template declares Cone_tid.

No dedicated Cone_tid decoding case was identified
in the inspected template.

### REClone implementation decision

Introduce FieldKind::Cone as an independent
schema-level identifier.

Do not assume a universal cone structure, component
ordering, padding or binary size.

Further investigation must establish the original
metadata and binary representation.

## Field type system requirements

1. Append new FieldKind values without changing
   existing enumeration values.

2. Recognize the exact serialized tokens:

   - Enum
   - Area
   - Cone

3. Preserve original metadata without modification.

4. Do not assign automatic candidate corrections
   without sufficient profile-specific evidence.

5. Do not interpret upstream numeric enumeration
   positions as REClone FieldKind values.

6. Do not implement speculative binary decoders.

7. Preserve existing RE2 legacy profile behavior.

## Validation requirements

- Existing C++ regression tests must pass.
- Existing Python regression tests must pass.
- All eight pinned schemas must load successfully.
- Unknown serialized token count must become zero.
- Existing class and field baselines must remain unchanged.
- Opaque Data field counts must remain unchanged.
- Strict cross-game metadata validation must pass.

## Remaining research

Extract the complete metadata signatures for Enum,
Area and Cone from the verified schema inventories.

Investigate the original type names, sizes,
alignments and serialization flags.

Compare the evidence with additional upstream
implementations:

- RE-Engine-Lib
- REE-Lib-Resources
- REasy
- REFramework

Validate actual binary samples before implementing
field deserialization.

## Evidence

REClone pull request:

https://github.com/REClone-ART/REClone/pull/17

Successful cross-game validation:

https://github.com/REClone-ART/REClone/actions/runs/49554895386/job/152578689084

Additional research references:

https://github.com/kagenocookie/RE-Engine-Lib

https://github.com/kagenocookie/REE-Lib-Resources

https://github.com/seifhassine/REasy

https://github.com/praydog/REFramework

## Conclusion

Recognizing a serialized token is not equivalent to
understanding its binary representation.

REClone must preserve original metadata and avoid
speculative decoding until sufficient evidence exists.
