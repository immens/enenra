set(bosch_env_source_directories)

if(CONFIG_AQI_DRIVER_BOSCH_ENV)
    list(APPEND bosch_env_source_directories "bosch_env")
endif()

idf_component_register(
    SRC_DIRS ${bosch_env_source_directories}
    INCLUDE_DIRS "include"
    PRIV_INCLUDE_DIRS "bosch_env"
    REQUIRES aqi_core
)

if(CONFIG_AQI_DRIVER_BOSCH_ENV)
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
