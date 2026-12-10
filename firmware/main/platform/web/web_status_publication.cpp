#include <cstdint>

#include "web_status_http_internal.h"

namespace enenra::web {
namespace {

constexpr TickType_t kStationLockWaitTicks = 1U;
constexpr core::MonotonicTimeMs kStationPublicationIntervalMs = 100U;

using http_detail::give;
using http_detail::kRequestLockWaitTicks;
using http_detail::MaintenanceAdmission;
using http_detail::MaintenanceProgress;
using http_detail::ManualTimeReceipt;
using http_detail::take;
using http_detail::target_state;

}  // namespace

void publish_status(const core::StationSnapshot* const snapshot) noexcept {
  // Only the station task writes availability and the latest snapshot. HTTP readers take the lock.
  if (snapshot == nullptr && !target_state.has_station) {
    return;
  }
  if (snapshot != nullptr && target_state.has_station &&
      core::monotonic_elapsed(snapshot->created_at_ms,
                              target_state.snapshots->latest_station.created_at_ms) <
          kStationPublicationIntervalMs) {
    return;
  }

  // Publication may wait for at most one scheduler tick while a handler copies the previous model;
  // it never waits for socket I/O and keeps no per-client backlog.
  if (!take(target_state.station_mutex, kStationLockWaitTicks)) {
    return;
  }
  target_state.has_station = snapshot != nullptr;
  if (snapshot != nullptr) {
    target_state.snapshots->latest_station = *snapshot;
  }
  give(target_state.station_mutex);
}

bool withdraw_station_acquisition() noexcept {
  if (!take(target_state.station_mutex, kStationLockWaitTicks)) {
    return false;
  }
  target_state.has_station = false;
  target_state.has_driver_input_diagnostics = false;
  target_state.has_maintenance_diagnostics = false;
  give(target_state.station_mutex);
  return true;
}

void publish_driver_input_diagnostics(
    const core::DriverInputDiagnosticsSnapshot* const snapshot) noexcept {
  if (!take(target_state.station_mutex, kStationLockWaitTicks)) {
    return;
  }
  target_state.has_driver_input_diagnostics = snapshot != nullptr;
  if (snapshot != nullptr) {
    target_state.snapshots->latest_driver_input_diagnostics = *snapshot;
  }
  give(target_state.station_mutex);
}

bool publish_inventory_diagnostics(
    const core::InventoryDiagnosticsSnapshot* const snapshot) noexcept {
  if (!take(target_state.station_mutex, kStationLockWaitTicks)) {
    return false;
  }
  target_state.has_inventory_diagnostics = snapshot != nullptr;
  if (snapshot != nullptr) {
    target_state.snapshots->latest_inventory_diagnostics = *snapshot;
  }
  give(target_state.station_mutex);
  return true;
}

bool publish_maintenance_diagnostics(
    const core::MaintenanceDiagnosticsSnapshot* const snapshot) noexcept {
  if (!take(target_state.station_mutex, kStationLockWaitTicks)) {
    return false;
  }
  target_state.has_maintenance_diagnostics = snapshot != nullptr;
  if (snapshot != nullptr) {
    target_state.snapshots->latest_maintenance_diagnostics = *snapshot;
  }
  give(target_state.station_mutex);
  return true;
}

bool publish_configuration(const core::ConfigurationSnapshot* const snapshot) noexcept {
  if (!take(target_state.configuration_mutex, kStationLockWaitTicks)) {
    return false;
  }
  target_state.has_configuration = snapshot != nullptr;
  if (snapshot != nullptr) {
    target_state.latest_configuration = *snapshot;
  }
  give(target_state.configuration_mutex);
  return true;
}

bool publish_system_health(const core::SystemHealthSnapshot& snapshot) noexcept {
  if (!take(target_state.system_health_mutex, kStationLockWaitTicks)) {
    return false;
  }
  target_state.snapshots->latest_system_health = snapshot;
  give(target_state.system_health_mutex);
  return true;
}

void publish_system_time(const time::WallClockSnapshot& snapshot) noexcept {
  if (!take(target_state.system_health_mutex, kStationLockWaitTicks)) {
    return;
  }
  target_state.snapshots->latest_system_time = snapshot;
  give(target_state.system_health_mutex);
}

bool take_manual_time_request(ManualTimeSubmissionRequest& output,
                              const core::MonotonicTimeMs now_ms) noexcept {
  if (!take(target_state.manual_time_mutex, kStationLockWaitTicks)) {
    return false;
  }
  if (const auto& pending = target_state.pending_manual_time_result; pending.has_value()) {
    target_state.manual_time_mailbox.publish_result(pending->request_id, pending->result,
                                                    pending->completed_ms);
    target_state.pending_manual_time_result.reset();
  }
  const bool available = target_state.manual_time_mailbox.take(output, now_ms);
  give(target_state.manual_time_mutex);
  return available;
}

void publish_manual_time_result(const std::uint64_t request_id,
                                const time::ManualTimeSynchronizationResult& result,
                                const core::MonotonicTimeMs now_ms) noexcept {
  target_state.pending_manual_time_result = ManualTimeReceipt{request_id, result, now_ms};
}

bool publish_weather(const weather::WeatherSnapshot& snapshot) noexcept {
  if (!take(target_state.weather_mutex, kStationLockWaitTicks)) {
    return false;
  }
  target_state.snapshots->latest_weather = snapshot;
  give(target_state.weather_mutex);
  return true;
}

void publish_mqtt_diagnostics(const mqtt::PublisherDiagnostics& snapshot) noexcept {
  if (!take(target_state.system_health_mutex, kStationLockWaitTicks)) {
    return;
  }
  target_state.snapshots->latest_mqtt = snapshot;
  give(target_state.system_health_mutex);
}

void publish_ambient_light(const core::AmbientLightSnapshot& snapshot) noexcept {
  if (!take(target_state.system_health_mutex, kStationLockWaitTicks)) {
    return;
  }
  target_state.snapshots->latest_light = snapshot;
  give(target_state.system_health_mutex);
}

void publish_network_diagnostics(const network::NetworkDiagnosticsSnapshot& snapshot) noexcept {
  if (!take(target_state.system_health_mutex, kStationLockWaitTicks)) {
    return;
  }
  target_state.snapshots->latest_network = snapshot;
  give(target_state.system_health_mutex);
}

void publish_runtime_task_diagnostics(
    const core::StationLoopDiagnosticsSnapshot& station_loop,
    const core::RecurringTaskDiagnosticsSnapshot& weather_worker,
    const core::RecurringTaskDiagnosticsSnapshot& mqtt_worker,
    const core::RecurringTaskDiagnosticsSnapshot& gui_task) noexcept {
  if (!take(target_state.system_health_mutex, kStationLockWaitTicks)) {
    return;
  }
  target_state.snapshots->latest_station_loop = station_loop;
  target_state.snapshots->latest_weather_worker = weather_worker;
  target_state.snapshots->latest_mqtt_worker = mqtt_worker;
  target_state.snapshots->latest_gui_task = gui_task;
  give(target_state.system_health_mutex);
}

bool append_significant_event(const core::SignificantEvent event) noexcept {
  if (!take(target_state.significant_events_mutex, kRequestLockWaitTicks)) {
    return false;
  }
  if (target_state.significant_events == nullptr) {
    give(target_state.significant_events_mutex);
    return false;
  }
  const core::SignificantEventRingStatus status = target_state.significant_events->append(event);
  give(target_state.significant_events_mutex);
  return status == core::SignificantEventRingStatus::ok;
}

bool take_configuration_mutation_request(ConfigurationMutationSubmissionRequest& output) noexcept {
  if (!take(target_state.configuration_mutex, kStationLockWaitTicks)) {
    return false;
  }
  const bool available = target_state.configuration_mutation_mailbox.take(output);
  give(target_state.configuration_mutex);
  return available;
}

bool publish_configuration_mutation_result(const std::uint64_t request_id,
                                           const ConfigurationMutationStatus status,
                                           const std::uint64_t resulting_revision) noexcept {
  if (!take(target_state.configuration_mutex, kStationLockWaitTicks)) {
    return false;
  }
  target_state.configuration_mutation_mailbox.publish_result(request_id, status,
                                                             resulting_revision);
  give(target_state.configuration_mutex);
  return true;
}

bool take_network_configuration_request(NetworkConfigurationSubmissionRequest& output) noexcept {
  if (!take(target_state.network_configuration_mutex, kStationLockWaitTicks)) {
    return false;
  }
  const bool available = target_state.network_configuration_mailbox.take(output);
  give(target_state.network_configuration_mutex);
  return available;
}

void publish_network_configuration_start(
    const std::uint64_t request_id,
    const network::NetworkConfigurationStartResult& result) noexcept {
  if (!take(target_state.network_configuration_mutex, kStationLockWaitTicks)) {
    target_state.pending_network_start_id = request_id;
    target_state.pending_network_start = result;
    return;
  }
  target_state.network_configuration_mailbox.publish_start(request_id, result);
  give(target_state.network_configuration_mutex);
}

void publish_network_configuration_operation(
    const network::NetworkConfigurationOperationSnapshot& snapshot) noexcept {
  if (!take(target_state.network_configuration_mutex, kStationLockWaitTicks)) {
    return;
  }
  if (target_state.pending_network_start_id != 0U) {
    target_state.network_configuration_mailbox.publish_start(target_state.pending_network_start_id,
                                                             target_state.pending_network_start);
    target_state.pending_network_start_id = 0U;
  }
  target_state.network_configuration_mailbox.publish_operation(snapshot);
  give(target_state.network_configuration_mutex);
}

void enable_inventory_control() noexcept { target_state.inventory_control_available.store(true); }

bool take_inventory_control_request(InventoryControlSubmissionRequest& output) noexcept {
  if (!take(target_state.inventory_control_mutex, kStationLockWaitTicks)) {
    return false;
  }
  if (target_state.pending_inventory_result_id != 0U) {
    target_state.inventory_control_mailbox.publish_result(target_state.pending_inventory_result_id,
                                                          target_state.pending_inventory_result);
    target_state.pending_inventory_result_id = 0U;
  }
  const bool available = target_state.inventory_control_mailbox.take(output);
  give(target_state.inventory_control_mutex);
  return available;
}

void publish_inventory_control_result(const std::uint64_t request_id,
                                      const InventoryControlExecutionStatus status) noexcept {
  if (!take(target_state.inventory_control_mutex, kStationLockWaitTicks)) {
    target_state.pending_inventory_result_id = request_id;
    target_state.pending_inventory_result = status;
    return;
  }
  target_state.inventory_control_mailbox.publish_result(request_id, status);
  give(target_state.inventory_control_mutex);
}

bool take_maintenance_request(MaintenanceSubmissionRequest& output) noexcept {
  if (!take(target_state.maintenance_mutex, kStationLockWaitTicks)) {
    return false;
  }
  if (const auto& pending = target_state.pending_maintenance_admission; pending.has_value()) {
    target_state.maintenance_mailbox.publish_admission(pending->request_id, pending->status,
                                                       pending->requested_ms);
    target_state.pending_maintenance_admission.reset();
  }
  if (const auto& pending = target_state.pending_maintenance_progress; pending.has_value()) {
    target_state.maintenance_mailbox.publish_progress(pending->request_id, pending->diagnostic);
    target_state.pending_maintenance_progress.reset();
  }
  const bool available = target_state.maintenance_mailbox.take(output);
  give(target_state.maintenance_mutex);
  return available;
}

void publish_maintenance_admission(const std::uint64_t request_id,
                                   const core::OperationStatus status,
                                   const core::MonotonicTimeMs now_ms) noexcept {
  target_state.pending_maintenance_admission = MaintenanceAdmission{request_id, status, now_ms};
}

void publish_maintenance_progress(const std::uint64_t request_id,
                                  const core::MaintenanceDiagnostic& diagnostic) noexcept {
  target_state.pending_maintenance_progress = MaintenanceProgress{request_id, diagnostic};
}

history::TrendHistoryStatus ingest_status_history(history::TrendHistoryWriter& writer,
                                                  const core::StationSnapshot& snapshot) noexcept {
  const auto publication = history::TrendPublication::prepare(snapshot);
  if (!publication) {
    return history::TrendHistoryStatus::invalid_model;
  }
  if (!status_server_running()) {
    return writer.submit(*publication, true);
  }
  if (!take(target_state.history_mutex, 0U)) {
    return writer.submit(*publication, false);
  }
  const auto status = writer.submit(*publication, true);
  give(target_state.history_mutex);
  return status;
}

}  // namespace enenra::web
