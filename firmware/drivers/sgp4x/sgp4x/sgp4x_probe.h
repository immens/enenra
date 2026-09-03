#pragma once

/// @file
/// @brief Shared non-blocking positive family identification for discovery and recovery.

#include "enenra/core/sensor_driver.h"
#include "sgp4x_protocol.h"

namespace enenra::sensors::sgp4x {

class Probe final {
 public:
  void begin(core::ProbeEndpoint endpoint, core::MonotonicTimeMs now_ms) noexcept;
  [[nodiscard]] core::ProbeResult step(core::II2cBus& bus, core::MonotonicTimeMs now_ms) noexcept;
  [[nodiscard]] Model model() const noexcept;
  [[nodiscard]] const core::ProbeResult& result() const noexcept;
  [[nodiscard]] core::OperationError error() const noexcept;

 private:
  enum class Phase : std::uint8_t {
    off,
    serial_command,
    serial_read,
    model_command,
    model_read,
    settle,
    done
  };
  [[nodiscard]] core::ProbeResult finish(core::OperationStatus status,
                                         core::IoResult io = {}) noexcept;
  [[nodiscard]] core::ProbeResult model_command(core::II2cBus& bus,
                                                core::MonotonicTimeMs now_ms) noexcept;
  [[nodiscard]] core::ProbeResult model_read(core::II2cBus& bus,
                                             core::MonotonicTimeMs now_ms) noexcept;
  core::ProbeResult result_{};
  core::OperationError error_{};
  Phase phase_{Phase::done};
  Model model_{Model::sgp41};
  core::MonotonicTimeMs model_command_ms_{};
};

}  // namespace enenra::sensors::sgp4x
