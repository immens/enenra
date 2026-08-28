add_executable(weather_service_test weather_service_test.cpp)
target_link_libraries(weather_service_test PRIVATE
    enenra_doctest_main
    weather_service_host
)
enenra_configure_host_target(weather_service_test)
add_test(NAME weather_service_test COMMAND weather_service_test)
