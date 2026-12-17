
cmake_minimum_required(VERSION 3.20)

project(REClone
    VERSION 0.1.0
    DESCRIPTION "Independent RE Engine-inspired format, asset and runtime ecosystem"
    LANGUAGES CXX
)

# C++ configuration

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Build options

option(RECLONE_BUILD_CLI "Build REClone command-line tools" ON)
option(RECLONE_BUILD_EDITOR "Build REClone desktop editor" OFF)
option(RECLONE_BUILD_RUNTIME "Build REClone runtime" OFF)
option(RECLONE_BUILD_TESTS "Build REClone tests" OFF)

# Compiler warnings

if(MSVC)
    add_compile_options(/W4 /permissive-)
else()
    add_compile_options(-Wall -Wextra -Wpedantic)
endif()

# Third-party dependencies

include(FetchContent)

# Use modern archive extraction timestamps when supported.

if(POLICY CMP0135)
    cmake_policy(SET CMP0135 NEW)
endif()

# JSON for Modern C++
#
# Required for game-specific RSZ schema ingestion.
# Prefer an installed matching version.
# Otherwise download the pinned release archive.

find_package(nlohmann_json 3.12.0 EXACT CONFIG QUIET)

if(NOT TARGET nlohmann_json::nlohmann_json)

    set(JSON_BuildTests OFF CACHE BOOL
        "Disable nlohmann/json tests" FORCE
    )

    set(JSON_Install OFF CACHE BOOL
        "Disable nlohmann/json installation" FORCE
    )

    FetchContent_Declare(
        nlohmann_json
        URL https://github.com/nlohmann/json/releases/download/v3.12.0/json.tar.xz
        URL_HASH SHA256=42f6e95cad6ec532fd372391373363b62a14af6d771056dbfc86160e6dfff7aa
    )

    FetchContent_MakeAvailable(nlohmann_json)

endif()

include(cmake/ResourceCodecs.cmake)

# Core library

add_subdirectory(src)

# Applications

if(RECLONE_BUILD_CLI)
    add_subdirectory(apps/cli)
    target_link_libraries(reclone_cli PRIVATE reclone_core)
endif()

# Tests

if(RECLONE_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()

# Project information

message(STATUS "-----------------------------------")
message(STATUS "REClone ${PROJECT_VERSION}")
message(STATUS "C++ standard: ${CMAKE_CXX_STANDARD}")
message(STATUS "CLI: ${RECLONE_BUILD_CLI}")
message(STATUS "Editor: ${RECLONE_BUILD_EDITOR}")
message(STATUS "Runtime: ${RECLONE_BUILD_RUNTIME}")
message(STATUS "Tests: ${RECLONE_BUILD_TESTS}")
message(STATUS "JSON dependency: nlohmann/json 3.12.0")
message(STATUS "-----------------------------------")
