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
    enenra_configure_component(${COMPONENT_LIB})
endif()
