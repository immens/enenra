add_executable(system_location_tests
    system_location_test.cpp
)

target_link_libraries(system_location_tests PRIVATE
    enenra_doctest_main
    system_location_host
)

enenra_configure_host_target(system_location_tests)
add_test(NAME system_location_tests COMMAND system_location_tests)
