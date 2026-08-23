#pragma once

/// @file
/// @brief Public SGP30 provider-registration seam.

#include "enenra/core/sensor_registry.h"

namespace enenra::sensors {

[[nodiscard]] core::ProviderRegistryStatus register_sgp30_provider(
    core::SensorProviderRegistry& registry) noexcept;

}  // namespace enenra::sensors
