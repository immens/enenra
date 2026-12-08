set(bme280_bmp280_source_directories)

if(CONFIG_ENENRA_DRIVER_BME280_BMP280)
    list(APPEND bme280_bmp280_source_directories "bme280_bmp280")
endif()

idf_component_register(
    SRC_DIRS ${bme280_bmp280_source_directories}
    INCLUDE_DIRS "include"
    PRIV_INCLUDE_DIRS "bme280_bmp280"
    REQUIRES enenra_core
)

if(CONFIG_ENENRA_DRIVER_BME280_BMP280)
    enenra_configure_component(${COMPONENT_LIB})
endif()
