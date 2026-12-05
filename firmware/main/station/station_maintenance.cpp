#include "station/station_maintenance.h"

#include <cinttypes>
#include <cstdint>
#include <span>
#include <string_view>

#include "enenra/web/status_runtime.h"
#include "esp_log.h"
#include "station/station_events.h"

namespace enenra::station {
namespace {

constexpr char kStationLogTag[] = "station";

[[nodiscard]] bool same_maintenance_diagnostic(const core::MaintenanceDiagnostic& left,
                                               const core::MaintenanceDiagnostic& right) noexcept {
  return left.operation == right.operation && left.state == right.state &&
         left.last_result.status == right.last_result.status &&
         left.last_result.context == right.last_result.context &&
         left.last_result.operation == right.last_result.operation &&
         left.last_result.detail == right.last_result.detail &&
         left.requested_ms == right.requested_ms && left.started_ms == right.started_ms &&
         left.completed_ms == right.completed_ms && left.deadline_ms == right.deadline_ms &&
         left.available == right.available && left.outcome_uncertain == right.outcome_uncertain;
}

void log_maintenance_transition(const web::MaintenanceSubmissionRequest& request,
                                const core::MaintenanceDiagnostic& diagnostic) noexcept {
  const std::string_view operation = core::to_string(request.operation);
  const std::string_view state = core::to_string(diagnostic.state);
  const std::string_view status = core::to_string(diagnostic.last_result.status);
  const std::string_view context = core::to_string(diagnostic.last_result.context);
  const std::string_view io_operation = core::to_string(diagnostic.last_result.operation);
  const esp_log_level_t level =
      diagnostic.state == core::MaintenanceState::failed ? ESP_LOG_ERROR : ESP_LOG_INFO;
  ESP_LOG_LEVEL(level, kStationLogTag,
                "event=maintenance.state_changed request_id=%" PRIu64 " instance=0x%016" PRIX64
                " operation=%.*s state=%.*s status=%.*s"
                " context=%.*s io_operation=%.*s detail=0x%08" PRIX32 " requested_ms=%" PRIu64
                " started_ms=%" PRIu64 " completed_ms=%" PRIu64 " deadline_ms=%" PRIu64
                " outcome_uncertain=%d",
                request.request_id, request.instance_id, static_cast<int>(operation.size()),
                operation.data(), static_cast<int>(state.size()), state.data(),
                static_cast<int>(status.size()), status.data(), static_cast<int>(context.size()),
                context.data(), static_cast<int>(io_operation.size()), io_operation.data(),
                diagnostic.last_result.detail, diagnostic.requested_ms, diagnostic.started_ms,
                diagnostic.completed_ms, diagnostic.deadline_ms,
                diagnostic.outcome_uncertain ? 1 : 0);
}

[[nodiscard]] bool read_diagnostic(const std::span<core::ISensorDriver* const> drivers,
                                   const std::uint64_t instance_id,
                                   core::MaintenanceDiagnostic& output) noexcept {
  for (const core::ISensorDriver* const driver : drivers) {
    if (driver != nullptr && driver->identity().instance_id == instance_id) {
      output = driver->diagnostics().maintenance;
      return true;
    }
  }
  return false;
}

[[nodiscard]] constexpr core::SignificantEventKind event_kind(
    const core::MaintenanceState state) noexcept {
  switch (state) {
    case core::MaintenanceState::accepted:
      return core::SignificantEventKind::maintenance_accepted;
    case core::MaintenanceState::running:
      return core::SignificantEventKind::maintenance_running;
    case core::MaintenanceState::succeeded:
      return core::SignificantEventKind::maintenance_succeeded;
    case core::MaintenanceState::failed:
      return core::SignificantEventKind::maintenance_failed;
    case core::MaintenanceState::unavailable:
    case core::MaintenanceState::idle:
      return core::SignificantEventKind::maintenance_unavailable;
  }
  return core::SignificantEventKind::none;
}

void record_maintenance_event(core::SignificantEventRing& events,
                              const web::MaintenanceSubmissionRequest& request,
                              const core::SignificantEventKind kind,
                              const core::OperationError error,
                              const core::MonotonicTimeMs now_ms) noexcept {
  record_significant_event(events, {.timestamp_ms = now_ms,
                                    .subject_instance_id = request.instance_id,
                                    .error = error,
                                    .kind = kind,
                                    .maintenance_operation = request.operation});
}

void log_maintenance_unavailable(const web::MaintenanceSubmissionRequest& request,
                                 const core::OperationStatus status) noexcept {
  const std::string_view operation = core::to_string(request.operation);
  const std::string_view status_name = core::to_string(status);
  ESP_LOGW(kStationLogTag,
           "event=maintenance.request_unavailable request_id=%" PRIu64 " instance=0x%016" PRIX64
           " operation=%.*s status=%.*s",
           request.request_id, request.instance_id, static_cast<int>(operation.size()),
           operation.data(), static_cast<int>(status_name.size()), status_name.data());
}

}  // namespace

void StationMaintenance::take_request(
    const std::span<core::ISensorDriver* const> discovered_drivers,
    const core::SystemControlAction system_action,
    const std::span<core::ISensorDriver* const> running_drivers, core::SignificantEventRing& events,
    const core::MonotonicTimeMs now_ms) noexcept {
  web::MaintenanceSubmissionRequest request{};
  if (!web::take_maintenance_request(request)) {
    return;
  }
  diagnostics_dirty_ = true;
  auto status = core::OperationStatus::busy;
  if (!active_) {
    status = system_action == core::SystemControlAction::none
                 ? core::request_maintenance(discovered_drivers, request.instance_id,
                                             request.operation, now_ms, request.parameters)
                 : core::OperationStatus::invalid_state;
  }
  core::MaintenanceDiagnostic initial{};
  if (status == core::OperationStatus::pending &&
      !read_diagnostic(running_drivers, request.instance_id, initial)) {
    status = core::OperationStatus::no_match;
  }
  web::publish_maintenance_admission(request.request_id, status, now_ms);
  if (status != core::OperationStatus::pending) {
    record_maintenance_event(events, request, core::SignificantEventKind::maintenance_unavailable,
                             core::operation_error(status, core::OperationContext::maintenance),
                             now_ms);
    log_maintenance_unavailable(request, status);
    return;
  }

  request_ = request;
  progress_ = initial;
  active_ = true;
  web::publish_maintenance_progress(request_.request_id, progress_);
  record_maintenance_event(events, request_, core::SignificantEventKind::maintenance_accepted,
                           progress_.last_result, now_ms);
  log_maintenance_transition(request_, progress_);
}

void StationMaintenance::publish_progress(
    const std::span<core::ISensorDriver* const> running_drivers, core::SignificantEventRing& events,
    const core::MonotonicTimeMs now_ms) noexcept {
  if (!active_) {
    return;
  }
  core::MaintenanceDiagnostic current{};
  if (!read_diagnostic(running_drivers, request_.instance_id, current)) {
    current = {
        .operation = request_.operation,
        .state = core::MaintenanceState::failed,
        .last_result = core::operation_error(core::OperationStatus::no_match,
                                             core::OperationContext::maintenance),
        .requested_ms = progress_.requested_ms,
        .completed_ms = now_ms,
    };
  }
  if (same_maintenance_diagnostic(current, progress_)) {
    return;
  }
  web::publish_maintenance_progress(request_.request_id, current);
  diagnostics_dirty_ = true;
  const auto kind = event_kind(current.state);
  if (current.state != progress_.state && kind != core::SignificantEventKind::none) {
    record_maintenance_event(events, request_, kind, current.last_result, now_ms);
    log_maintenance_transition(request_, current);
  }
  progress_ = current;
  active_ = current.state == core::MaintenanceState::accepted ||
            current.state == core::MaintenanceState::running;
}

void StationMaintenance::observe_driver_change(const core::MaintenanceDiagnostic& before,
                                               const core::MaintenanceDiagnostic& after) noexcept {
  diagnostics_dirty_ = diagnostics_dirty_ || !same_maintenance_diagnostic(before, after);
}

// ESP-IDF logging macros expand to nested control flow that inflates this metric.
// NOLINTNEXTLINE(readability-function-cognitive-complexity)
void StationMaintenance::publish_diagnostics(
    const std::span<core::ISensorDriver* const> discovered_drivers,
    const core::MonotonicTimeMs now_ms) noexcept {
  if (!diagnostics_dirty_) {
    return;
  }
  const auto status = core::build_maintenance_diagnostics(discovered_drivers, now_ms, diagnostics_);
  diagnostics_dirty_ = !web::publish_maintenance_diagnostics(
      status == core::MaintenanceDiagnosticsStatus::ok ? &diagnostics_ : nullptr);
  if (status != core::MaintenanceDiagnosticsStatus::ok) {
    const auto status_name = core::to_string(status);
    ESP_LOGE(kStationLogTag, "event=maintenance.diagnostics_failed status=%.*s",
             static_cast<int>(status_name.size()), status_name.data());
  }
}

}  // namespace enenra::station
