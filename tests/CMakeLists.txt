# BinaryReader tests

add_executable(reclone_core_tests
    core/binary_reader_tests.cpp
)

target_link_libraries(reclone_core_tests
    PRIVATE
        reclone_core
)

target_compile_features(reclone_core_tests
    PRIVATE
        cxx_std_20
)

# RSZ schema registry tests

add_executable(reclone_rsz_tests
    rsz/schema_registry_tests.cpp
)

target_link_libraries(reclone_rsz_tests
    PRIVATE
        reclone_core
)

target_compile_features(reclone_rsz_tests
    PRIVATE
        cxx_std_20
)

# Native RSZ reader tests

add_executable(reclone_rsz_reader_tests
    rsz/rsz_reader_tests.cpp
)

target_link_libraries(reclone_rsz_reader_tests
    PRIVATE
        reclone_core
)

target_compile_features(reclone_rsz_reader_tests
    PRIVATE
        cxx_std_20
)

# RSZ JSON schema loader tests

add_executable(reclone_schema_loader_tests
    rsz/schema_loader_tests.cpp
)

target_link_libraries(reclone_schema_loader_tests
    PRIVATE
        reclone_core
)

target_compile_features(reclone_schema_loader_tests
    PRIVATE
        cxx_std_20
)

# RSZ field type resolver tests

add_executable(reclone_field_type_resolver_tests
    rsz/field_type_resolver_tests.cpp
)

target_link_libraries(reclone_field_type_resolver_tests
    PRIVATE
        reclone_core
)

target_compile_features(reclone_field_type_resolver_tests
    PRIVATE
        cxx_std_20
)

# CTest registration

add_test(
    NAME reclone_core_tests
    COMMAND reclone_core_tests
)

add_test(
    NAME reclone_rsz_tests
    COMMAND reclone_rsz_tests
)

add_test(
    NAME reclone_rsz_reader_tests
    COMMAND reclone_rsz_reader_tests
)

add_test(
    NAME reclone_schema_loader_tests
    COMMAND reclone_schema_loader_tests
)

add_test(
    NAME reclone_field_type_resolver_tests
    COMMAND reclone_field_type_resolver_tests
)

# REClone CLI integration tests

if(TARGET reclone_cli)
    add_test(
        NAME reclone_cli_schema_tests

        COMMAND ${CMAKE_COMMAND}
            "-DRECLONE_CLI=$<TARGET_FILE:reclone_cli>"
            "-DTEST_DIRECTORY=${CMAKE_CURRENT_BINARY_DIR}/cli-fixtures"
            -P
            "${CMAKE_CURRENT_SOURCE_DIR}/cli/schema_inspector_tests.cmake"
    )

    set_tests_properties(
        reclone_cli_schema_tests
        PROPERTIES
            TIMEOUT 120
    )
endif()

# Metadata grammar, source isolation and declared parent graph.
add_executable(reclone_schema_source_tests rsz/schema_source_tests.cpp)
target_link_libraries(reclone_schema_source_tests PRIVATE reclone_core)
add_test(NAME reclone_schema_source_tests COMMAND reclone_schema_source_tests)
set_tests_properties(reclone_schema_source_tests PROPERTIES TIMEOUT 30)

add_executable(reclone_re3_user_tests user/re3_user_reader_tests.cpp)
target_link_libraries(reclone_re3_user_tests PRIVATE reclone_core)
add_test(NAME reclone_re3_user_tests COMMAND reclone_re3_user_tests)

if(TARGET reclone_cli)
    find_package(Python3 COMPONENTS Interpreter QUIET)
    if(Python3_Interpreter_FOUND)
        add_test(NAME reclone_user_cli_tests
            COMMAND "${Python3_EXECUTABLE}"
                "${CMAKE_CURRENT_SOURCE_DIR}/cli/user_inspector_tests.py"
                --cli "$<TARGET_FILE:reclone_cli>"
        )
        set_tests_properties(reclone_user_cli_tests PROPERTIES TIMEOUT 120)
    endif()
endif()

add_executable(reclone_rank_field_tests user/re3_rank_field_tests.cpp)
target_link_libraries(reclone_rank_field_tests PRIVATE reclone_core)
add_test(NAME reclone_rank_field_tests COMMAND reclone_rank_field_tests)

add_executable(reclone_rsz_preservation_tests rsz/rsz_preservation_tests.cpp)
target_link_libraries(reclone_rsz_preservation_tests PRIVATE reclone_core)
add_test(NAME reclone_rsz_preservation_tests COMMAND reclone_rsz_preservation_tests)

if(TARGET reclone_cli)
    add_executable(reclone_staged_output_tests
        cli/staged_output_tests.cpp
        ${PROJECT_SOURCE_DIR}/apps/cli/staged_output.cpp
    )
    target_include_directories(reclone_staged_output_tests PRIVATE ${PROJECT_SOURCE_DIR}/apps/cli)
    add_test(NAME reclone_staged_output_tests COMMAND reclone_staged_output_tests)
endif()

add_executable(reclone_resource_tests resource/catalog_tests.cpp)
target_link_libraries(reclone_resource_tests PRIVATE reclone_core)
add_test(NAME reclone_resource_tests COMMAND reclone_resource_tests)

if(TARGET reclone_cli AND Python3_Interpreter_FOUND)
    add_test(NAME reclone_texture_tests
        COMMAND "${Python3_EXECUTABLE}"
            "${CMAKE_CURRENT_SOURCE_DIR}/cli/texture_tests.py"
            --cli "$<TARGET_FILE:reclone_cli>"
    )
    set_tests_properties(reclone_texture_tests PROPERTIES TIMEOUT 120)
    add_test(NAME reclone_resource_cli_tests
        COMMAND "${Python3_EXECUTABLE}"
            "${CMAKE_CURRENT_SOURCE_DIR}/cli/resource_tests.py"
            --cli "$<TARGET_FILE:reclone_cli>"
    )
    set_tests_properties(reclone_resource_cli_tests PROPERTIES TIMEOUT 180)
    add_test(NAME reclone_reference_cli_tests
        COMMAND "${Python3_EXECUTABLE}"
            "${CMAKE_CURRENT_SOURCE_DIR}/cli/reference_tests.py"
            --cli "$<TARGET_FILE:reclone_cli>"
    )
    set_tests_properties(reclone_reference_cli_tests PROPERTIES TIMEOUT 120)
endif()

add_executable(reclone_binary_writer_tests core/binary_writer_tests.cpp)
target_link_libraries(reclone_binary_writer_tests PRIVATE reclone_core)
add_test(NAME reclone_binary_writer_tests COMMAND reclone_binary_writer_tests)

add_executable(reclone_scene_tests scene/re3_scene_reader_tests.cpp)
target_link_libraries(reclone_scene_tests PRIVATE reclone_core)
add_test(NAME reclone_scene_tests COMMAND reclone_scene_tests)

if(TARGET reclone_cli AND Python3_Interpreter_FOUND)
    add_test(NAME reclone_scene_cli_tests
        COMMAND "${Python3_EXECUTABLE}"
            "${CMAKE_CURRENT_SOURCE_DIR}/cli/scene_inspector_tests.py"
            --cli "$<TARGET_FILE:reclone_cli>"
    )
    set_tests_properties(reclone_scene_cli_tests PROPERTIES TIMEOUT 120)
endif()

add_executable(reclone_scene_metadata_tests scene/scene_metadata_tests.cpp)
target_link_libraries(reclone_scene_metadata_tests PRIVATE reclone_core)
add_test(NAME reclone_scene_metadata_tests COMMAND reclone_scene_metadata_tests)

if(TARGET reclone_cli AND Python3_Interpreter_FOUND)
    add_test(NAME reclone_offline_data_tests
        COMMAND "${Python3_EXECUTABLE}"
            "${CMAKE_CURRENT_SOURCE_DIR}/cli/offline_data_tests.py"
            --cli "$<TARGET_FILE:reclone_cli>"
    )
    set_tests_properties(reclone_offline_data_tests PROPERTIES TIMEOUT 300)
endif()

add_executable(reclone_scene_graph_tests scene/scene_graph_tests.cpp)
target_link_libraries(reclone_scene_graph_tests PRIVATE reclone_core)
add_test(NAME reclone_scene_graph_tests COMMAND reclone_scene_graph_tests)

add_executable(reclone_scene_field_tests scene/re3_scene_fields_tests.cpp)
target_link_libraries(reclone_scene_field_tests PRIVATE reclone_core)
add_test(NAME reclone_scene_field_tests COMMAND reclone_scene_field_tests)

if(TARGET reclone_cli AND Python3_Interpreter_FOUND)
    add_test(NAME reclone_scene_field_cli_tests
        COMMAND "${Python3_EXECUTABLE}"
            "${CMAKE_CURRENT_SOURCE_DIR}/cli/scene_field_tests.py"
            --cli "$<TARGET_FILE:reclone_cli>"
    )
    set_tests_properties(reclone_scene_field_cli_tests PROPERTIES TIMEOUT 360)
endif()

if(TARGET reclone_cli AND Python3_Interpreter_FOUND)
    add_test(NAME reclone_game_resource_tests
        COMMAND "${Python3_EXECUTABLE}"
            "${CMAKE_CURRENT_SOURCE_DIR}/cli/game_resources_tests.py"
            --cli "$<TARGET_FILE:reclone_cli>"
    )
    set_tests_properties(reclone_game_resource_tests PROPERTIES TIMEOUT 180)
endif()

add_executable(reclone_sound_index_tests resource/sound_index_tests.cpp)
target_link_libraries(reclone_sound_index_tests PRIVATE reclone_core ${RECLONE_ZLIB})
add_test(NAME reclone_sound_index_tests COMMAND reclone_sound_index_tests)

if(TARGET reclone_cli AND Python3_Interpreter_FOUND)
    add_test(NAME reclone_asset_table_tests
        COMMAND "${Python3_EXECUTABLE}"
            "${CMAKE_CURRENT_SOURCE_DIR}/cli/asset_table_tests.py"
            --cli "$<TARGET_FILE:reclone_cli>"
    )
    set_tests_properties(reclone_asset_table_tests PROPERTIES TIMEOUT 240)
endif()

if(TARGET reclone_cli AND Python3_Interpreter_FOUND)
    add_test(NAME reclone_static_model_tests
        COMMAND "${Python3_EXECUTABLE}"
            "${CMAKE_CURRENT_SOURCE_DIR}/cli/static_model_tests.py"
            --cli "$<TARGET_FILE:reclone_cli>"
    )
    set_tests_properties(reclone_static_model_tests PROPERTIES TIMEOUT 120)
endif()

add_executable(reclone_mdf10_layout_tests render/mdf10_layout.cpp)
target_link_libraries(reclone_mdf10_layout_tests PRIVATE reclone_core)
add_test(NAME reclone_mdf10_layout_tests COMMAND reclone_mdf10_layout_tests)

add_executable(reclone_mdf10_create_tests render/mdf10_create.cpp)
target_link_libraries(reclone_mdf10_create_tests PRIVATE reclone_core)
add_test(NAME reclone_mdf10_create_tests COMMAND reclone_mdf10_create_tests)
add_executable(reclone_mdf13_create_tests render/mdf13_create.cpp)
target_link_libraries(reclone_mdf13_create_tests PRIVATE reclone_core)
add_test(NAME reclone_mdf13_create_tests COMMAND reclone_mdf13_create_tests)
add_executable(reclone_mdf13_edit_tests render/mdf13_edit.cpp)
target_link_libraries(reclone_mdf13_edit_tests PRIVATE reclone_core)
add_test(NAME reclone_mdf13_edit_tests COMMAND reclone_mdf13_edit_tests)
add_executable(reclone_mdf21_edit_tests render/mdf21_edit.cpp)
target_link_libraries(reclone_mdf21_edit_tests PRIVATE reclone_core)
add_test(NAME reclone_mdf21_edit_tests COMMAND reclone_mdf21_edit_tests)
add_executable(reclone_mdf31_inspect_tests render/mdf31_inspect.cpp)
target_link_libraries(reclone_mdf31_inspect_tests PRIVATE reclone_core)
add_test(NAME reclone_mdf31_inspect_tests COMMAND reclone_mdf31_inspect_tests)
add_executable(reclone_mdf31_reasy_tests render/mdf31_reasy.cpp)
target_link_libraries(reclone_mdf31_reasy_tests PRIVATE reclone_core)
add_test(NAME reclone_mdf31_reasy_tests COMMAND reclone_mdf31_reasy_tests)
add_executable(reclone_mmtrs_tests render/mmtrs.cpp)
target_link_libraries(reclone_mmtrs_tests PRIVATE reclone_core)
add_test(NAME reclone_mmtrs_tests COMMAND reclone_mmtrs_tests)
add_executable(reclone_sf6_mmtr_tests resource/sf6_mmtr.cpp)
target_link_libraries(reclone_sf6_mmtr_tests PRIVATE reclone_core)
add_test(NAME reclone_sf6_mmtr_tests COMMAND reclone_sf6_mmtr_tests)

add_executable(reclone_sf6_bitstream_tests resource/dxil_bitstream.cpp)
target_link_libraries(reclone_sf6_bitstream_tests PRIVATE reclone_core)
target_include_directories(reclone_sf6_bitstream_tests PRIVATE ${PROJECT_SOURCE_DIR}/src)
add_test(NAME reclone_sf6_bitstream_tests COMMAND reclone_sf6_bitstream_tests)

add_executable(reclone_sf6_sampling_tests render/sf6_sampling.cpp)
target_link_libraries(reclone_sf6_sampling_tests PRIVATE reclone_core)
add_test(NAME reclone_sf6_sampling_tests COMMAND reclone_sf6_sampling_tests
    WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/fixtures/sf6_dxil")
add_executable(reclone_mdf_packed_tests render/mdf_packed.cpp)
target_link_libraries(reclone_mdf_packed_tests PRIVATE reclone_core)
add_test(NAME reclone_mdf_packed_tests COMMAND reclone_mdf_packed_tests)
if(TARGET reclone_cli AND Python3_Interpreter_FOUND)
    add_test(NAME reclone_mmtrs_cli_tests
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/cli/mmtrs.py"
                "$<TARGET_FILE:reclone_cli>")
    add_test(NAME reclone_sf6_mmtr_cli_tests
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/cli/mmtr.py"
                "$<TARGET_FILE:reclone_cli>")
    add_test(NAME reclone_sf6_direct_cli_tests
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/cli/mmtr_direct.py"
                "$<TARGET_FILE:reclone_cli>")
    add_test(NAME reclone_sf6_dxil_cli_tests
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/cli/sf6_dxil.py"
                "$<TARGET_FILE:reclone_cli>")
    add_test(NAME reclone_sf6_bound_arrays_cli_tests
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/cli/sf6_bound_arrays.py"
                "$<TARGET_FILE:reclone_cli>")
    add_test(NAME reclone_sf6_sample_level_cli_tests
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/cli/sf6_sample_level.py"
                "$<TARGET_FILE:reclone_cli>")
    add_test(NAME reclone_sf6_sample_cli_tests
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/cli/sf6_sample.py"
                "$<TARGET_FILE:reclone_cli>")
    add_test(NAME reclone_sf6_sample_bias_cli_tests
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/cli/sf6_sample_bias.py"
                "$<TARGET_FILE:reclone_cli>")
    add_test(NAME reclone_sf6_sample_grad_cli_tests
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/cli/sf6_sample_grad.py"
                "$<TARGET_FILE:reclone_cli>")
    add_test(NAME reclone_sf6_sample_cmp_cli_tests
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/cli/sf6_sample_cmp.py"
                "$<TARGET_FILE:reclone_cli>")
    add_test(NAME reclone_sf6_sample_cmp_level_zero_cli_tests
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/cli/sf6_sample_cmp_level_zero.py"
                "$<TARGET_FILE:reclone_cli>")
    add_test(NAME reclone_sf6_gather_cli_tests
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/cli/sf6_gather.py"
                "$<TARGET_FILE:reclone_cli>")
    add_test(NAME reclone_sf6_access_status_cli_tests
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/cli/sf6_access_status.py"
                "$<TARGET_FILE:reclone_cli>")
    add_test(NAME reclone_sf6_calculate_lod_cli_tests
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/cli/sf6_calculate_lod.py"
                "$<TARGET_FILE:reclone_cli>")
    add_test(NAME reclone_sf6_sampler_heap_cli_tests
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/cli/sf6_sampler_heap.py"
                "$<TARGET_FILE:reclone_cli>")
    add_test(NAME reclone_sf6_resource_heap_cli_tests
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/cli/sf6_resource_heap.py"
                "$<TARGET_FILE:reclone_cli>")
    add_test(NAME reclone_mdf_packed_cli_tests
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/cli/mdf_packed.py"
                "$<TARGET_FILE:reclone_cli>")
    if(MINGW AND NOT BUILD_SHARED_LIBS)
        add_test(NAME reclone_mingw_startup_tests
            COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/cli/mingw_startup.py"
                    "$<TARGET_FILE:reclone_cli>" CONFIGURATIONS Release)
    endif()
    add_test(NAME reclone_mdf10_edit_cli_tests
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/cli/mdf10_edit.py"
                "$<TARGET_FILE:reclone_cli>")
    add_test(NAME reclone_mdf10_layout_cli_tests
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/cli/mdf10_layout.py"
                "$<TARGET_FILE:reclone_cli>")
    add_test(NAME reclone_mdf10_create_cli_tests
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/cli/mdf10_create.py"
                "$<TARGET_FILE:reclone_cli>")
    add_test(NAME reclone_mdf13_create_cli_tests
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/cli/mdf13_create.py"
                "$<TARGET_FILE:reclone_cli>")
    add_test(NAME reclone_mdf13_edit_cli_tests
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/cli/mdf13_edit.py"
                "$<TARGET_FILE:reclone_cli>")
    add_test(NAME reclone_mdf13_propertyless_cli_tests
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/cli/mdf13_propertyless.py"
                "$<TARGET_FILE:reclone_cli>")
    add_test(NAME reclone_mdf13_layout_cli_tests
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/cli/mdf13_layout.py"
                "$<TARGET_FILE:reclone_cli>")
    add_test(NAME reclone_mdf13_resistance_cli_tests
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/cli/mdf13_resistance.py"
                "$<TARGET_FILE:reclone_cli>")
    add_test(NAME reclone_mdf21_read_cli_tests
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/cli/mdf21_read.py"
                "$<TARGET_FILE:reclone_cli>")
    add_test(NAME reclone_mdf21_layout_cli_tests
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/cli/mdf21_layout.py"
                "$<TARGET_FILE:reclone_cli>")
    add_test(NAME reclone_mdf_modern_cli_tests
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/cli/mdf_modern.py"
                "$<TARGET_FILE:reclone_cli>")
    add_test(NAME reclone_mdf_gpbf_cli_tests
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/cli/mdf_gpbf.py"
                "$<TARGET_FILE:reclone_cli>")
    add_test(NAME reclone_mdf31_inspect_cli_tests
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/cli/mdf31_inspect.py"
                "$<TARGET_FILE:reclone_cli>")
    add_test(NAME reclone_mdf31_reasy_cli_tests
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/cli/mdf31_reasy.py"
                "$<TARGET_FILE:reclone_cli>")
    add_test(NAME reclone_mdf21_edit_cli_tests
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/cli/mdf21_edit.py"
                "$<TARGET_FILE:reclone_cli>")
    set_tests_properties(reclone_mdf10_edit_cli_tests reclone_mdf10_layout_cli_tests reclone_mdf10_create_cli_tests
        reclone_mdf13_create_cli_tests reclone_mdf13_edit_cli_tests
        reclone_mdf13_propertyless_cli_tests reclone_mdf13_layout_cli_tests reclone_mdf13_resistance_cli_tests
        reclone_mdf21_read_cli_tests reclone_mdf21_edit_cli_tests reclone_mdf21_layout_cli_tests
        reclone_mdf_modern_cli_tests reclone_mdf_gpbf_cli_tests reclone_mdf31_inspect_cli_tests
        reclone_mdf31_reasy_cli_tests reclone_mmtrs_cli_tests reclone_sf6_mmtr_cli_tests
        reclone_sf6_direct_cli_tests reclone_sf6_dxil_cli_tests reclone_sf6_bound_arrays_cli_tests
        reclone_sf6_sample_level_cli_tests reclone_sf6_sample_cli_tests reclone_sf6_sample_bias_cli_tests
        reclone_sf6_sample_grad_cli_tests reclone_sf6_sample_cmp_cli_tests
        reclone_sf6_sample_cmp_level_zero_cli_tests reclone_sf6_gather_cli_tests
        reclone_sf6_access_status_cli_tests reclone_sf6_calculate_lod_cli_tests reclone_sf6_sampler_heap_cli_tests
        reclone_sf6_resource_heap_cli_tests reclone_mdf_packed_cli_tests
        PROPERTIES TIMEOUT 120)
endif()

add_executable(reclone_skin_tests render/skin_tests.cpp)
target_link_libraries(reclone_skin_tests PRIVATE reclone_core)
add_test(NAME reclone_skin_tests COMMAND reclone_skin_tests)

if(TARGET reclone_cli AND Python3_Interpreter_FOUND)
    add_test(NAME reclone_directory_tests
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/cli/directory_tests.py"
                --cli "$<TARGET_FILE:reclone_cli>")
    add_test(NAME reclone_skeleton_tests
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/cli/skeleton_tests.py"
                --cli "$<TARGET_FILE:reclone_cli>")
endif()

add_executable(reclone_tex_profiles_tests render/tex_profiles.cpp)
target_link_libraries(reclone_tex_profiles_tests PRIVATE reclone_core)
add_test(NAME reclone_tex_profiles_tests COMMAND reclone_tex_profiles_tests)

add_executable(reclone_tex_legacy_array_tests render/tex_legacy_arrays.cpp)
target_link_libraries(reclone_tex_legacy_array_tests PRIVATE reclone_core)
add_test(NAME reclone_tex_legacy_array_tests COMMAND reclone_tex_legacy_array_tests)

add_executable(reclone_tex_bc4_array_tests render/tex_bc4_arrays.cpp)
target_link_libraries(reclone_tex_bc4_array_tests PRIVATE reclone_core)
add_test(NAME reclone_tex_bc4_array_tests COMMAND reclone_tex_bc4_array_tests)

add_executable(reclone_tex_single_pair_tests render/tex_single_pairs.cpp)
target_link_libraries(reclone_tex_single_pair_tests PRIVATE reclone_core)
add_test(NAME reclone_tex_single_pair_tests COMMAND reclone_tex_single_pair_tests)

add_executable(reclone_tex_compare_tests render/tex_compare.cpp)
target_link_libraries(reclone_tex_compare_tests PRIVATE reclone_core)
add_test(NAME reclone_tex_compare_tests COMMAND reclone_tex_compare_tests)

add_executable(reclone_tex_compare_arrays_tests render/tex_compare_arrays.cpp)
target_link_libraries(reclone_tex_compare_arrays_tests PRIVATE reclone_core)
add_test(NAME reclone_tex_compare_arrays_tests COMMAND reclone_tex_compare_arrays_tests)

add_executable(reclone_tex_compare_overlap_tests render/tex_compare_overlap.cpp)
target_link_libraries(reclone_tex_compare_overlap_tests PRIVATE reclone_core)
add_test(NAME reclone_tex_compare_overlap_tests COMMAND reclone_tex_compare_overlap_tests)

if(TARGET reclone_cli AND Python3_Interpreter_FOUND)
    add_test(NAME reclone_tex_profiles_cli_tests
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/cli/tex_profiles.py"
                "$<TARGET_FILE:reclone_cli>")
    set_tests_properties(reclone_tex_profiles_cli_tests PROPERTIES TIMEOUT 180)
    add_test(NAME reclone_tex_document_tests
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/cli/tex_document.py"
                "$<TARGET_FILE:reclone_cli>")
    add_test(NAME reclone_tex_legacy_array_cli_tests
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/cli/tex_legacy_arrays.py"
                "$<TARGET_FILE:reclone_cli>")
    set_tests_properties(reclone_tex_legacy_array_cli_tests PROPERTIES TIMEOUT 120)
    add_test(NAME reclone_tex_bc4_array_cli_tests
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/cli/tex_bc4_arrays.py"
                "$<TARGET_FILE:reclone_cli>")
    set_tests_properties(reclone_tex_bc4_array_cli_tests PROPERTIES TIMEOUT 120)
    add_test(NAME reclone_tex_single_pair_cli_tests
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/cli/tex_single_pairs.py"
                "$<TARGET_FILE:reclone_cli>")
    set_tests_properties(reclone_tex_single_pair_cli_tests PROPERTIES TIMEOUT 120)
    add_test(NAME reclone_tex_compare_cli_tests
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/cli/tex_compare.py"
                "$<TARGET_FILE:reclone_cli>")
    set_tests_properties(reclone_tex_compare_cli_tests PROPERTIES TIMEOUT 120)
    add_test(NAME reclone_tex_compare_arrays_cli_tests
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/cli/tex_compare_arrays.py"
                "$<TARGET_FILE:reclone_cli>")
    set_tests_properties(reclone_tex_compare_arrays_cli_tests PROPERTIES TIMEOUT 120)
    add_test(NAME reclone_tex_compare_overlap_cli_tests
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/cli/tex_compare_overlap.py"
                "$<TARGET_FILE:reclone_cli>")
    set_tests_properties(reclone_tex_compare_overlap_cli_tests PROPERTIES TIMEOUT 120)
endif()

if(TARGET reclone_cli AND Python3_Interpreter_FOUND)
    add_test(NAME reclone_rt_mmtr_tests
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/cli/rt_mmtr.py"
                "$<TARGET_FILE:reclone_cli>")
    add_test(NAME reclone_rt_motion_tests
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/cli/rt_motion.py"
                "$<TARGET_FILE:reclone_cli>")
    add_test(NAME reclone_rt_binding_tests
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/cli/rt_binding.py"
                "$<TARGET_FILE:reclone_cli>")
    add_test(NAME reclone_mot492_tests
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/cli/mot492.py"
                "$<TARGET_FILE:reclone_cli>")
    add_test(NAME reclone_mot78_tests
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/cli/mot78.py"
                "$<TARGET_FILE:reclone_cli>")
endif()

if(TARGET reclone_cli AND Python3_Interpreter_FOUND)
    add_test(NAME reclone_cfil_tests
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/cli/cfil.py"
                "$<TARGET_FILE:reclone_cli>")
endif()

add_executable(reclone_character_tests render/character_tests.cpp)
target_link_libraries(reclone_character_tests PRIVATE reclone_core)
add_test(NAME reclone_character_tests COMMAND reclone_character_tests)

if(Python3_Interpreter_FOUND)
    add_executable(reclone_dmc5_static_tests render/dmc5_static.cpp)
    target_link_libraries(reclone_dmc5_static_tests PRIVATE reclone_core)
    target_compile_features(reclone_dmc5_static_tests PRIVATE cxx_std_20)
    add_test(NAME reclone_dmc5_static_tests
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/cli/dmc5_static.py"
            "$<TARGET_FILE:reclone_dmc5_static_tests>")
    set_tests_properties(reclone_dmc5_static_tests PROPERTIES TIMEOUT 120)
    if(TARGET reclone_cli)
        add_test(NAME reclone_dmc5_cli_tests
            COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/cli/dmc5_cli.py"
                "$<TARGET_FILE:reclone_cli>")
        set_tests_properties(reclone_dmc5_cli_tests PROPERTIES TIMEOUT 120)
    endif()
endif()
