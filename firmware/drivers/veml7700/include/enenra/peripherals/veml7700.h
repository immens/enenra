#pragma once

/// @file
/// @brief Fixed-storage VEML7700 board-peripheral lifecycle; no environmental sensor registration.

#include "enenra/core/ambient_light.h"

namespace enenra::peripherals {

/// Single station-task owner. The caller supplies an already attached 0x10 endpoint on I2C1.
/// service() issues at most one bounded transaction; it never sleeps or allocates. Call at/after
/// next_action_ms(). start() resets only this peripheral's boot evidence, never inventory or NVS.
class Veml7700 final {
 public:
  static constexpr std::uint8_t kAddress = 0x10;
  void start(core::MonotonicTimeMs now_ms) noexcept;
  /// Run only the immediately ready boot steps so integration can overlap panel setup.
  /// Stop at the first failure or settling deadline. Resume with service() as usual.
  void start_conversion(core::II2cBus& bus, core::MonotonicTimeMs (&now_ms)() noexcept) noexcept;
  void service(core::II2cBus& bus, core::MonotonicTimeMs now_ms) noexcept;
  [[nodiscard]] core::MonotonicTimeMs next_action_ms() const noexcept { return next_action_ms_; }
  [[nodiscard]] const core::AmbientLightSnapshot& snapshot() const noexcept { return snapshot_; }

 private:
  enum class Phase : std::uint8_t {
    identify,
    configure,
    power_saving,
    enable,
    verify,
    verify_power,
    sample
  };
  void fail(core::OperationError error, core::MonotonicTimeMs now_ms) noexcept;
  struct Request {
    std::uint8_t reg{};
    std::uint16_t setting{};
    core::OperationContext context{core::OperationContext::configuration};
    bool writing{};
  };
  [[nodiscard]] static Request request(Phase phase) noexcept;
  core::AmbientLightSnapshot snapshot_{};
  core::MonotonicTimeMs next_action_ms_{};
  Phase phase_{Phase::identify};
};

}  // namespace enenra::peripherals
