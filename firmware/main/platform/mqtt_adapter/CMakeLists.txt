# Mandatory private ESP-MQTT adapter for the runtime-optional telemetry output.
idf_component_register(
    SRC_DIRS "."
    INCLUDE_DIRS "."
    REQUIRES mqtt_telemetry mqtt esp_timer
)

enenra_enable_diagnostic_logging(${COMPONENT_LIB})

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
