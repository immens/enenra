# This directory is an optional ESP-IDF component as well as the private
# target-adapter subtree. The project root selects it only when
# ENENRA_SERVICE_NETWORK is enabled, so its Wi-Fi/netif dependency closure is
# absent from disabled builds.
idf_component_register(
    SRCS "esp_wifi_platform.cpp"
    INCLUDE_DIRS "."
    REQUIRES network_service esp_event esp_hw_support esp_netif esp_wifi mdns
)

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
