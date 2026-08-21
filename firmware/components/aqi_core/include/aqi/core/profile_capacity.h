#pragma once

/// @file
/// @brief Compile-time fixed-storage capacities derived from the configured feature profile.

#include <cstddef>

#if !defined(AQI_PROFILE_SENSOR_PROVIDER_COUNT) || !defined(AQI_PROFILE_SENSOR_DRIVER_COUNT) || \
    !defined(AQI_PROFILE_SENSOR_ENDPOINT_COUNT) || !defined(AQI_PROFILE_SENSOR_SOURCE_COUNT) || \
    !defined(AQI_PROFILE_DRIVER_INPUT_COUNT) || !defined(AQI_PROFILE_ACCEPTED_INVENTORY_COUNT)
#error "The build frontend must define the complete AQI sensor capacity profile"
#endif

namespace aqi::core {

/// Number of provider objects that the configured components can register.
inline constexpr std::size_t kSensorProviderCapacity = AQI_PROFILE_SENSOR_PROVIDER_COUNT;
/// Number of physical driver instances that the configured profile can create.
inline constexpr std::size_t kSensorDriverCapacity = AQI_PROFILE_SENSOR_DRIVER_COUNT;
/// Number of distinct I2C endpoint descriptors exposed by configured providers.
inline constexpr std::size_t kSensorEndpointCapacity = AQI_PROFILE_SENSOR_ENDPOINT_COUNT;
/// Total source descriptors exposed by every possible configured driver instance.
inline constexpr std::size_t kSensorSourceCapacity = AQI_PROFILE_SENSOR_SOURCE_COUNT;
/// Total input descriptors consumed by every possible configured driver instance.
inline constexpr std::size_t kDriverInputCapacity = AQI_PROFILE_DRIVER_INPUT_COUNT;
/// Number of accepted devices representable across every driver family known to this firmware tree.
/// Unlike live-driver capacity, this remains available when a family is disabled so its persisted
/// accepted device can remain visible as an unavailable build/profile fault.
inline constexpr std::size_t kAcceptedInventoryCapacity = AQI_PROFILE_ACCEPTED_INVENTORY_COUNT;

// Every unique external producer must satisfy at least one input descriptor. The total descriptor
// count is therefore a safe exact-profile upper bound without requiring a global capability union
// in Kconfig.
inline constexpr std::size_t kExternalInputProducerCapacity = kDriverInputCapacity;

}  // namespace aqi::core
