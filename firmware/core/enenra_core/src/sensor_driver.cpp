#include "enenra/core/sensor_driver.h"

#include <limits>

namespace enenra::core {

ProbeResult ProbeResult::wait_until(const MonotonicTimeMs deadline) noexcept {
  state = ProbeState::pending;
  status = OperationStatus::pending;
  next_action_ms = deadline;
  return *this;
}

ProbeResult ProbeResult::finish(const ProbeState outcome,
                                const OperationStatus operation) noexcept {
  state = outcome;
  status = operation;
  next_action_ms = std::numeric_limits<MonotonicTimeMs>::max();
  return *this;
}

DriverInputResult ISensorDriver::update_input(const DriverInputUpdate& /*update*/,
                                              MonotonicTimeMs /*now_ms*/) noexcept {
  return {.status = OperationStatus::unsupported, .state = DriverInputState::rejected};
}

std::span<const DriverInputDiagnostic> ISensorDriver::input_diagnostics() const noexcept {
  return {};
}

OperationStatus ISensorDriver::maintain(MaintenanceOperation /*operation*/,
                                        MonotonicTimeMs /*now_ms*/,
                                        MaintenanceParameters /*parameters*/) noexcept {
  return OperationStatus::unsupported;
}

std::string_view to_string(const AutomaticCalibrationSchedule schedule) noexcept {
  switch (schedule) {
    case AutomaticCalibrationSchedule::unavailable:
      return "unavailable";
    case AutomaticCalibrationSchedule::daily_reference:
      return "daily_reference";
    case AutomaticCalibrationSchedule::weekly_reference:
      return "weekly_reference";
  }
  return "unavailable";
}

OperationStatus map_io_status(const IoStatus status) noexcept {
  switch (status) {
    case IoStatus::ok:
      return OperationStatus::ok;
    case IoStatus::nack:
      return OperationStatus::nack;
    case IoStatus::timeout:
      return OperationStatus::timeout;
    case IoStatus::invalid_response:
    case IoStatus::bus_error:
      return OperationStatus::bus_error;
  }
  return OperationStatus::bus_error;
}

OperationError map_io_error(const IoResult result, const OperationContext context) noexcept {
  return operation_error(map_io_status(result.status), context, result.detail, result.operation);
}

std::string_view to_string(const OperationStatus status) noexcept {
  switch (status) {
    case OperationStatus::ok:
      return "ok";
    case OperationStatus::pending:
      return "pending";
    case OperationStatus::not_ready:
      return "not_ready";
    case OperationStatus::no_match:
      return "no_match";
    case OperationStatus::nack:
      return "nack";
    case OperationStatus::timeout:
      return "timeout";
    case OperationStatus::bus_error:
      return "bus_error";
    case OperationStatus::response_size_mismatch:
      return "response_size_mismatch";
    case OperationStatus::checksum_mismatch:
      return "checksum_mismatch";
    case OperationStatus::malformed_response:
      return "malformed_response";
    case OperationStatus::invalid_measurement:
      return "invalid_measurement";
    case OperationStatus::measurement_not_finite:
      return "measurement_not_finite";
    case OperationStatus::measurement_below_range:
      return "measurement_below_range";
    case OperationStatus::measurement_above_range:
      return "measurement_above_range";
    case OperationStatus::inconsistent_measurement:
      return "inconsistent_measurement";
    case OperationStatus::accuracy_not_guaranteed:
      return "accuracy_not_guaranteed";
    case OperationStatus::configuration_mismatch:
      return "configuration_mismatch";
    case OperationStatus::calibration_rejected:
      return "calibration_rejected";
    case OperationStatus::device_fault:
      return "device_fault";
    case OperationStatus::invalid_argument:
      return "invalid_argument";
    case OperationStatus::invalid_state:
      return "invalid_state";
    case OperationStatus::busy:
      return "busy";
    case OperationStatus::unsupported:
      return "unsupported";
    case OperationStatus::capacity_exceeded:
      return "capacity_exceeded";
  }
  return "unknown";
}

std::string_view to_string(const OperationContext context) noexcept {
  switch (context) {
    case OperationContext::none:
      return "none";
    case OperationContext::identity:
      return "identity";
    case OperationContext::initialization:
      return "initialization";
    case OperationContext::configuration:
      return "configuration";
    case OperationContext::readiness:
      return "readiness";
    case OperationContext::measurement:
      return "measurement";
    case OperationContext::runtime_input:
      return "runtime_input";
    case OperationContext::maintenance:
      return "maintenance";
    case OperationContext::recovery:
      return "recovery";
    case OperationContext::device_status:
      return "device_status";
    case OperationContext::shutdown:
      return "shutdown";
  }
  return "unknown";
}

std::string_view to_string(const IoOperation operation) noexcept {
  switch (operation) {
    case IoOperation::none:
      return "none";
    case IoOperation::probe:
      return "probe";
    case IoOperation::write:
      return "write";
    case IoOperation::read:
      return "read";
    case IoOperation::write_read:
      return "write_read";
  }
  return "unknown";
}

std::string_view to_string(const MaintenanceOperation operation) noexcept {
  switch (operation) {
    case MaintenanceOperation::none:
      return "none";
    case MaintenanceOperation::fan_cleaning:
      return "fan_cleaning";
    case MaintenanceOperation::forced_recalibration:
      return "forced_recalibration";
    case MaintenanceOperation::set_temperature_offset:
      return "set_temperature_offset";
    case MaintenanceOperation::set_altitude:
      return "set_altitude";
    case MaintenanceOperation::set_automatic_self_calibration:
      return "set_automatic_self_calibration";
    case MaintenanceOperation::factory_reset:
      return "factory_reset";
    case MaintenanceOperation::count:
      return "count";
  }
  return "unknown";
}

std::string_view to_string(const MaintenanceState state) noexcept {
  switch (state) {
    case MaintenanceState::unavailable:
      return "unavailable";
    case MaintenanceState::idle:
      return "idle";
    case MaintenanceState::accepted:
      return "accepted";
    case MaintenanceState::running:
      return "running";
    case MaintenanceState::succeeded:
      return "succeeded";
    case MaintenanceState::failed:
      return "failed";
  }
  return "unknown";
}

std::string_view to_string(const DriverInputPurpose purpose) noexcept {
  switch (purpose) {
    case DriverInputPurpose::runtime_compensation:
      return "runtime_compensation";
    case DriverInputPurpose::calibration_reference:
      return "calibration_reference";
  }
  return "unknown";
}

std::string_view to_string(const DriverInputRequirement requirement) noexcept {
  switch (requirement) {
    case DriverInputRequirement::optional:
      return "optional";
    case DriverInputRequirement::required:
      return "required";
  }
  return "unknown";
}

std::string_view to_string(const DriverInputQualityPolicy policy) noexcept {
  switch (policy) {
    case DriverInputQualityPolicy::valid_only:
      return "valid_only";
    case DriverInputQualityPolicy::valid_or_degraded:
      return "valid_or_degraded";
  }
  return "unknown";
}

std::string_view to_string(const DriverInputState state) noexcept {
  switch (state) {
    case DriverInputState::missing:
      return "missing";
    case DriverInputState::pending:
      return "pending";
    case DriverInputState::active:
      return "active";
    case DriverInputState::stale:
      return "stale";
    case DriverInputState::rejected:
      return "rejected";
    case DriverInputState::apply_failed:
      return "apply_failed";
  }
  return "unknown";
}

std::string_view to_string(const DriverInputApplication application) noexcept {
  switch (application) {
    case DriverInputApplication::none:
      return "none";
    case DriverInputApplication::applied:
      return "applied";
    case DriverInputApplication::unchanged:
      return "unchanged";
    case DriverInputApplication::staged:
      return "staged";
  }
  return "unknown";
}

OperationContext event_context(const DiagnosticEventId id) noexcept {
  switch (id) {
    case DiagnosticEventId::identified:
      return OperationContext::identity;
    case DiagnosticEventId::measurement_accepted:
    case DiagnosticEventId::measurement_accuracy_not_guaranteed:
    case DiagnosticEventId::acquisition_error:
    case DiagnosticEventId::measurement_rejected:
      return OperationContext::measurement;
    case DiagnosticEventId::recovery_started:
    case DiagnosticEventId::recovery_succeeded:
    case DiagnosticEventId::recovery_failed:
    case DiagnosticEventId::driver_failed:
      return OperationContext::recovery;
    case DiagnosticEventId::device_status_read_failed:
    case DiagnosticEventId::device_fault:
      return OperationContext::device_status;
    case DiagnosticEventId::shutdown:
      return OperationContext::shutdown;
    case DiagnosticEventId::none:
      return OperationContext::none;
  }
  return OperationContext::none;
}

}  // namespace enenra::core
