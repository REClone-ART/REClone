# Rendering a static model locally

Build the CLI as described in the [README](../../README.md). Use a supported one-LOD RE2 mesh, its matching MDF2 and your own extracted x64 directory. Keep both base paths and the streaming subtree intact. Give each run a fresh output filename.

```sh
reclone asset render prop.mesh.1808312334 --material prop.mdf2.10 --profile re2-legacy --x64 natives/x64 --output preview.png
```

The [software renderer](../../src/render/software_renderer.cpp) takes decoded geometry and bound textures. It fits an orthographic camera to the vertex bounds. It rasterizes indexed triangles into light and camera depth buffers, uses the closest fragment at each sample and applies filtered shadow tests to the surface and a synthetic floor. The CLI averages four samples per pixel and writes a 960 × 720 sRGB PNG. The API accepts different views and resolutions. There is no dependency on a display or graphics driver.

## Material interpretation

The [loader](RE2_STATIC_MODELS.md) resolves MESH slots by material name. UV0 wraps and samples the largest available mip bilinearly. Color channels of sRGB textures are linearized before filtering. The preview uses these settings.

| MDF input | Treatment |
|---|---|
| BaseMetalMap | RGB × BaseColor, alpha × Metallic |
| NormalRoughnessMap | Remap RGB to signed tangent space using the interpolated normal, orthogonalized tangent and stored handedness. Multiply alpha by Roughness |
| Missing inputs | Neutral fallback for undeclared maps and unit factors for absent parameters. Declared primary maps must resolve |

The renderer uses a GGX highlight, directional light, sky fill and simple tone mapping. These are independent preview choices. The renderer does not execute MMTR shader programs. Transparency, secondary material layers, exact game lighting, animated draws, mip selection by distance and interactive presentation remain open.

## Validation

The [generated test](../../tests/cli/static_model_tests.py) checks visible geometry in two remapped slots, PNG chunk checksums, decompression, scanlines, red surface coverage and overwrite refusal. On a private RE2 typewriter the renderer consumed 18,225 vertices, 15,291 triangles and four base/streaming texture pairs. The two materials covered 976,886 and 148,457 of the fourfold samples respectively. The keyboard, paper, carriage, front and side labels were visible in the local image.

Changing only the light direction changed 300,703 output pixels. Disabling tangent-space mapping changed 160,112. Setting the red BaseColor factor, Roughness or Metallic separately to zero changed 282,674, 193,973 and 219,777 pixels respectively. Coverage stayed identical. These checks show that the parameters affect shading. Matching an original game frame still needs a controlled camera and lighting comparison. Keep original inputs and rendered captures private.
