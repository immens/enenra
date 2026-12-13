# Explicit host-only capacity fixture shared by host tests and the SDL workbench.
function(enenra_set_host_profile target inventory_capacity)
    target_compile_definitions(${target} PUBLIC
        ENENRA_PROFILE_SENSOR_PROVIDER_COUNT=8
        ENENRA_PROFILE_SENSOR_DRIVER_COUNT=8
        ENENRA_PROFILE_SENSOR_ENDPOINT_COUNT=11
        ENENRA_PROFILE_SENSOR_SOURCE_COUNT=26
        ENENRA_PROFILE_DRIVER_INPUT_COUNT=5
        ENENRA_PROFILE_ACCEPTED_INVENTORY_COUNT=${inventory_capacity}
        ENENRA_PROFILE_CONFIGURATION_SETTING_COUNT=25
        ENENRA_PROFILE_CONFIGURATION_VALUE_BYTE_COUNT=2322
    )
endfunction()
