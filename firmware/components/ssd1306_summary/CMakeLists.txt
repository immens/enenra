set(ssd1306_summary_source_directories)

if(CONFIG_ENENRA_OUTPUT_SSD1306)
    list(APPEND ssd1306_summary_source_directories "ssd1306_summary" "ssd1306_bootstrap")
endif()

idf_component_register(
    SRC_DIRS ${ssd1306_summary_source_directories}
    INCLUDE_DIRS "include"
    REQUIRES enenra_core network_service
)

if(CONFIG_ENENRA_OUTPUT_SSD1306)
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
