set(trend_history_source_directories)

if(CONFIG_ENENRA_SERVICE_HISTORY)
    list(APPEND trend_history_source_directories "trend_history")
endif()

idf_component_register(
    SRC_DIRS ${trend_history_source_directories}
    INCLUDE_DIRS "include"
    REQUIRES enenra_core
)

if(CONFIG_ENENRA_SERVICE_HISTORY)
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
