#pragma once

/// @file
/// @brief Shared device fault classification for the Status and Devices pages.

#include "enenra/core/station_model.h"

namespace enenra::presentation {

// The Status triangle must always lead to a visible fault in Devices.
[[nodiscard]] inline bool display_device_fault(const core::StationDeviceSnapshot& device) noexcept {
  const auto& health = device.health;
  return health.state == core::DriverState::failed || health.state == core::DriverState::degraded ||
         health.state == core::DriverState::unavailable ||
         (health.device_status.available && health.device_status.fault_mask != 0U);
}

}  // namespace enenra::presentation
