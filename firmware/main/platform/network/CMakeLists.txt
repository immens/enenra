# Mandatory private target adapter for the station network service.
idf_component_register(
    SRC_DIRS "."
    INCLUDE_DIRS "."
    REQUIRES network_service esp_event esp_hw_support esp_netif esp_wifi lwip mdns nvs_flash
    PRIV_REQUIRES esp_timer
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
