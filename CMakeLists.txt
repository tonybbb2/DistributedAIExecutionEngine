cmake_minimum_required(VERSION 3.25)

project(DistributedAIExecutionEngine
    VERSION 0.1.0
    DESCRIPTION "Distributed AI execution engine"
    LANGUAGES CXX)

# Fail at configure time if the compiler lacks C++23, instead of silently
# falling back to an older standard. Extensions are disabled so the code stays
# portable between MSVC, GCC and Clang.
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Warning flags live on a target that our own code links PRIVATE-ly, so
# third-party code such as GoogleTest is not held to our warning policy.
add_library(daee_warnings INTERFACE)
if(MSVC)
    target_compile_options(daee_warnings INTERFACE /W4 /WX /permissive-)
else()
    target_compile_options(daee_warnings INTERFACE -Wall -Wextra -Wpedantic -Werror)
endif()

# ThreadSanitizer finds data races while the tests run. Every file must be
# compiled with it, including GoogleTest, so it is enabled globally.
option(DAEE_ENABLE_TSAN "Build with ThreadSanitizer (GCC or Clang only)" OFF)
if(DAEE_ENABLE_TSAN)
    if(MSVC)
        message(FATAL_ERROR "MSVC does not support ThreadSanitizer. Use GCC or Clang.")
    endif()
    add_compile_options(-fsanitize=thread)
    add_link_options(-fsanitize=thread)
endif()

add_subdirectory(src/core)

# include(CTest) defines the BUILD_TESTING option and enables ctest.
include(CTest)
if(BUILD_TESTING)
    add_subdirectory(tests)
endif()

add_subdirectory(examples)
add_subdirectory(benchmarks)
