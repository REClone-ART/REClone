
add_library(reclone_core
    core/binary_reader.cpp
    rsz/rsz_reader.cpp
)

target_include_directories(reclone_core
    PUBLIC
        ${PROJECT_SOURCE_DIR}/include
)

target_compile_features(reclone_core
    PUBLIC
        cxx_std_20
)
