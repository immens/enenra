#pragma once

/// @file
/// @brief Public SGP4x provider-registration seam.

#include "enenra/core/sensor_registry.h"

namespace enenra::sensors {

[[nodiscard]] core::ProviderRegistryStatus register_sgp4x_provider(
    core::SensorProviderRegistry& registry) noexcept;

}  // namespace enenra::sensors
