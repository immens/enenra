#pragma once

/// @file
/// @brief Board-owned ambient-light diagnostics, independent of environmental metrics/inventory.

#include "enenra/core/sensor_driver.h"

namespace enenra::core {

enum class AmbientLightState : std::uint8_t { disabled, initializing, operational, unavailable };

/// Latest observation and boot-lifetime error evidence. Owned by the station task; consumers copy
/// it. Lux is an estimate at the sensor, not a calibrated room measurement. A saturated sample is a
/// lower bound, not a device fault. Failed reads retain the last sample, but it is not current
/// unless the state is operational and its monotonic age is at most kAmbientLightMaximumAgeMs.
struct AmbientLightSnapshot {
  AmbientLightState state{AmbientLightState::disabled};
  bool identified{};
  bool has_sample{};
  bool saturated{};
  std::uint16_t device_id{};
  std::uint16_t raw{};
  float illuminance_lux{};
  MonotonicTimeMs sampled_ms{};
  OperationError last_error{};
  OperationError last_failure{};
  MonotonicTimeMs last_failure_ms{};
  std::uint32_t error_count{};
};

inline constexpr MonotonicTimeMs kAmbientLightMaximumAgeMs = 3'000;

[[nodiscard]] constexpr bool ambient_light_current(const AmbientLightSnapshot& value,
                                                   const MonotonicTimeMs now_ms) noexcept {
  return value.has_sample && value.state == AmbientLightState::operational &&
         monotonic_elapsed(now_ms, value.sampled_ms) <= kAmbientLightMaximumAgeMs;
}

[[nodiscard]] constexpr const char* to_string(const AmbientLightState value) noexcept {
  switch (value) {
    case AmbientLightState::disabled:
      return "disabled";
    case AmbientLightState::initializing:
      return "initializing";
    case AmbientLightState::operational:
      return "operational";
    case AmbientLightState::unavailable:
      return "unavailable";
  }
  return "unavailable";
}

}  // namespace enenra::core
