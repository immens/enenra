#pragma once

/// @file
/// @brief Target composition seam for optional read-only Web status/configuration services.

#include <cstdint>

#include "enenra/auth/owner_auth.h"
#include "enenra/core/ambient_light.h"
#include "enenra/core/configuration.h"
#include "enenra/core/driver_input.h"
#include "enenra/core/inventory_diagnostics.h"
#include "enenra/core/platform_diagnostics.h"
#include "enenra/core/significant_events.h"
#include "enenra/core/station_model.h"
#include "enenra/core/system_health.h"
#include "enenra/history/trend_history.h"
#include "enenra/mqtt/mqtt_telemetry.h"
#include "enenra/network/network_profile.h"
#include "enenra/time/system_time.h"
#include "enenra/weather/weather.h"
#include "enenra/web/configuration_api.h"
#include "enenra/web/inventory_control_api.h"
#include "enenra/web/maintenance_api.h"
#include "enenra/web/manual_time_api.h"
#include "enenra/web/network_configuration_api.h"

namespace enenra::web {

/// Starts the one statically owned target HTTP adapter over the supplied history/configuration
/// state.
///
/// The adapter creates no project-owned dynamic storage. The pinned ESP-IDF HTTP server owns its
/// bounded internal task/socket allocations. Repeated calls with the same service are idempotent.
/// Station-to-adapter handoff uses only short bounded mutex waits and never holds a lock during
/// socket I/O.
[[nodiscard]] bool start_status_server(
    history::TrendHistoryService& history, core::SignificantEventRing& significant_events,
    auth::OwnerCredentialService& owner_credentials, const core::ConfigurationRegistry& registry,
    const core::ConfigurationSnapshot* configuration,
    const core::SystemHealthSnapshot& system_health, const time::WallClockSnapshot& system_time,
    const weather::WeatherSnapshot& weather, const mqtt::PublisherDiagnostics& mqtt,
    const network::NetworkDiagnosticsSnapshot& network,
    const network::DeviceNetworkNames& network_names) noexcept;
void stop_status_server() noexcept;
[[nodiscard]] bool status_server_running() noexcept;

/// Station task only, after both physical confirmations. No HTTP route.
enum class LocalRecovery : std::uint8_t { idle, pending, executing, expired, succeeded, failed };
[[nodiscard]] LocalRecovery service_local_recovery(auth::OwnerCredentialService& credentials,
                                                   bool requested) noexcept;

/// Replaces the latest complete station generation copied by the Web adapter.
///
/// A null snapshot explicitly publishes startup/no-current-model state. The adapter copies the
/// bounded snapshot before returning and never retains StationModel-owned storage.
void publish_status(const core::StationSnapshot* snapshot) noexcept;

/// Withdraws the station and acquisition diagnostics together. False leaves the previous copy
/// intact and requires retry while acquisition remains paused.
[[nodiscard]] bool withdraw_station_acquisition() noexcept;

/// Replaces the latest self-contained driver-input diagnostics copy.
/// A null snapshot explicitly publishes startup/unavailable state.
void publish_driver_input_diagnostics(
    const core::DriverInputDiagnosticsSnapshot* snapshot) noexcept;

/// Replaces the latest self-contained accepted-versus-observed inventory diagnostics copy.
/// A null snapshot publishes startup/unavailable state. False requires retry with the latest state.
[[nodiscard]] bool publish_inventory_diagnostics(
    const core::InventoryDiagnosticsSnapshot* snapshot) noexcept;

/// Replaces the latest self-contained maintenance capability/state diagnostics copy.
/// A null snapshot publishes startup/unavailable state. False requires retry with the latest state.
[[nodiscard]] bool publish_maintenance_diagnostics(
    const core::MaintenanceDiagnosticsSnapshot* snapshot) noexcept;

/// Replaces the latest complete active configuration copied by the Web adapter.
///
/// A null snapshot explicitly publishes configuration startup/unavailable state. Descriptor storage
/// belongs to the immutable registry supplied at server start and shall outlive the server.
bool publish_configuration(const core::ConfigurationSnapshot* snapshot) noexcept;

/// Replaces the latest complete startup/persistent-subsystem health snapshot copied by the Web
/// adapter. This contract remains independent from StationModel and contains no stored values.
bool publish_system_health(const core::SystemHealthSnapshot& snapshot) noexcept;

/// Replaces the latest bounded shared wall-clock snapshot used by diagnostics clients.
void publish_system_time(const time::WallClockSnapshot& snapshot) noexcept;

/// Moves one authorized manual-UTC request into station-task ownership.
[[nodiscard]] bool take_manual_time_request(ManualTimeSubmissionRequest& output,
                                            core::MonotonicTimeMs now_ms) noexcept;

/// Publishes the terminal result of the matching station-owned manual-time operation.
void publish_manual_time_result(std::uint64_t request_id,
                                const time::ManualTimeSynchronizationResult& result,
                                core::MonotonicTimeMs now_ms) noexcept;

/// Replaces the latest coherent weather snapshot copied by the Web adapter.
[[nodiscard]] bool publish_weather(const weather::WeatherSnapshot& snapshot) noexcept;

/// Replaces the latest secret-free bounded MQTT publisher diagnostics copy.
void publish_mqtt_diagnostics(const mqtt::PublisherDiagnostics& snapshot) noexcept;

/// Copies local-system light health/sample under the existing diagnostics lock; no device I/O.
void publish_ambient_light(const core::AmbientLightSnapshot& snapshot) noexcept;

/// Replaces the latest secret-free bounded network diagnostics copy.
void publish_network_diagnostics(const network::NetworkDiagnosticsSnapshot& snapshot) noexcept;

/// Replaces the latest completed station-loop window and transport-worker resource evidence.
void publish_runtime_task_diagnostics(
    const core::StationLoopDiagnosticsSnapshot& station_loop,
    const core::RecurringTaskDiagnosticsSnapshot& weather_worker,
    const core::RecurringTaskDiagnosticsSnapshot& mqtt_worker,
    const core::RecurringTaskDiagnosticsSnapshot& gui_task) noexcept;

/// Appends one typed significant event through the target adapter's short ring lock.
/// Returns false when no ring is attached, the lock deadline expires, or the event is invalid.
[[nodiscard]] bool append_significant_event(core::SignificantEvent event) noexcept;

/// Moves one accepted non-secret ordinary-configuration request into station-task ownership.
[[nodiscard]] bool take_configuration_mutation_request(
    ConfigurationMutationSubmissionRequest& output) noexcept;

/// Publishes the terminal result of one station-owned ordinary-configuration transaction.
bool publish_configuration_mutation_result(std::uint64_t request_id,
                                           ConfigurationMutationStatus status,
                                           std::uint64_t resulting_revision) noexcept;

/// Moves one accepted secret-bearing Web request into station-task ownership.
[[nodiscard]] bool take_network_configuration_request(
    NetworkConfigurationSubmissionRequest& output) noexcept;

/// Publishes the synchronous station-task start decision for the matching Web request.
void publish_network_configuration_start(
    std::uint64_t request_id, const network::NetworkConfigurationStartResult& result) noexcept;

/// Publishes the latest secret-free station-owned operation state for Web polling.
void publish_network_configuration_operation(
    const network::NetworkConfigurationOperationSnapshot& snapshot) noexcept;

/// Enables inventory commands once the station loop can execute them.
void enable_inventory_control() noexcept;

/// Moves one authorized inventory command into station-task ownership.
[[nodiscard]] bool take_inventory_control_request(
    InventoryControlSubmissionRequest& output) noexcept;

/// Publishes the station-owned admission result for one correlated inventory command.
void publish_inventory_control_result(std::uint64_t request_id,
                                      InventoryControlExecutionStatus status) noexcept;

/// Moves one authorized concrete-instance maintenance request into station-task ownership.
[[nodiscard]] bool take_maintenance_request(MaintenanceSubmissionRequest& output) noexcept;

/// Publishes the station-owned admission result for one correlated maintenance request.
void publish_maintenance_admission(std::uint64_t request_id, core::OperationStatus status,
                                   core::MonotonicTimeMs now_ms) noexcept;

/// Publishes current driver-owned progress for one correlated maintenance request.
void publish_maintenance_progress(std::uint64_t request_id,
                                  const core::MaintenanceDiagnostic& diagnostic) noexcept;

/// Defers history mutation when the Web adapter is serving a bounded ring copy.
[[nodiscard]] history::TrendHistoryStatus ingest_status_history(
    history::TrendHistoryWriter& writer, const core::StationSnapshot& snapshot) noexcept;

}  // namespace enenra::web
