add_executable(connection_reminder_test connection_reminder_test.cpp)
target_include_directories(connection_reminder_test PRIVATE ../../../../main)
target_link_libraries(connection_reminder_test PRIVATE
    network_service_host mqtt_telemetry_host weather_service_host enenra_doctest_main
)
enenra_configure_host_target(connection_reminder_test)
add_test(NAME connection_reminder_test COMMAND connection_reminder_test)

add_library(full_source_catalogue INTERFACE)
target_include_directories(full_source_catalogue INTERFACE ../../../../main)
target_compile_definitions(full_source_catalogue INTERFACE
    CONFIG_ENENRA_DRIVER_SCD4X=1
    CONFIG_ENENRA_DRIVER_SHT4X=1
    CONFIG_ENENRA_DRIVER_SCD30=1
    CONFIG_ENENRA_DRIVER_BME280_BMP280=1
    CONFIG_ENENRA_DRIVER_BMP58X=1
    CONFIG_ENENRA_DRIVER_SGP30=1
    CONFIG_ENENRA_DRIVER_SGP4X=1
    CONFIG_ENENRA_DRIVER_SFA4X=1
    CONFIG_ENENRA_DRIVER_SPS30=1
)
add_executable(source_preferences_test source_preferences_test.cpp)
target_link_libraries(source_preferences_test PRIVATE full_source_catalogue enenra_core_host enenra_doctest_main)
enenra_configure_host_target(source_preferences_test)
add_test(NAME source_preferences_test COMMAND source_preferences_test)

add_executable(source_preferences_subset_test source_preferences_test.cpp)
target_include_directories(source_preferences_subset_test PRIVATE ../../../../main)
target_compile_definitions(source_preferences_subset_test PRIVATE
    ENENRA_SOURCE_PREFERENCE_SUBSET_TEST=1
    CONFIG_ENENRA_DRIVER_SCD4X=1
    CONFIG_ENENRA_DRIVER_SHT4X=0
    CONFIG_ENENRA_DRIVER_SCD30=0
    CONFIG_ENENRA_DRIVER_BME280_BMP280=1
    CONFIG_ENENRA_DRIVER_SGP30=0
    CONFIG_ENENRA_DRIVER_SGP4X=0
    CONFIG_ENENRA_DRIVER_SFA4X=0
    CONFIG_ENENRA_DRIVER_SPS30=0
)
target_link_libraries(source_preferences_subset_test PRIVATE enenra_core_host enenra_doctest_main)
enenra_configure_host_target(source_preferences_subset_test)
add_test(NAME source_preferences_subset_test COMMAND source_preferences_subset_test)
