# Built with everything else so that it keeps compiling, but not run by ctest:
# timings vary between machines and would make the tests unreliable.
add_executable(daee_benchmarks main.cpp)
target_link_libraries(daee_benchmarks PRIVATE daee::core daee_warnings)
if(WIN32)
    target_link_libraries(daee_benchmarks PRIVATE winmm)    # timeBeginPeriod
endif()
