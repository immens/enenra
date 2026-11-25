#pragma once

/// @file
/// @brief Static BMP58x provider registration seam.

#include "enenra/core/sensor_registry.h"

namespace enenra::sensors {

[[nodiscard]] core::ProviderRegistryStatus register_bmp58x_provider(
    core::SensorProviderRegistry& registry) noexcept;

}  // namespace enenra::sensors
