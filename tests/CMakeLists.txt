
add_executable(reclone_core_tests
    core/binary_reader_tests.cpp
    rsz/schema_registry_tests.cpp
)

target_link_libraries(reclone_core_tests
    PRIVATE
        reclone_core
)

target_compile_features(reclone_core_tests
    PRIVATE
        cxx_std_20
)

add_test(
    NAME reclone_core_tests
    COMMAND reclone_core_tests
)
