# Legacy skeletal meshes

For MESH.2109108288 see [RE3 RT models](RE3_RT_MODELS.md). Use your own local inputs. The file suffix and explicit legacy profile select the reader. Both versions use internal mesh revision 386270720, so the revision alone cannot identify the game.

```sh
reclone asset skeleton example.mesh.1808312334 --profile re2-legacy --vertex 0
reclone asset skeleton example.mesh.1902042334 --profile re3-legacy
```

The [native API](../../include/reclone/render/legacy_skeleton.hpp) returns indexed draws, material names, positions, packed directions, one or two sets of UVs and the bone hierarchy. Each LOD slot stores a draw range. Repeated pointers select the same range. Local indices need the draw's base vertex. The CLI reports one optional vertex and measures maximum absolute bind-pose error across all vertices.

The [MESH implementation](../../third_party/references/serialization/REE-Lib/OtherFiles/MeshFile.cs) and [Noesis bindings](https://github.com/alphazolam/fmt_RE_MESH-Noesis-Plugin/blob/7950d27bf521f90bf250a9d43239957018d2a294/fmt_RE_MESH.py#L4028-L4029) describe stream 4. In the supported layout each 16-byte vertex record starts with eight unsigned palette indices followed by eight weights. For each nonzero lane, look up the skeleton index through the palette and divide the weight by 255. Zero lanes can carry unused indices. The reader rejects invalid active indices and weight totals other than 255.

Matrices use row vectors. Compose the local transform with the parent global transform. For CPU position skinning, transform the original point by inverse bind followed by the current global pose, then blend by weight. A [generated rotation test](../../tests/render/skin_tests.cpp) exercises transform order with a nonidentity bind, a permuted palette and two influences.

Private checks covered six RE2 meshes and one RE3 mesh, 377,144 vertices in total. The largest bind-pose coordinate error was below 0.0000005. Five meshes shared five distinct LOD records across eight slots each. These checks cover one parent-first tree, flags 3, 16-bit indices and the tested planar streams. They exclude automatic character assembly, blend shapes, shadow draws, posed directions and animation playback. Keep the original directory paths when resolving materials. Different hair texture directories can contain different bytes under the same basename.
