#include "aqi/core/driver_lifecycle.h"

#include <algorithm>
#include <cstddef>

namespace aqi::core {

void DriverLifecycle::configure(const DriverTimingProfile& profile) noexcept {
  profile_ = profile;
  state_ = DriverState::unavailable;
  last_success_ms_ = 0;
  last_error_ = OperationStatus::ok;
  consecutive_errors_ = 0;
  recovery_cycle_ = 0;
}

void DriverLifecycle::detected() noexcept {
  state_ = DriverState::detected;
  last_error_ = OperationStatus::ok;
  consecutive_errors_ = 0;
  recovery_cycle_ = 0;
}

void DriverLifecycle::initializing() noexcept {
  state_ = DriverState::initializing;
  last_error_ = OperationStatus::ok;
  consecutive_errors_ = 0;
  recovery_cycle_ = 0;
}

void DriverLifecycle::initialization_measurement_accepted(const MonotonicTimeMs now_ms) noexcept {
  state_ = DriverState::initializing;
  last_success_ms_ = now_ms;
  last_error_ = OperationStatus::ok;
  consecutive_errors_ = 0;
}

void DriverLifecycle::unavailable() noexcept { state_ = DriverState::unavailable; }

void DriverLifecycle::measurement_accepted(const MonotonicTimeMs now_ms) noexcept {
  state_ = DriverState::operational;
  last_success_ms_ = now_ms;
  last_error_ = OperationStatus::ok;
  consecutive_errors_ = 0;
}

void DriverLifecycle::communication_succeeded() noexcept { consecutive_errors_ = 0; }

RecoveryDirective DriverLifecycle::acquisition_failed(const OperationStatus status) noexcept {
  last_error_ = status;
  ++consecutive_errors_;
  const std::uint8_t threshold = std::max<std::uint8_t>(profile_.consecutive_errors_before_recovery,
                                                        static_cast<std::uint8_t>(1));
  if (consecutive_errors_ < threshold) {
    return {};
  }
  return begin_recovery(status);
}

RecoveryDirective DriverLifecycle::begin_recovery(const OperationStatus status) noexcept {
  state_ = DriverState::degraded;
  last_error_ = status;
  recovery_cycle_ = 0;
  return {
      .action = RecoveryAction::start_recovery,
      .delay_ms = recovery_delay(recovery_cycle_),
      .recovery_cycle = recovery_cycle_,
  };
}

RecoveryDirective DriverLifecycle::recovery_failed(const OperationStatus status,
                                                   const bool reprobe_attempt) noexcept {
  last_error_ = status;
  if (reprobe_attempt) {
    state_ = DriverState::failed;
    return {
        .action = RecoveryAction::wait_for_reprobe,
        .delay_ms = profile_.failed_reprobe_ms,
        .recovery_cycle = recovery_cycle_,
    };
  }

  ++recovery_cycle_;
  if (recovery_cycle_ >= profile_.recovery_delay_count) {
    state_ = DriverState::failed;
    return {
        .action = RecoveryAction::wait_for_reprobe,
        .delay_ms = profile_.failed_reprobe_ms,
        .recovery_cycle = recovery_cycle_,
    };
  }
  return {
      .action = RecoveryAction::retry_recovery,
      .delay_ms = recovery_delay(recovery_cycle_),
      .recovery_cycle = recovery_cycle_,
  };
}

void DriverLifecycle::recovery_succeeded() noexcept { initializing(); }

DriverState DriverLifecycle::state() const noexcept { return state_; }

DriverDiagnosticSnapshot DriverLifecycle::diagnostics(
    const bool automatic_self_calibration_enabled) const noexcept {
  return {
      .state = state_,
      .last_success_ms = last_success_ms_,
      .last_error = last_error_,
      .consecutive_errors = consecutive_errors_,
      .recovery_cycle = recovery_cycle_,
      .automatic_self_calibration_enabled = automatic_self_calibration_enabled,
  };
}

MonotonicTimeMs DriverLifecycle::recovery_delay(const std::uint8_t cycle) const noexcept {
  const std::size_t index = std::min<std::size_t>(cycle, profile_.recovery_delays_ms.size() - 1);
  return profile_.recovery_delays_ms[index];
}

}  // namespace aqi::core
