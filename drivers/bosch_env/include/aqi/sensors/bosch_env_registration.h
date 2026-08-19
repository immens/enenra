#pragma once

/// @file
/// @brief Public static-registration seam for the optional Bosch component.

#include "aqi/core/sensor_registry.h"

namespace aqi::sensors {

/// Adds the statically owned BME280/BMP280 provider to the common registry.
[[nodiscard]] core::ProviderRegistryStatus register_bosch_environmental_provider(
    core::SensorProviderRegistry& registry) noexcept;

}  // namespace aqi::sensors
