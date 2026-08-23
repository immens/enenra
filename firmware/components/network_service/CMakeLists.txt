set(network_service_source_directories)

if(ENENRA_NETWORK_COMPONENT_GRAPH)
    list(APPEND network_service_source_directories "network_service")
endif()

idf_component_register(
    SRC_DIRS ${network_service_source_directories}
    INCLUDE_DIRS "include"
    REQUIRES enenra_core
)

if(ENENRA_NETWORK_COMPONENT_GRAPH)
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
