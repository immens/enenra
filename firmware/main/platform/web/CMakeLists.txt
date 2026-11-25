# Mandatory target-only adapter for the local Web service.
idf_component_register(
    SRC_DIRS "."
    INCLUDE_DIRS "."
    REQUIRES diagnostics esp_http_server esp_timer freertos owner_auth weather_service web_status
    PRIV_REQUIRES esp_hw_support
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
