include(FetchContent)

# Pinned by version and checksum: the build fails if the download ever changes.
FetchContent_Declare(googletest
    URL https://github.com/google/googletest/archive/refs/tags/v1.17.0.tar.gz
    URL_HASH SHA256=65fab701d9829d38cb77c14acdc431d2108bfdbf8979e40eb8ae567edf10b27c
    DOWNLOAD_EXTRACT_TIMESTAMP OFF)

# On MSVC, make GoogleTest use the same C++ runtime library as our code.
# Mixing runtimes causes linker errors.
set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
set(INSTALL_GTEST OFF CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(googletest)

add_executable(daee_unit_tests
    unit/concurrent_executor_test.cpp
    unit/handler_registry_test.cpp
    unit/identifier_test.cpp
    unit/scheduling_test.cpp
    unit/sequential_executor_test.cpp
    unit/thread_pool_test.cpp
    unit/version_test.cpp
    unit/workflow_definition_test.cpp
    unit/workflow_graph_test.cpp)

target_link_libraries(daee_unit_tests PRIVATE
    daee::core
    daee_warnings
    GTest::gtest_main)

# Experiments with C++ concurrency tools, kept apart from the engine's tests.
find_package(Threads REQUIRED)
add_executable(daee_learning_tests
    learning/shared_state_test.cpp)

target_link_libraries(daee_learning_tests PRIVATE
    daee_warnings
    GTest::gtest_main
    Threads::Threads)

# Registers each TEST() with ctest as a separate test. The timeout turns a
# deadlock into a failure instead of a build that never ends.
include(GoogleTest)
gtest_discover_tests(daee_unit_tests PROPERTIES TIMEOUT 60)
gtest_discover_tests(daee_learning_tests PROPERTIES TIMEOUT 60)
