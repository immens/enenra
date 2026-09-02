add_executable(sht4x_test
    sht4x_protocol_test.cpp
    sht4x_driver_test.cpp
)
target_link_libraries(sht4x_test PRIVATE sht4x_host enenra_doctest_main)
enenra_configure_host_target(sht4x_test)
add_test(NAME sht4x_test COMMAND sht4x_test)
