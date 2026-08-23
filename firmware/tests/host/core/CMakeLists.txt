add_executable(aqi_core_smoke_test core_smoke_test.cpp)
target_link_libraries(aqi_core_smoke_test PRIVATE aqi_core_host aqi_doctest_main)
aqi_configure_host_target(aqi_core_smoke_test)
add_test(NAME aqi_core_smoke_test COMMAND aqi_core_smoke_test)

add_executable(aqi_pipeline_test
    pipeline/absolute_humidity_test.cpp
    pipeline/aggregator_test.cpp
    pipeline/attention_test.cpp
    pipeline/evaluator_test.cpp
)
target_link_libraries(aqi_pipeline_test PRIVATE aqi_core_host aqi_doctest_main)
aqi_configure_host_target(aqi_pipeline_test)
add_test(NAME aqi_pipeline_test COMMAND aqi_pipeline_test)

add_executable(sensor_registry_test
    sensor_registry_test.cpp
    driver_input_test.cpp
    driver_lifecycle_test.cpp
)
target_link_libraries(sensor_registry_test PRIVATE aqi_core_host aqi_doctest_main)
aqi_configure_host_target(sensor_registry_test)
add_test(NAME sensor_registry_test COMMAND sensor_registry_test)

add_executable(station_model_test station_model_test.cpp)
target_link_libraries(station_model_test PRIVATE aqi_core_host aqi_doctest_main)
aqi_configure_host_target(station_model_test)
add_test(NAME station_model_test COMMAND station_model_test)

add_executable(inventory_test inventory_test.cpp system_control_test.cpp)
target_link_libraries(inventory_test PRIVATE aqi_core_host aqi_doctest_main)
aqi_configure_host_target(inventory_test)
add_test(NAME inventory_test COMMAND inventory_test)
