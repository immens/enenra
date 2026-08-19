#pragma once

/// @file
/// @brief Shared bounded sensor lifecycle and recovery policy state.

#include <cstdint>

#include "aqi/core/sensor_driver.h"

namespace aqi::core {

enum class RecoveryAction : std::uint8_t {
  continue_acquisition,
  start_recovery,
  retry_recovery,
  wait_for_reprobe,
};

struct RecoveryDirective {
  RecoveryAction action{RecoveryAction::continue_acquisition};
  MonotonicTimeMs delay_ms{};
  std::uint8_t recovery_cycle{};
};

/// Owns lifecycle/error/recovery policy state shared by sensor drivers. Device
/// command phases and deadlines remain in the concrete driver.
class DriverLifecycle final {
 public:
  void configure(const DriverTimingProfile& profile) noexcept;
  void detected() noexcept;
  void initializing() noexcept;
  /// Records a validated warm-up sample without making the driver operational.
  void initialization_measurement_accepted(MonotonicTimeMs now_ms) noexcept;
  void unavailable() noexcept;
  void measurement_accepted(MonotonicTimeMs now_ms) noexcept;
  void communication_succeeded() noexcept;

  [[nodiscard]] RecoveryDirective acquisition_failed(OperationStatus status) noexcept;
  [[nodiscard]] RecoveryDirective begin_recovery(OperationStatus status) noexcept;
  [[nodiscard]] RecoveryDirective recovery_failed(OperationStatus status,
                                                  bool reprobe_attempt) noexcept;
  void recovery_succeeded() noexcept;

  [[nodiscard]] DriverState state() const noexcept;
  [[nodiscard]] DriverDiagnosticSnapshot diagnostics(
      bool automatic_self_calibration_enabled = false) const noexcept;

 private:
  [[nodiscard]] MonotonicTimeMs recovery_delay(std::uint8_t cycle) const noexcept;

  DriverTimingProfile profile_{};
  DriverState state_{DriverState::unavailable};
  MonotonicTimeMs last_success_ms_{};
  OperationStatus last_error_{OperationStatus::ok};
  std::uint32_t consecutive_errors_{};
  std::uint8_t recovery_cycle_{};
};

}  // namespace aqi::core
