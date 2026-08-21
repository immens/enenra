#pragma once

/// @file
/// @brief Public static-registration seam for the optional BME280/BMP280 component.

#include "aqi/core/sensor_registry.h"

namespace aqi::sensors {

/// Adds the statically owned BME280/BMP280 provider to the common registry.
[[nodiscard]] core::ProviderRegistryStatus register_bme280_bmp280_provider(
    core::SensorProviderRegistry& registry) noexcept;

}  // namespace aqi::sensors
