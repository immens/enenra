add_executable(enenra_core_smoke_test core_smoke_test.cpp)
target_link_libraries(enenra_core_smoke_test PRIVATE enenra_core_host enenra_doctest_main)
enenra_configure_host_target(enenra_core_smoke_test)
add_test(NAME enenra_core_smoke_test COMMAND enenra_core_smoke_test)

add_executable(enenra_pipeline_test
    pipeline/absolute_humidity_test.cpp
    pipeline/aggregator_test.cpp
    pipeline/attention_test.cpp
    pipeline/attention_contract_test.cpp
    pipeline/evaluator_test.cpp
)
target_link_libraries(enenra_pipeline_test PRIVATE absolute_humidity_host enenra_core_host
    enenra_doctest_main)
enenra_configure_host_target(enenra_pipeline_test)
add_test(NAME enenra_pipeline_test COMMAND enenra_pipeline_test)

add_executable(sensor_registry_test
    sensor_registry_test.cpp
    driver_input_test.cpp
    driver_lifecycle_test.cpp
    maintenance_test.cpp
)
target_link_libraries(sensor_registry_test PRIVATE enenra_core_host enenra_doctest_main)
enenra_configure_host_target(sensor_registry_test)
add_test(NAME sensor_registry_test COMMAND sensor_registry_test)

add_executable(station_model_test station_model_test.cpp)
target_link_libraries(station_model_test PRIVATE enenra_core_host enenra_doctest_main)
enenra_configure_host_target(station_model_test)
add_test(NAME station_model_test COMMAND station_model_test)

add_executable(inventory_test inventory_test.cpp system_control_test.cpp)
target_link_libraries(inventory_test PRIVATE enenra_core_host enenra_doctest_main)
enenra_configure_host_target(inventory_test)
add_test(NAME inventory_test COMMAND inventory_test)

add_executable(configuration_test configuration_test.cpp)
target_link_libraries(configuration_test PRIVATE
    enenra_core_host
    enenra_doctest_main
)
enenra_configure_host_target(configuration_test)
add_test(NAME configuration_test COMMAND configuration_test)

add_executable(system_health_test
    system_health_test.cpp
    platform_diagnostics_test.cpp
    significant_events_test.cpp
)
target_link_libraries(system_health_test PRIVATE enenra_core_host enenra_doctest_main)
enenra_configure_host_target(system_health_test)
add_test(NAME system_health_test COMMAND system_health_test)
