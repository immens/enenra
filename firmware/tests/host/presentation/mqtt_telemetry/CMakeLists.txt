add_executable(mqtt_telemetry_test mqtt_telemetry_test.cpp)
target_link_libraries(mqtt_telemetry_test PRIVATE
    enenra_doctest_main
    mqtt_telemetry_host
)
enenra_configure_host_target(mqtt_telemetry_test)
add_test(NAME mqtt_telemetry_test COMMAND mqtt_telemetry_test)
