set(scd4x_source_directories)

if(CONFIG_AQI_DRIVER_SCD41)
    list(APPEND scd4x_source_directories "scd4x" "target/esp32")
endif()

idf_component_register(
    SRC_DIRS ${scd4x_source_directories}
    INCLUDE_DIRS "include"
    PRIV_INCLUDE_DIRS "scd4x"
    REQUIRES aqi_core esp_driver_gpio esp_driver_i2c esp_timer freertos log
)

if(CONFIG_AQI_DRIVER_SCD41)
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
