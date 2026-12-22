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

Changing only the light direction changed 300,703 output pixels. Disabling tangent-space mapping changed 160,112. Setting the red BaseColor factor, Roughness or Metallic separately to zero changed 282,674, 193,973 and 219,777 pixels respectively. Coverage stayed identical. These checks show that the parameters affect shading. Matching an original game frame still needs a controlled camera and lighting comparison. Keep original inputs and unpublished rendered captures private.

### First native CLI rendering milestone — RE2 legacy typewriter

![REClone RE2 legacy typewriter software rendering](images/REClone_RE2_Typewriter.png)

*Figure 1 — Original 960 × 720 REClone CLI-rendered typewriter preview, supplied from the earlier successful RE2 validation. The model contains 18,225 vertices, 15,291 triangles, two materials and four base/streaming texture pairs. The preview demonstrates textured geometry, tangent-space normal mapping, material shading and shadows using the independent software renderer.*

This earlier CLI milestone is distinct from the later standalone RE3 experiment below. The numerical validation results above remain the historical record.

## RE3 legacy textured dot-sight experiment

A local standalone C++20 harness using REClone's existing binary readers and software renderer was reported to render a private RE3 (2020, non-RT) SM71 dot-sight asset. This is a supplemental experiment, not a new CLI compatibility guarantee or a CI result.

| Input or observation | Reported result |
| --- | --- |
| MESH.1902042334 | 2,115 vertices, 2,238 triangles |
| MDF2.13 | Three materials |
| TEX.190820018 | Eight original texture files decoded |
| Preview | 960 × 720 PNG |
| Texture sampling | Original UVs, base color/metallic and normal/roughness inputs |
| Diagnostics | Five rendering tests, including individual material isolation |

The original ATOS and FakeSphereMap textures were decoded but not applied to shading. Glass remained opaque. Original MMTR/SDF programs were not executed. The preview therefore demonstrates approximate textured rendering, not game-frame equivalence. DDS conversion is not required for sampling decoded TEX pixels.

### Visual Rendering Results

#### RE3 legacy — textured dot-sight

![RE3 legacy dot-sight software rendering](images/REClone_RE3_DotSight_Test.png)

*Figure 2 — 960 × 720 local software-rendered preview using the original model geometry, UV coordinates and decoded material textures. Lighting and shading are independent approximations.*

#### Texture and material diagnostics

![RE3 texture and material diagnostics](images/REClone_RE3_Texture_Diagnostics.png)

*Figure 3 — 1440 × 1260 diagnostic sheet comparing normal mapping enabled and disabled, isolated materials and decoded texture inputs. Glass is rendered as opaque in this experiment; the original game shader programs are not executed.*

These selected preview images document the experiment. They are not original game screenshots or evidence of game-frame equivalence. No extracted game resource files are included.

### Follow-up validation

- Reproduce the experiment against current main using the normal build and CLI where supported; record the exact revision, commands, fixture hashes and output diagnostics.
- Add a redistributable synthetic regression fixture for legacy RE3 textured rendering, material isolation and channel-specific negative controls.
- Verify version-specific ATOS semantics, material flags, alpha testing/blending and glass/reflection inputs against independent sources and private original samples before implementing them.
- Preserve the existing RE2 regression baseline and keep the software renderer as a reference when integrating native GPU rendering and MMTR/SDF execution.

The standalone experiment did not modify engine source or resources. Original game files remain private; only the selected demonstration images above are published. The harness and logs have not been independently reproduced for this documentation update.
