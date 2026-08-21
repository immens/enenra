#pragma once

/// @file
/// @brief Public static-registration seam for the optional SCD4x component.

#include "aqi/core/sensor_registry.h"

namespace aqi::sensors {

/// Adds the statically owned SCD41 provider to the common registry.
[[nodiscard]] core::ProviderRegistryStatus register_scd41_provider(
    core::SensorProviderRegistry& registry) noexcept;

}  // namespace aqi::sensors
