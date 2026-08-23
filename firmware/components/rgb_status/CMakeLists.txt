set(rgb_status_source_directories)

if(CONFIG_ENENRA_OUTPUT_RGB)
    list(APPEND rgb_status_source_directories "rgb_status")
endif()

idf_component_register(
    SRC_DIRS ${rgb_status_source_directories}
    INCLUDE_DIRS "include"
    PRIV_INCLUDE_DIRS "rgb_status"
    REQUIRES enenra_core esp_driver_rmt
)

if(CONFIG_ENENRA_OUTPUT_RGB)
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
