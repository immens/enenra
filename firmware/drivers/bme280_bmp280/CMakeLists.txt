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
    set_property(TARGET ${COMPONENT_LIB} PROPERTY CXX_STANDARD 20)
    set_property(TARGET ${COMPONENT_LIB} PROPERTY CXX_STANDARD_REQUIRED ON)
    set_property(TARGET ${COMPONENT_LIB} PROPERTY CXX_EXTENSIONS ON)

    target_compile_options(${COMPONENT_LIB} PRIVATE
        -std=gnu++20
        -Wall
        -Wextra
        -Werror
        -Wvla
        -Wframe-larger-than=1024
        -fno-exceptions
        -fno-rtti
    )
endif()
