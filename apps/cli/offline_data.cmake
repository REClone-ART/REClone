# Pin the manifest into the executable. Ship only its explicit data files.
set(data_root "${PROJECT_SOURCE_DIR}/resources/reeasy")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${data_root}/manifest.json")
file(READ "${data_root}/manifest.json" data_manifest)
file(CONFIGURE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/offline_data.inc"
    CONTENT "R\"pins(@data_manifest@)pins\"\n" @ONLY)

set(data_files LICENSE.txt manifest.json)
string(JSON data_count LENGTH "${data_manifest}" files)
math(EXPR last "${data_count} - 1")
foreach(i RANGE 0 ${last})
    string(JSON entry MEMBER "${data_manifest}" files ${i})
    if(NOT entry MATCHES "^([a-z]+/)?[a-zA-Z0-9_]+([.][0-9]+)?[.](json|list)$")
        message(FATAL_ERROR "Unexpected offline resource path: ${entry}")
    endif()
    list(APPEND data_files "${entry}")
endforeach()

set(copy_commands "")
foreach(entry IN LISTS data_files)
    get_filename_component(folder "${entry}" DIRECTORY)
    set(destination "$<TARGET_FILE_DIR:reclone_cli>/resources/reeasy")
    list(APPEND copy_commands
        COMMAND "${CMAKE_COMMAND}" -E make_directory "${destination}/${folder}"
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${data_root}/${entry}" "${destination}/${entry}")
    install(FILES "${data_root}/${entry}" DESTINATION "bin/resources/reeasy/${folder}")
endforeach()
add_custom_target(reclone_offline_data ${copy_commands} VERBATIM)
add_dependencies(reclone_cli reclone_offline_data)
install(TARGETS reclone_cli RUNTIME DESTINATION bin)
install(FILES "${PROJECT_SOURCE_DIR}/LICENSE" DESTINATION bin)
