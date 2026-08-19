#include "aqi/core/driver_lifecycle.h"

#include <doctest/doctest.h>

namespace {

using namespace aqi::core;

constexpr DriverTimingProfile kProfile{
    .readiness_poll_ms = 1000,
    .expected_update_ms = 1000,
    .warmup_ms = 0,
    .recovery_delays_ms = {1000, 5000, 30000, 0},
    .recovery_delay_count = 3,
    .consecutive_errors_before_recovery = 3,
    .failed_reprobe_ms = 300000,
};

TEST_CASE("driver lifecycle applies one bounded recovery policy") {
  DriverLifecycle lifecycle;
  lifecycle.configure(kProfile);
  CHECK_EQ(lifecycle.state(), DriverState::unavailable);
  lifecycle.detected();
  CHECK_EQ(lifecycle.state(), DriverState::detected);
  lifecycle.initializing();
  CHECK_EQ(lifecycle.state(), DriverState::initializing);

  auto directive = lifecycle.acquisition_failed(OperationStatus::timeout);
  CHECK_EQ(directive.action, RecoveryAction::continue_acquisition);
  directive = lifecycle.acquisition_failed(OperationStatus::nack);
  CHECK_EQ(directive.action, RecoveryAction::continue_acquisition);
  directive = lifecycle.acquisition_failed(OperationStatus::bus_error);
  CHECK_EQ(directive.action, RecoveryAction::start_recovery);
  CHECK_EQ(directive.delay_ms, 1000);
  CHECK_EQ(directive.recovery_cycle, 0);
  CHECK_EQ(lifecycle.state(), DriverState::degraded);
  CHECK_EQ(lifecycle.diagnostics().consecutive_errors, 3);

  directive = lifecycle.recovery_failed(OperationStatus::timeout, false);
  CHECK_EQ(directive.action, RecoveryAction::retry_recovery);
  CHECK_EQ(directive.delay_ms, 5000);
  CHECK_EQ(directive.recovery_cycle, 1);
  directive = lifecycle.recovery_failed(OperationStatus::timeout, false);
  CHECK_EQ(directive.action, RecoveryAction::retry_recovery);
  CHECK_EQ(directive.delay_ms, 30000);
  CHECK_EQ(directive.recovery_cycle, 2);
  directive = lifecycle.recovery_failed(OperationStatus::timeout, false);
  CHECK_EQ(directive.action, RecoveryAction::wait_for_reprobe);
  CHECK_EQ(directive.delay_ms, 300000);
  CHECK_EQ(lifecycle.state(), DriverState::failed);
}

TEST_CASE("driver lifecycle keeps device phases outside shared recovery state") {
  DriverLifecycle lifecycle;
  lifecycle.configure(kProfile);
  lifecycle.detected();
  const RecoveryDirective recovery = lifecycle.begin_recovery(OperationStatus::nack);
  CHECK_EQ(recovery.action, RecoveryAction::start_recovery);
  lifecycle.recovery_succeeded();
  CHECK_EQ(lifecycle.state(), DriverState::initializing);
  CHECK_EQ(lifecycle.diagnostics().last_error, OperationStatus::ok);

  lifecycle.measurement_accepted(1234);
  CHECK_EQ(lifecycle.state(), DriverState::operational);
  CHECK_EQ(lifecycle.diagnostics().last_success_ms, 1234);
  CHECK_EQ(lifecycle.diagnostics().consecutive_errors, 0);

  static_cast<void>(lifecycle.acquisition_failed(OperationStatus::timeout));
  CHECK_EQ(lifecycle.diagnostics().consecutive_errors, 1);
  lifecycle.communication_succeeded();
  CHECK_EQ(lifecycle.diagnostics().consecutive_errors, 0);

  const RecoveryDirective reprobe = lifecycle.recovery_failed(OperationStatus::no_match, true);
  CHECK_EQ(reprobe.action, RecoveryAction::wait_for_reprobe);
  CHECK_EQ(reprobe.delay_ms, 300000);
  CHECK_EQ(lifecycle.state(), DriverState::failed);
  lifecycle.unavailable();
  CHECK_EQ(lifecycle.state(), DriverState::unavailable);
}

TEST_CASE("driver lifecycle records warm-up samples without a sensor-specific state") {
  DriverLifecycle lifecycle;
  lifecycle.configure(kProfile);
  lifecycle.detected();
  lifecycle.initializing();
  lifecycle.initialization_measurement_accepted(123);
  CHECK_EQ(lifecycle.state(), DriverState::initializing);
  CHECK_EQ(lifecycle.diagnostics().last_success_ms, 123);
  CHECK_EQ(lifecycle.diagnostics().last_error, OperationStatus::ok);
}

}  // namespace
