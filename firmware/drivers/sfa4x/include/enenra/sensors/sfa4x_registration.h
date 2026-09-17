#pragma once

/// @file
/// @brief Static SFA4x provider registration seam for station composition.

#include "enenra/core/sensor_registry.h"

namespace enenra::sensors {

[[nodiscard]] core::ProviderRegistryStatus register_sfa4x_provider(
    core::SensorProviderRegistry& registry) noexcept;

}  // namespace enenra::sensors
