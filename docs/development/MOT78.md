# Sampling legacy joint tracks

```sh
reclone asset sample motion.mot.78 --profile re3-legacy --frame 12.5
reclone asset sample moves.motlist.99 --profile re3-legacy --frame 12.5
```

[The sampler](../../src/animation/mot78.cpp) returns joint indices, hashes and local channel values. Each list motion clamps independently at its end frame. Empty and tree slots produce no pose. Channel flags 1, 2 and 4 mean translation, rotation and scale. The solver is the low 12 bits of a track tag, the codec occupies bits 12–19 and frame types 2, 4 and 5 select 8-, 16- and 32-bit unsigned indices. Stored indices must start at zero and increase. A single key may omit them. No extrapolation, state machine, root motion or rig retargeting is inferred.

The [layout](../../resources/metadata/motion/layouts.json), [encoding table](../../resources/metadata/motion/tracks.json) and [REasy curve evaluator](../../third_party/references/asset_formats/file_handlers/motion/keys.py) describe nine accepted vector and fifteen quaternion encodings. Tests pack all 24 independently of the C++ switch. Packed quaternion words of five or seven bytes are big-endian. Missing W is the nonnegative square root of the remaining unit length. Vector interpolation is linear. Quaternion interpolation aligns hemispheres and normalizes the interpolated result.

## Disputed vector parameters

| Vector ID | Masked tag | Stored scalar | Observations |
|---|---|---|---:|
| 0x41 | 0x41000 | X | 114 |
| 0x42 | 0x42000 | Y | 210 |
| 0x43 | 0x43000 | Z | 101 |

For these vector codecs REasy specifies three parameter floats (12 bytes). [REE-Lib UnpackDataCount](../../third_party/references/serialization/REE-Lib/RszFile/MotFile.cs#L554) requests four (16 bytes), although the decoder reads fixed coordinates from the first three. The native sampler checks the common lower bound and returns an explicit unsupported record without any value. It never advances an assumed parameter stride. The quaternion forms of these IDs use a different solver and remain available.

One supplied motion and 19 lists contained 367 motion entries and 127,599 tracks. Six lists contained no direct motions. Of these tracks 127,174 supplied values and 425 reported the above ambiguity. At frame 12.5 the largest channel difference against the independently run REasy NumPy curve math was under 0.00000006. This comparison checks sampled values, not every key or in-game playback. Never bind a track solely by matching a numeric joint ID across different skeletons.
