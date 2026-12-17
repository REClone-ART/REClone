# Prefer installed codecs. Keep the Windows and clean builds reproducible
# without requiring a package manager or installing dependencies globally.
find_package(ZLIB 1.2.11 QUIET)
if(TARGET ZLIB::ZLIB)
    set(RECLONE_ZLIB ZLIB::ZLIB)
else()
    set(ZLIB_BUILD_TESTING OFF CACHE BOOL "" FORCE)
    set(ZLIB_BUILD_SHARED OFF CACHE BOOL "" FORCE)
    set(ZLIB_BUILD_STATIC ON CACHE BOOL "" FORCE)
    set(ZLIB_INSTALL OFF CACHE BOOL "" FORCE)
    FetchContent_Declare(reclone_zlib
        URL https://codeload.github.com/madler/zlib/tar.gz/refs/tags/v1.3.2
        URL_HASH SHA256=b99a0b86c0ba9360ec7e78c4f1e43b1cbdf1e6936c8fa0f6835c0cd694a495a1
    )
    FetchContent_MakeAvailable(reclone_zlib)
    set(RECLONE_ZLIB zlibstatic)
endif()

find_package(zstd 1.5 CONFIG QUIET)
if(TARGET zstd::libzstd_static)
    set(RECLONE_ZSTD zstd::libzstd_static)
elseif(TARGET zstd::libzstd_shared)
    set(RECLONE_ZSTD zstd::libzstd_shared)
else()
    set(ZSTD_BUILD_PROGRAMS OFF CACHE BOOL "" FORCE)
    set(ZSTD_BUILD_TESTS OFF CACHE BOOL "" FORCE)
    set(ZSTD_BUILD_SHARED OFF CACHE BOOL "" FORCE)
    set(ZSTD_BUILD_STATIC ON CACHE BOOL "" FORCE)
    set(ZSTD_BUILD_COMPRESSION OFF CACHE BOOL "" FORCE)
    set(ZSTD_BUILD_DICTBUILDER OFF CACHE BOOL "" FORCE)
    set(ZSTD_LEGACY_SUPPORT OFF CACHE BOOL "" FORCE)
    set(ZSTD_MULTITHREAD_SUPPORT OFF CACHE BOOL "" FORCE)
    FetchContent_Declare(reclone_zstd
        URL https://codeload.github.com/facebook/zstd/tar.gz/refs/tags/v1.5.7
        URL_HASH SHA256=37d7284556b20954e56e1ca85b80226768902e2edabd3b649e9e72c0c9012ee3
        SOURCE_SUBDIR build/cmake
    )
    FetchContent_MakeAvailable(reclone_zstd)
    set(RECLONE_ZSTD libzstd_static)
endif()
