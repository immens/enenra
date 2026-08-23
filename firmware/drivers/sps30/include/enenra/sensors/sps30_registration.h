#pragma once

/// @file
/// @brief Public SPS30 provider-registration seam.

#include "enenra/core/sensor_registry.h"

namespace enenra::sensors {

[[nodiscard]] core::ProviderRegistryStatus register_sps30_provider(
    core::SensorProviderRegistry& registry) noexcept;

}  // namespace enenra::sensors
