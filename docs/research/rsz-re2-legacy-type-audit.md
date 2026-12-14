# Resident Evil 2 Legacy RSZ Schema Audit

## Status

Metadata investigation completed.
Binary representation verification pending.

## Schema provenance

- Game: Resident Evil 2 Remake
- Variant: Non-ray-tracing
- Source: alphazolam/RE_RSZ
- File: rszre2.json
- Revision: 56f45a82001a05d6fc9f6c2dc2b97f00a64acf6e
- SHA-256:
  62a7daea53b4a47636e024682c903583ba145b447a2ad96b02c51f1d7a4c96b1

## Audit statistics

| Metric | Count |
|---|---:|
| Registered classes | 51747 |
| Serialized fields | 38045 |
| Unique serialized tokens | 37 |
| Metadata combinations | 2971 |
| Previously unknown fields | 23 |
| Candidate type mismatches | 598 |
| Generic Data fields | 11268 |

## Candidate type mappings

These observations apply to the pinned schema
revision only.

They must not be interpreted as universal
RE Engine type aliases.

| Serialized token | Original type | Size | Alignment | Count |
|---|---|---:|---:|---:|
| Line | via.LineSegment | 32 | 16 | 6 |
| LineSegment | via.OBB | 80 | 16 | 9 |
| OBB | via.Plane | 16 | 16 | 1 |
| PlaneXZ | via.Point | 8 | 4 | 3 |
| Point | via.Range | 8 | 4 | 227 |
| Range | via.RangeI | 8 | 4 | 10 |
| Segment | via.Size | 8 | 4 | 5 |
| Size | via.Sphere | 16 | 16 | 1 |
| Uri | via.GameObjectRef or list thereof | 16 | 8 | 329 |
| GameObjectRef | System.Type | 8 | 8 | 7 |

## Generic Data fields

All 11268 Data fields lack original type names.

The audit identified 24 distinct metadata
combinations for the Data token.

Common size and alignment combinations:

| Size | Alignment | Count |
|---:|---:|---:|
| 1 | 1 | 5648 |
| 4 | 4 | 4514 |
| 16 | 8 | 478 |
| 16 | 16 | 341 |
| 8 | 4 | 66 |
| 8 | 8 | 57 |
| 2 | 2 | 54 |
| 16 | 4 | 49 |

Size alone does not establish semantic type.

Data fields must remain unresolved or opaque
until their binary representation is verified.

## Working hypothesis

The observed mappings suggest a possible
historical field type enumeration mismatch.

The exact cause has not been established.

Further research must compare metadata dump
revisions, game versions and binary fixtures.

## REClone implementation requirements

1. Preserve original serialized type tokens.
2. Preserve original engine type names.
3. Preserve field sizes and alignment.
4. Preserve native and array flags.
5. Introduce explicit schema source profiles.
6. Separate reported and resolved field types.
7. Do not apply global type aliases.
8. Keep ambiguous fields unresolved.
9. Verify binary layouts using real fixtures.
10. Maintain lossless metadata ingestion.

## Research references

- https://github.com/alphazolam/RE_RSZ
- https://github.com/alphazolam/RE_RSZ/blob/main/RE_RSZ.bt
- https://github.com/praydog/REFramework
- https://github.com/kagenocookie/RE-Engine-Lib
- https://github.com/kagenocookie/REE-Lib-Resources
- https://github.com/seifhassine/REasy

## Validation evidence

REClone Pull Request:
https://github.com/REClone-ART/REClone/pull/14

GitHub Actions:
https://github.com/REClone-ART/REClone/actions/runs/49279208509

## Next development stage

Introduce schema provenance and type resolution
profiles before implementing binary field
deserialization.
