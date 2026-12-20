# Applying motion and assembling parts

## Standalone RE3 motion

```sh
reclone asset pose action.mot.78 --mesh body.mesh.1902042334 --profile re3-legacy --frame 12.5 --vertex 0
```

[The evaluator](../../src/animation/character.cpp) uses the [standalone MOT.78](MOT78.md) bone table. A parent is a pointer at byte 8 of an 80-byte row, relative to the motion start. This subset requires aligned pointers to earlier rows. A track's joint index and hash must agree with the MOT bone record. Match unique, case-sensitive names to the MESH hierarchy and require matching parent names for shared bones. Reject incompatible or missing roots, duplicate channels and unnamed list skeletons.

Apply available local translation, XYZW rotation and scale channels. Keep each missing component at its mesh bind value. Report unsupported and unmatched tracks. Row-vector transforms use scale then rotation then translation. Propagate child local × parent global before [CPU position skinning](LEGACY_SKINNING.md). Root translation stays in the pose. Bind bases must be nonsingular, right-handed and orthogonal for rotation or scale replacement.

The private motion had 189 names. The mesh had 190. Of 366 channels, 361 applied to the mesh, four referenced two missing joints and one translation had disputed encoding 0x43. The CLI reports a partial pose. An independent Python check took the sampled channels, used SciPy quaternion rotations, composed in double precision and solved the MESH global bind matrices with NumPy. Across all 52,055 vertices at frames 0, 12.5, 78 and 156 the maximum absolute difference was below 0.0000005 per coordinate. This tests the transform and skinning math under the selected local-channel interpretation. The result has no in-game pose comparison.

## RE2 multipart meshes

```sh
reclone asset assemble body.mesh.1808312334 --profile re2-legacy --lod 0 --part head.mesh.1808312334 --part hair.mesh.1808312334
```

Choose one body and one to four attachments, in dependency order. Each part must share a non-root attachment bone with an earlier mesh, add distinct bones and expose the requested LOD slot. Repeated slots can refer to the same draws. Draw indices and palettes remain local to each part. For shared names check parent agreement below the attachment root and a maximum component difference of 0.001 in global bind matrices. Apply the earlier bone's inverse bind and current global pose to the part's own global bind. This retains small bind differences. Unique children follow the resulting attachment transform.

[The API](../../include/reclone/animation/character.hpp) accepts a body pose and returns per-part global matrices, deformed positions and the selected draw range. The CLI measures bind error. In private checks all three body variants accepted the head and hair parts at each of eight LOD slots. The head shared ten bones and hair shared six. The resulting skeletons contained 450, 520 and 450 distinct names. Maximum bind error stayed below 0.0000005. The [generated test](../../tests/render/character_tests.cpp) moves an attachment through a nonuniform scale, rotation and translation.

These are explicit assemblies. The checks do not infer costume ownership, apply facial morphs, skin tangent frames, render characters, transfer motion between games, apply JCNS results or simulate hair or clothing.
