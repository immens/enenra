#pragma once

/// @file
/// @brief Shared validation and unchanged-result handling for SCD pressure compensation.

#include <cstdint>
#include <optional>

#include "enenra/core/sensor_driver.h"

namespace enenra::sensors {

/// Records the observation. A result means the driver need not prepare a pressure command.
[[nodiscard]] std::optional<core::DriverInputResult> check_scd_pressure_input(
    const core::DriverInputUpdate& update, const core::DriverInputDescriptor& descriptor,
    core::MonotonicTimeMs now_ms, core::DriverInputDiagnostic& diagnostic) noexcept;

/// Compares encoded words in the current initialization without changing physical-application
/// evidence.
[[nodiscard]] std::optional<core::DriverInputResult> unchanged_scd_pressure_input(
    std::uint16_t pressure_hpa, std::uint16_t last_pressure_hpa, bool has_last_pressure,
    core::DriverInputDiagnostic& diagnostic) noexcept;

}  // namespace enenra::sensors
