#include "enenra/core/driver_lifecycle.h"

#include <doctest/doctest.h>

namespace {

using namespace enenra::core;

constexpr DriverTimingProfile kProfile{
    .readiness_poll_ms = 1000,
    .expected_update_ms = 1000,
    .warmup_ms = 0,
    .recovery_delays_ms = {1000, 5000, 30000, 0},
    .recovery_delay_count = 3,
    .consecutive_errors_before_recovery = 3,
    .failed_reprobe_ms = 300000,
};

TEST_CASE("a measurement at boot is distinct from no successful acquisition") {
  DriverLifecycle lifecycle;
  lifecycle.configure(kProfile);
  CHECK_FALSE(lifecycle.diagnostics().has_success);
  lifecycle.initialization_measurement_accepted(0U);
  CHECK(lifecycle.diagnostics().has_success);
  CHECK_EQ(lifecycle.diagnostics().last_success_ms, 0U);
  lifecycle.configure(kProfile);
  CHECK_FALSE(lifecycle.diagnostics().has_success);
  lifecycle.measurement_accepted(0U);
  CHECK(lifecycle.diagnostics().has_success);
}

TEST_CASE("driver lifecycle applies one bounded recovery policy") {
  DriverLifecycle lifecycle;
  lifecycle.configure(kProfile);
  CHECK_EQ(lifecycle.state(), DriverState::unavailable);
  lifecycle.detected();
  CHECK_EQ(lifecycle.state(), DriverState::detected);
  lifecycle.initializing();
  CHECK_EQ(lifecycle.state(), DriverState::initializing);

  auto directive = lifecycle.acquisition_failed(
      operation_error(OperationStatus::timeout, OperationContext::measurement), 100);
  CHECK_EQ(directive.action, RecoveryAction::continue_acquisition);
  directive = lifecycle.acquisition_failed(
      operation_error(OperationStatus::nack, OperationContext::measurement), 200);
  CHECK_EQ(directive.action, RecoveryAction::continue_acquisition);
  directive = lifecycle.acquisition_failed(
      operation_error(OperationStatus::bus_error, OperationContext::measurement, 42), 300);
  CHECK_EQ(directive.action, RecoveryAction::start_recovery);
  CHECK_EQ(directive.delay_ms, 1000);
  CHECK_EQ(directive.recovery_cycle, 0);
  CHECK_EQ(lifecycle.state(), DriverState::degraded);
  const DriverDiagnosticSnapshot diagnostics = lifecycle.diagnostics();
  CHECK_EQ(diagnostics.consecutive_errors, 3);
  CHECK_EQ(diagnostics.last_error.status, OperationStatus::bus_error);
  CHECK_EQ(diagnostics.last_error.context, OperationContext::measurement);
  CHECK_EQ(diagnostics.last_error.detail, 42);
  CHECK_EQ(diagnostics.acquisition_error_count, 3);
  CHECK_EQ(diagnostics.last_acquisition_error.status, OperationStatus::bus_error);
  CHECK_EQ(diagnostics.last_acquisition_error.context, OperationContext::measurement);
  CHECK_EQ(diagnostics.last_acquisition_error.detail, 42);
  CHECK_EQ(diagnostics.last_acquisition_error_ms, 300);
  CHECK(diagnostics.has_acquisition_error);

  directive = lifecycle.recovery_failed(
      operation_error(OperationStatus::timeout, OperationContext::recovery), false);
  CHECK_EQ(directive.action, RecoveryAction::retry_recovery);
  CHECK_EQ(directive.delay_ms, 5000);
  CHECK_EQ(directive.recovery_cycle, 1);
  directive = lifecycle.recovery_failed(
      operation_error(OperationStatus::timeout, OperationContext::recovery), false);
  CHECK_EQ(directive.action, RecoveryAction::retry_recovery);
  CHECK_EQ(directive.delay_ms, 30000);
  CHECK_EQ(directive.recovery_cycle, 2);
  directive = lifecycle.recovery_failed(
      operation_error(OperationStatus::timeout, OperationContext::recovery), false);
  CHECK_EQ(directive.action, RecoveryAction::wait_for_reprobe);
  CHECK_EQ(directive.delay_ms, 300000);
  CHECK_EQ(lifecycle.state(), DriverState::failed);
}

TEST_CASE("driver lifecycle keeps device phases outside shared recovery state") {
  DriverLifecycle lifecycle;
  lifecycle.configure(kProfile);
  lifecycle.detected();
  const RecoveryDirective recovery = lifecycle.begin_recovery(
      operation_error(OperationStatus::nack, OperationContext::initialization));
  CHECK_EQ(recovery.action, RecoveryAction::start_recovery);
  lifecycle.recovery_succeeded();
  CHECK_EQ(lifecycle.state(), DriverState::initializing);
  CHECK_EQ(lifecycle.diagnostics().last_error.status, OperationStatus::ok);

  lifecycle.measurement_accepted(1234);
  CHECK_EQ(lifecycle.state(), DriverState::operational);
  CHECK_EQ(lifecycle.diagnostics().last_success_ms, 1234);
  CHECK_EQ(lifecycle.diagnostics().consecutive_errors, 0);

  static_cast<void>(lifecycle.acquisition_failed(
      operation_error(OperationStatus::timeout, OperationContext::measurement), 1'250));
  CHECK_EQ(lifecycle.diagnostics().consecutive_errors, 1);
  lifecycle.communication_succeeded();
  CHECK_EQ(lifecycle.diagnostics().consecutive_errors, 0);
  CHECK_EQ(lifecycle.diagnostics().acquisition_error_count, 1);
  CHECK_EQ(lifecycle.diagnostics().last_acquisition_error_ms, 1'250);
  CHECK(lifecycle.diagnostics().has_acquisition_error);

  const RecoveryDirective reprobe = lifecycle.recovery_failed(
      operation_error(OperationStatus::no_match, OperationContext::identity), true);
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
  CHECK_EQ(lifecycle.diagnostics().last_error.status, OperationStatus::ok);
}

TEST_CASE("sensor operation diagnostics expose stable symbolic names") {
  CHECK_EQ(to_string(OperationStatus::checksum_mismatch), "checksum_mismatch");
  CHECK_EQ(to_string(OperationStatus::inconsistent_measurement), "inconsistent_measurement");
  CHECK_EQ(to_string(OperationStatus::device_fault), "device_fault");
  CHECK_EQ(to_string(OperationContext::runtime_input), "runtime_input");
  CHECK_EQ(to_string(OperationContext::device_status), "device_status");
  CHECK_EQ(event_context(DiagnosticEventId::device_fault), OperationContext::device_status);
}

}  // namespace
