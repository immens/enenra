#pragma once

/// @file
/// @brief Public SPS30 provider-registration seam.

#include "aqi/core/sensor_registry.h"

namespace aqi::sensors {

[[nodiscard]] core::ProviderRegistryStatus register_sps30_provider(
    core::SensorProviderRegistry& registry) noexcept;

}  // namespace aqi::sensors
