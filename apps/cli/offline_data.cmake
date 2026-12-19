# Keep the scene pins independent of the additional game tables. The same
# RE3 enum file occurs in both snapshots and is packaged only once.
set(data_root "${PROJECT_SOURCE_DIR}/resources/metadata")
set(data_files LICENSE.txt path_lists/NOTICE.txt)
foreach(catalog IN ITEMS manifest game_resources asset_tables ekey)
    set(path "${data_root}/${catalog}.json")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${path}")
    file(READ "${path}" data_manifest)
    # Keep individual literals short on MSVC.
    string(REPLACE "\n" ")pins\"\nR\"pins(" literals "${data_manifest}")
    file(CONFIGURE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/${catalog}.inc"
        CONTENT "R\"pins(@literals@)pins\"\n" @ONLY)

    list(APPEND data_files "${catalog}.json")
    string(JSON data_count LENGTH "${data_manifest}" files)
    math(EXPR last "${data_count} - 1")
    foreach(i RANGE 0 ${last})
        string(JSON entry MEMBER "${data_manifest}" files ${i})
        if(NOT entry MATCHES "^([a-z_]+/)?[a-zA-Z0-9_]+([.][0-9]+)?[.](json|json[.]gz|list)$")
            message(FATAL_ERROR "Unexpected offline resource path: ${entry}")
        endif()
        # Optional path dictionaries are staged locally after installation.
        if(catalog STREQUAL "ekey")
            string(JSON optional ERROR_VARIABLE error GET "${data_manifest}" files "${entry}" optional)
            if(NOT error AND optional)
                continue()
            endif()
        endif()
        list(APPEND data_files "${entry}")
    endforeach()
endforeach()

list(REMOVE_DUPLICATES data_files)
set(copy_commands "")
foreach(entry IN LISTS data_files)
    get_filename_component(folder "${entry}" DIRECTORY)
    set(destination "$<TARGET_FILE_DIR:reclone_cli>/resources/metadata")
    list(APPEND copy_commands
        COMMAND "${CMAKE_COMMAND}" -E make_directory "${destination}/${folder}"
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${data_root}/${entry}" "${destination}/${entry}")
    install(FILES "${data_root}/${entry}" DESTINATION "bin/resources/metadata/${folder}")
endforeach()
set(reference_root "${PROJECT_SOURCE_DIR}/resources/format_profiles")
set(reference_files LICENSE manifest.json re3/file_extensions.json re3/efx_structs.json
    re3/il2cpp_cache.json re3/pfb_ref_props.json re3/rsz_patch.json)
set(destination "$<TARGET_FILE_DIR:reclone_cli>/resources/format_profiles")
list(APPEND copy_commands COMMAND "${CMAKE_COMMAND}" -E make_directory "${destination}/re3")
foreach(entry IN LISTS reference_files)
    get_filename_component(folder "${entry}" DIRECTORY)
    list(APPEND copy_commands
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${reference_root}/${entry}" "${destination}/${entry}")
    install(FILES "${reference_root}/${entry}" DESTINATION "bin/resources/format_profiles/${folder}")
endforeach()

add_custom_target(reclone_offline_data ${copy_commands} VERBATIM)
add_dependencies(reclone_cli reclone_offline_data)
install(TARGETS reclone_cli RUNTIME DESTINATION bin)
install(FILES "${PROJECT_SOURCE_DIR}/LICENSE" DESTINATION bin)

install(FILES "${PROJECT_SOURCE_DIR}/third_party/texture_decoding/LICENSE" DESTINATION bin/licenses/texture_decoding)
