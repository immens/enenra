#pragma once

/// @file
/// @brief Shared input and command handling for SCD pressure compensation.

#include <cstdint>
#include <optional>

#include "enenra/core/sensor_driver.h"

namespace enenra::sensors {

struct ScdPressureInput {
  core::DriverInputDiagnostic diagnostic{.capability = core::CapabilityId::atmospheric_pressure};
  // A sensor restart invalidates the applied word but preserves diagnostic history.
  std::optional<std::uint16_t> applied_hpa;

  struct Availability {
    bool active;
    bool polling;
    core::DriverState state;
    core::MonotonicTimeMs next_action_ms;
  };

  /// A result completes the update. Otherwise write pressure_hpa and pass the outcome to finish.
  [[nodiscard]] std::optional<core::DriverInputResult> prepare(
      const core::DriverInputUpdate& update, const core::DriverInputDescriptor& descriptor,
      core::MonotonicTimeMs now_ms, Availability availability,
      std::uint16_t& pressure_hpa) noexcept;

  [[nodiscard]] core::DriverInputResult finish(core::IoResult io, std::uint16_t pressure_hpa,
                                               const core::DriverInputUpdate& update,
                                               core::MonotonicTimeMs now_ms,
                                               const core::DriverInputDescriptor& descriptor,
                                               core::MonotonicTimeMs next_action_ms) noexcept;
};

}  // namespace enenra::sensors
