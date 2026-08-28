add_executable(system_time_tests
    system_time_test.cpp
)

target_link_libraries(system_time_tests PRIVATE
    enenra_doctest_main
    system_time_host
)

enenra_configure_host_target(system_time_tests)
add_test(NAME system_time_tests COMMAND system_time_tests)
