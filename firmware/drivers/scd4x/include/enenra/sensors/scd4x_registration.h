#pragma once

/// @file
/// @brief Public static-registration seam for the optional SCD4x component.

#include "enenra/core/sensor_registry.h"

namespace enenra::sensors {

/// Adds the statically owned SCD4x family provider to the common registry.
[[nodiscard]] core::ProviderRegistryStatus register_scd4x_provider(
    core::SensorProviderRegistry& registry) noexcept;

}  // namespace enenra::sensors
