#include "enenra/sensors/scd_pressure.h"

#include <cmath>

namespace enenra::sensors {

std::optional<core::DriverInputResult> ScdPressureInput::prepare(
    const core::DriverInputUpdate& update, const core::DriverInputDescriptor& descriptor,
    const core::MonotonicTimeMs now_ms, const Availability availability,
    std::uint16_t& pressure_hpa) noexcept {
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
  if (!valid) {
    diagnostic.state = core::DriverInputState::rejected;
    diagnostic.last_result = core::operation_error(core::OperationStatus::invalid_argument,
                                                   core::OperationContext::runtime_input);
    return core::DriverInputResult{.status = diagnostic.last_result.status,
                                   .state = diagnostic.state,
                                   .next_action_ms = core::monotonic_deadline_after(
                                       now_ms, descriptor.minimum_application_interval_ms)};
  }
  if (!availability.active) {
    diagnostic.state = core::DriverInputState::rejected;
    diagnostic.last_result = core::operation_error(core::OperationStatus::invalid_state,
                                                   core::OperationContext::runtime_input);
    return core::DriverInputResult{.status = diagnostic.last_result.status,
                                   .state = diagnostic.state};
  }
  const auto state = availability.state;
  if (!availability.polling ||
      (state != core::DriverState::initializing && state != core::DriverState::operational &&
       state != core::DriverState::degraded)) {
    diagnostic.state = core::DriverInputState::pending;
    diagnostic.last_result = core::operation_error(core::OperationStatus::pending,
                                                   core::OperationContext::runtime_input);
    return core::DriverInputResult{.status = diagnostic.last_result.status,
                                   .state = diagnostic.state,
                                   .next_action_ms = availability.next_action_ms};
  }
  pressure_hpa = static_cast<std::uint16_t>(std::lround(metric.value.float32_value));
  if (applied_hpa != pressure_hpa) {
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

core::DriverInputResult ScdPressureInput::finish(
    const core::IoResult io, const std::uint16_t pressure_hpa,
    const core::DriverInputUpdate& update, const core::MonotonicTimeMs now_ms,
    const core::DriverInputDescriptor& descriptor,
    const core::MonotonicTimeMs next_action_ms) noexcept {
  diagnostic.last_result = core::map_io_error(io, core::OperationContext::runtime_input);
  if (diagnostic.last_result.status != core::OperationStatus::ok) {
    diagnostic.state = core::DriverInputState::apply_failed;
    return {.status = diagnostic.last_result.status,
            .state = diagnostic.state,
            .next_action_ms =
                core::monotonic_deadline_after(now_ms, descriptor.minimum_application_interval_ms)};
  }
  applied_hpa = pressure_hpa;
  diagnostic.state = core::DriverInputState::active;
  diagnostic.last_applied_ms = now_ms;
  diagnostic.last_applied_provenance = update.metric.provenance;
  diagnostic.last_application = core::DriverInputApplication::applied;
  diagnostic.has_last_applied = true;
  return {.status = core::OperationStatus::ok,
          .state = diagnostic.state,
          .next_action_ms = next_action_ms,
          .application = diagnostic.last_application};
}

}  // namespace enenra::sensors
