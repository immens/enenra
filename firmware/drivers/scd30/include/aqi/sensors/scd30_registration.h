#pragma once

/// @file
/// @brief Public SCD30 provider-registration seam.

#include "aqi/core/sensor_registry.h"

namespace aqi::sensors {

[[nodiscard]] core::ProviderRegistryStatus register_scd30_provider(
    core::SensorProviderRegistry& registry) noexcept;

}  // namespace aqi::sensors
