
add_executable(reclone_cli
    main.cpp
)

target_compile_features(reclone_cli
    PRIVATE
        cxx_std_20
)

set_target_properties(reclone_cli PROPERTIES
    OUTPUT_NAME "reclone"
)

target_sources(reclone_cli PRIVATE
    resource_command.cpp
    reference_command.cpp
    offline_data.cpp
    game_resources.cpp
    asset_tables.cpp
    asset_command.cpp
    legacy_mdf2_create.cpp
    mmtrs_command.cpp
    mmtr_command.cpp
    sf6_material_io.cpp
    tex_command.cpp
    cfil_command.cpp
    scene_inspector.cpp
    scene_field_report.cpp
    user_inspector.cpp
    user_io.cpp
    user_export.cpp
    staged_output.cpp
    sha256.cpp
)
target_link_libraries(reclone_cli PRIVATE nlohmann_json::nlohmann_json)
# Release copies must start outside the compiler shell. LLVM-MinGW otherwise
# imports libc++.dll and libunwind.dll from the toolchain's bin directory.
if(MINGW AND NOT BUILD_SHARED_LIBS)
    target_link_options(reclone_cli PRIVATE "$<$<CONFIG:Release>:-static>")
endif()
if(WIN32)
    target_link_libraries(reclone_cli PRIVATE bcrypt)
else()
    find_package(OpenSSL REQUIRED COMPONENTS Crypto)
    target_link_libraries(reclone_cli PRIVATE OpenSSL::Crypto)
endif()

# Derive only the four RE3 identities from the same trusted manifests
# used by the downloader. No schema downloads at configure or build time.
include(re3_pins.cmake)
target_include_directories(reclone_cli PRIVATE "${CMAKE_CURRENT_BINARY_DIR}")
include(offline_data.cmake)
