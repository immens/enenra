set(absolute_humidity_sources)
if(CONFIG_ENENRA_DRIVER_SGP30)
    list(APPEND absolute_humidity_sources
        "absolute_humidity/absolute_humidity.cpp"
    )
endif()

# Keep the public dependency visible during ESP-IDF's early component discovery.
# Only the evaluator implementation disappears when its sole consumer is disabled.
idf_component_register(
    SRCS ${absolute_humidity_sources}
    INCLUDE_DIRS "include"
    REQUIRES enenra_core
)

if(CONFIG_ENENRA_DRIVER_SGP30)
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
