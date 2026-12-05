#include "enenra/sensors/scd_pressure.h"

#include <cmath>

namespace enenra::sensors {

std::optional<core::DriverInputResult> check_scd_pressure_input(
    const core::DriverInputUpdate& update, const core::DriverInputDescriptor& descriptor,
    const core::MonotonicTimeMs now_ms, core::DriverInputDiagnostic& diagnostic) noexcept {
  const auto& metric = update.metric;
  diagnostic.last_observed_ms = metric.has_value ? metric.timestamp_ms : now_ms;
  diagnostic.last_application = core::DriverInputApplication::none;
  if (update.contract_version != descriptor.contract_version ||
      update.capability != descriptor.capability) {
    diagnostic.state = core::DriverInputState::rejected;
    diagnostic.last_result = core::operation_error(core::OperationStatus::unsupported,
                                                   core::OperationContext::runtime_input);
    return core::DriverInputResult{.status = core::OperationStatus::unsupported,
                                   .state = core::DriverInputState::rejected};
  }
  if (update.state != core::DriverInputState::pending) {
    diagnostic.state = update.state;
    diagnostic.last_result =
        core::operation_error(core::OperationStatus::ok, core::OperationContext::runtime_input);
    return core::DriverInputResult{.status = core::OperationStatus::ok, .state = update.state};
  }

  const bool valid =
      metric.has_value && metric.capability == descriptor.capability &&
      metric.value.type == core::ValueType::float32 &&
      metric.quality == core::MetricQuality::valid &&
      (metric.kind == core::MetricKind::canonical || metric.kind == core::MetricKind::derived) &&
      metric.timestamp_ms <= now_ms &&
      core::monotonic_elapsed(now_ms, metric.timestamp_ms) <= descriptor.maximum_age_ms &&
      std::isfinite(metric.value.float32_value) &&
      metric.value.float32_value >= descriptor.minimum_value &&
      metric.value.float32_value <= descriptor.maximum_value;
  if (valid) {
    return std::nullopt;
  }
  diagnostic.state = core::DriverInputState::rejected;
  diagnostic.last_result = core::operation_error(core::OperationStatus::invalid_argument,
                                                 core::OperationContext::runtime_input);
  return core::DriverInputResult{
      .status = core::OperationStatus::invalid_argument,
      .state = core::DriverInputState::rejected,
      .next_action_ms =
          core::monotonic_deadline_after(now_ms, descriptor.minimum_application_interval_ms),
  };
}

std::optional<core::DriverInputResult> unchanged_scd_pressure_input(
    const std::uint16_t pressure_hpa, const std::uint16_t last_pressure_hpa,
    const bool has_last_pressure, core::DriverInputDiagnostic& diagnostic) noexcept {
  if (!has_last_pressure || pressure_hpa != last_pressure_hpa) {
    return std::nullopt;
  }
  diagnostic.state = core::DriverInputState::active;
  diagnostic.last_result =
      core::operation_error(core::OperationStatus::ok, core::OperationContext::runtime_input);
  diagnostic.last_application = core::DriverInputApplication::unchanged;
  return core::DriverInputResult{.status = core::OperationStatus::ok,
                                 .state = core::DriverInputState::active,
                                 .application = core::DriverInputApplication::unchanged};
}

}  // namespace enenra::sensors
