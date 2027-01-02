add_library(reclone_core
    core/binary_reader.cpp
    core/binary_writer.cpp
    animation/motion_keys.cpp
    animation/mot78.cpp
    animation/mot492.cpp
    animation/character.cpp
    animation/joint_remap.cpp
    render/re2_texture.cpp
    render/tex_document.cpp
    render/software_renderer.cpp
    render/preview_png.cpp
    render/re2_material_textures.cpp
    render/re3_rt_material_textures.cpp
    resource/path.cpp
    resource/cfil.cpp
    resource/chain.cpp
    resource/game_profile.cpp
    resource/format_versions.cpp
    resource/legacy_directories.cpp
    resource/re3_rt_motion.cpp
    resource/re3_rt_mmtr.cpp
    resource/sf6_mmtr.cpp
    resource/dxil_bitstream.cpp
    resource/dxil_types.cpp
    resource/dxil_module.cpp
    resource/dxil_metadata.cpp
    render/re2_static_model.cpp
    render/legacy_mdf2_create.cpp
    render/mdf2_reasy.cpp
    render/mmtrs.cpp
    render/mmtr_bindings.cpp
    render/sf6_dxil.cpp
    render/legacy_skeleton.cpp
    render/re3_render_profile.cpp
    resource/sound_index.cpp
    resource/pak.cpp
    resource/catalog.cpp
    resource/dependencies.cpp
    scene/re3_scene_reader.cpp
    scene/re3_scene_fields.cpp
    scene/scene_graph.cpp
    scene/scene_metadata.cpp
    user/re3_user_reader.cpp
    user/re3_rank_fields.cpp
    user/re3_rank_export.cpp
    rsz/rsz_reader.cpp
    rsz/re3_v16.cpp
    rsz/rsz_writer.cpp
    rsz/schema/schema_loader.cpp
    rsz/schema/schema_registry.cpp
    rsz/schema/field_type_resolver.cpp
)

target_include_directories(reclone_core
    PUBLIC
        ${PROJECT_SOURCE_DIR}/include
)

target_compile_features(reclone_core
    PUBLIC
        cxx_std_20
)

# Third-party dependencies

target_include_directories(reclone_core SYSTEM PRIVATE "${PROJECT_SOURCE_DIR}/third_party/texture_decoding")

target_link_libraries(reclone_core
    PRIVATE
        nlohmann_json::nlohmann_json
        ${RECLONE_ZLIB}
        ${RECLONE_ZSTD}
)

include(re3_versions.cmake)
include(format_versions.cmake)
target_include_directories(reclone_core PRIVATE "${CMAKE_CURRENT_BINARY_DIR}")
