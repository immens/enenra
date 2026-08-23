#pragma once

/// @file
/// @brief Public SCD30 provider-registration seam.

#include "enenra/core/sensor_registry.h"

namespace enenra::sensors {

[[nodiscard]] core::ProviderRegistryStatus register_scd30_provider(
    core::SensorProviderRegistry& registry) noexcept;

}  // namespace enenra::sensors
