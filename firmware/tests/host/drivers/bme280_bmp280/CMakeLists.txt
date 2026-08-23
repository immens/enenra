add_executable(bme280_bmp280_test
    bme280_bmp280_scd41_input_test.cpp
    bme280_bmp280_protocol_test.cpp
    bme280_bmp280_driver_test.cpp
)
target_link_libraries(bme280_bmp280_test PRIVATE bme280_bmp280_host scd4x_host enenra_doctest_main)
enenra_configure_host_target(bme280_bmp280_test)
add_test(NAME bme280_bmp280_test COMMAND bme280_bmp280_test)
