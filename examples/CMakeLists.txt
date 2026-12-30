find_package(Threads REQUIRED)

add_executable(daee_data_race_demo data_race/main.cpp)
target_link_libraries(daee_data_race_demo PRIVATE daee_warnings Threads::Threads)

# The demo contains a deliberate data race. Under ThreadSanitizer, the test
# passes only if the race is reported, which proves that the tool is working.
if(BUILD_TESTING AND DAEE_ENABLE_TSAN)
    add_test(NAME ThreadSanitizer.DetectsDataRace COMMAND daee_data_race_demo)
    set_tests_properties(ThreadSanitizer.DetectsDataRace PROPERTIES
        PASS_REGULAR_EXPRESSION "ThreadSanitizer: data race"
        TIMEOUT 60)
endif()
