# Versioned rendering resources

Use [format_registry.json](format_registry.json) for the 37 MESH, 20 MDF2 and 27 TEX suffixes. Baseline `43f4d5d4b541768dcd9b56ed0479bf6a1691b86a` is the comparison point. The scope field describes the local changes as applied. Append new verified associations with a source and keep older names.

1. Choose a game, build, platform and byte order. Verify magic and internal fields before opening dependent tables.
2. Use [MESH](MESH_LAYOUT_REGISTRY.md), [MDF2](MDF2_LAYOUT_REGISTRY.md) and [TEX](TEX_LAYOUT_REGISTRY.md) for dispatch. Check [source identities](UPSTREAM_SOURCE_MANIFEST.md) and [layout evidence](layout_sources.json).
3. Resolve [shading values](MATERIAL_SHADING_REGISTRY.md) and [texture channels](TEXTURE_KIND_REGISTRY.md) against the explicit game.
4. Check [native coverage](NATIVE_IMPLEMENTATION_COVERAGE.md) and [original file gates](ORIGINAL_BINARY_VALIDATION.md). Refuse unsupported or ambiguous layouts. Preserve unknown bytes.

Original tests use only the supplied Steam extracts of RE2, RE3 and Resident Evil Resistance. All other games use pinned references and generated fixtures. Preserve separate evidence for each operation. In TEX entries, `native_storage` lists the tested layouts and `row_alignment` describes new files. A value of 256 also permits tight rows when reading. Creation means a single image with one encoded mip.

For MDF2, `packed_profiles` identifies the additional generated, inspection-only routes by suffix. Look up their [build evidence](MDF2_PACKED_PROFILES.md#profile-matrix) and [row conventions](MDF2_LAYOUT_REGISTRY.md#packed-profiles-across-games) before using a route. Existing editing or original-file evidence on the same suffix applies only to its named subset. The [SF6 MMTRS family](MDF2_LAYOUT_REGISTRY.md#sf6-mmtrs-families) and its [MMTR members](MMTR_MEMBER_INSPECTION.md) are associated resources outside these 84 entries.

## Related project records

- [Asset Validation](ASSET_VALIDATION.md)
- [Compatibility](COMPATIBILITY.md)
- [Animation Shader Evidence](ANIMATION_SHADER_EVIDENCE.md)
- [Engine Components](ENGINE_COMPONENTS.md)
- [Engine Source Selection](ENGINE_SOURCE_SELECTION.md)
- [Metadata Validation](METADATA_VALIDATION.md)
- [Re2 Tables](RE2_TABLES.md)
- [Re3 Scene Evidence](RE3_SCENE_EVIDENCE.md)
- [Re Engine Research](RE_ENGINE_RESEARCH.md)
- [Rsz Binary Format](RSZ_BINARY_FORMAT.md)
- [Upstream Recovery](UPSTREAM_RECOVERY.md)
- [Editor Changes](EDITOR_CHANGES.md)

Keep [upstream](upstream_inventory.json), [components](component_inventory.json) and [animation and shader](animation_shader_sources.json) inventories intact. Repository tables under resources/format_profiles retain both global and local variants. Signed and absent values are distinct. DD2 currently has conflicting global and individual updates. A game key alone cannot resolve them.
