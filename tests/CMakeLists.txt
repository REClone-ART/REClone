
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
