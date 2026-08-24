# This target-only adapter is selected by the early Kconfig-derived component graph. Disabled
# profiles therefore omit both this implementation and ESP-IDF's HTTP-server dependency closure.
idf_component_register(
    SRCS "web_status_http.cpp"
    INCLUDE_DIRS "."
    REQUIRES diagnostics esp_http_server esp_timer freertos web_status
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
