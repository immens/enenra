set(enenra_time_zone_csv "${CMAKE_CURRENT_LIST_DIR}/data/iana_posix_tz.csv")
set(enenra_time_zone_generator "${CMAKE_CURRENT_LIST_DIR}/../../../tools/generate-time-zone-table.py")
set(enenra_generated_directory "${CMAKE_CURRENT_BINARY_DIR}/generated")
set(enenra_generated_time_zones "${enenra_generated_directory}/time_zone_catalog.cpp")

idf_component_register(
    SRC_DIRS "system_time"
    INCLUDE_DIRS "include"
    REQUIRES enenra_core
)

add_custom_command(
    OUTPUT "${enenra_generated_time_zones}"
    COMMAND "${PYTHON}" "${enenra_time_zone_generator}"
        --input "${enenra_time_zone_csv}"
        --output "${enenra_generated_time_zones}"
    DEPENDS "${enenra_time_zone_generator}" "${enenra_time_zone_csv}"
    VERBATIM
)
set_source_files_properties("${enenra_generated_time_zones}" PROPERTIES GENERATED TRUE)
target_sources(${COMPONENT_LIB} PRIVATE "${enenra_generated_time_zones}")

enenra_configure_component(${COMPONENT_LIB})
