add_executable(bosch_env_test
    bosch_scd41_input_test.cpp
    bosch_protocol_test.cpp
    bosch_driver_test.cpp
)
target_link_libraries(bosch_env_test PRIVATE bosch_env_host scd4x_host aqi_doctest_main)
aqi_configure_host_target(bosch_env_test)
add_test(NAME bosch_env_test COMMAND bosch_env_test)
