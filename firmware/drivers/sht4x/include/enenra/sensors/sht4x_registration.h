#pragma once

/// @file
/// @brief Static SHT4x family provider registration seam.

#include "enenra/core/sensor_registry.h"

namespace enenra::sensors {

[[nodiscard]] core::ProviderRegistryStatus register_sht4x_provider(
    core::SensorProviderRegistry& registry) noexcept;

}  // namespace enenra::sensors
