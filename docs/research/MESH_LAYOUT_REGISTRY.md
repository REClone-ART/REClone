# MESH and MPLY selection

[Profiles and sources](layout_sources.json) group explicit pairs by on-disk suffix. Alternative internal values are independent candidates. Require a supported pair and a matching section layout. Keep MPLY dispatch separate.

| Suffix | Association | Internal candidates | Native API subset |
|---|---|---|---|
| 31 | RE7 demo | Open | — |
| 32 | RE7 | 352921600 | — |
| 1808282334 | DMC5 | 386270720 | L7 |
| 1808312334 | RE2 legacy | 386270720 | L4 |
| 1902042334 | RE3 legacy / Resistance | 21011200, 386270720 | L5 |
| 2005268288 | Ghosts 'n Goblins Resurrection | Open | — |
| 2008058288 | Monster Hunter Rise original | Open | — |
| 2010098288 | Capcom Arcade Stadium | Open | — |
| 2010231143 | RE:Verse beta / RE8 PS5 demo | Open | — |
| 2101050001 | RE8 | 2020091500 | — |
| 2102020001 | RE:Verse retail | Open | — |
| 2109108288 | RE2 RT / RE3 RT | 21041600 | L5 |
| 2109148288 | Monster Hunter Rise Sunbreak | 21041600, 21061800, 21091000 | — |
| 2110272984 | Capcom Arcade 2nd Stadium | Open | — |
| 220128762 | RE7 RT | 21041600 | — |
| 220301866 | Exoprimal beta | Open | — |
| 220622606 | Ghost Trick PC/console | Open | — |
| 220721329 | SF6 beta / RE8 Apple | Open | — |
| 220907984 | Exoprimal retail | Open | — |
| 221108797 | RE4 | 220822879 | — |
| 230110883 | SF6 | 220705151, 230403828 | — |
| 230612127 | Apollo Justice | Open | — |
| 230727984 | Ghost Trick Android | Open | — |
| 230914984 | RE4 Mac | Open | — |
| 231011879 | DD2 original | 230517984 | — |
| 240306278 | Kunitsu-Gami | 230727984 | — |
| 240423143 | DD2 historical update | 230517984 | — |
| 240424828 | Dead Rising Deluxe Remaster | Open | — |
| 240820143 | Monster Hunter Wilds beta | Open | — |
| 240827123 | O2 upstream identifier | 240704828, 240827123 | — |
| 241111606 | Monster Hunter Wilds | 240704828 | — |
| 250604100 | Monster Hunter Stories 3 | 250203152 | — |
| 250925211 | RE9 / Pragmata demo | 250707828, 250904410 | — |
| 251121828 | Pragmata retail | 250707828 | — |
| 251215606 | Onimusha WotS demo | 250203152 | — |
| 260209350 | Onimusha WotS retail | 250203152 | — |
| 260421070 | DD2 updated | 251205828 | — |

## Legacy subset

Read little-endian magic, internal u32, declared byte count and hash. Validate the 136-byte header, section offsets, name remaps and slot counts. DMC5 uses 386270720 with 1808282334 and MDF2.10. RE2 shares that internal value. RE3 legacy also shares it. Resistance has competing evidence including 21011200. A mislabelled identical byte stream cannot identify its game. The API requires a trusted external suffix.

For DMC5 require one ordinary static LOD, zero content flags, no secondary sections, 16-bit local triangle lists and one or two finite UV planes. Position, packed normal/tangent and half UV strides are 12, 8 and 4 bytes. Each draw ends on an even index word. Preserve normal W. Editing is limited to fixed draw-local indices. A private copy is reparsed before returning. Original vertex data, metadata, gaps and alignment stay intact. The implementation does not recompute opaque hashes. Test in-game behavior separately. The [DMC5 command guide](../development/CLI.md#dmc5-static-models) covers inspection, fixed-size triangle edits and staged output verification.

RE7.32 has a distinct header candidate and an unsupported marker in REE-Lib. The original Rise .2008058288 and Exoprimal internal versions remain unresolved. Keep .2109148288 variants, SF6 alternatives, DD2 builds, O2 and the RE9/Pragmata demo split separate. The value 250203152 appears internally for multiple newer games.

## Later milestones

Check palette constraints, residual weights, 6/8/12 influences, plane order and shared skeletons independently. DMC5 deformation has a 255-bone reference limit. Skinning and blends remain outside this DMC5 change. Require a per-profile meshlet codec, part and material hashes, tangent and exponent encoding, count encoding and bounded streaming ranges. Source examples include 64/64 for MHST3 and 128/128 for Wilds. Keep 128/126 and codecs 0, 1 and 3 profile-specific. Require a validated companion relationship before streaming.
