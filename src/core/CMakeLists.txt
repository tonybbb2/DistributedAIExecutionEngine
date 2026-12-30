add_library(daee_core STATIC
    src/handler_registry.cpp
    src/identifier.cpp
    src/sequential_executor.cpp
    src/thread_pool.cpp
    src/version.cpp
    src/workflow_graph.cpp)

# Consumers use the namespaced alias. If it is misspelled, CMake reports an
# error at configure time rather than leaving it to the linker.
add_library(daee::core ALIAS daee_core)

# PUBLIC: needed to build this library and by anything that links to it.
find_package(Threads REQUIRED)
target_include_directories(daee_core PUBLIC include)
target_link_libraries(daee_core PUBLIC Threads::Threads)

# PRIVATE: needed only to build this library.
target_link_libraries(daee_core PRIVATE daee_warnings)
target_compile_definitions(daee_core PRIVATE DAEE_VERSION="${PROJECT_VERSION}")
