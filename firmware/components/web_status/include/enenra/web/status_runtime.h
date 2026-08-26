#pragma once

/// @file
/// @brief Target composition seam for optional read-only Web status/configuration services.

#include <cstdint>

#include "enenra/auth/owner_auth.h"
#include "enenra/core/configuration.h"
#include "enenra/core/platform_diagnostics.h"
#include "enenra/core/station_model.h"
#include "enenra/core/system_health.h"
#include "enenra/history/trend_history.h"
#include "enenra/network/network_profile.h"
#include "enenra/web/configuration_api.h"
#include "enenra/web/network_configuration_api.h"

namespace enenra::web {

/// Starts the one statically owned target HTTP adapter over the supplied history/configuration
/// state.
///
/// The adapter creates no project-owned dynamic storage. The pinned ESP-IDF HTTP server owns its
/// bounded internal task/socket allocations. Repeated calls with the same service are idempotent.
/// Station-to-adapter handoff uses only short bounded mutex waits and never holds a lock during
/// socket I/O.
[[nodiscard]] bool start_status_server(history::TrendHistoryService& history,
                                       auth::OwnerCredentialService& owner_credentials,
                                       const core::ConfigurationRegistry& registry,
                                       const core::ConfigurationSnapshot* configuration,
                                       const core::SystemHealthSnapshot& system_health,
                                       const network::DeviceNetworkNames& network_names) noexcept;
void stop_status_server() noexcept;
[[nodiscard]] bool status_server_running() noexcept;

/// Replaces the latest complete station generation copied by the Web adapter.
///
/// A null snapshot explicitly publishes startup/no-current-model state. The adapter copies the
/// bounded snapshot before returning and never retains StationModel-owned storage.
void publish_status(const core::StationSnapshot* snapshot) noexcept;

/// Replaces the latest complete active configuration copied by the Web adapter.
///
/// A null snapshot explicitly publishes configuration startup/unavailable state. Descriptor storage
/// belongs to the immutable registry supplied at server start and shall outlive the server.
void publish_configuration(const core::ConfigurationSnapshot* snapshot) noexcept;

/// Replaces the latest complete startup/persistent-subsystem health snapshot copied by the Web
/// adapter. This contract remains independent from StationModel and contains no stored values.
void publish_system_health(const core::SystemHealthSnapshot& snapshot) noexcept;

/// Replaces the latest completed station-loop observation window used by diagnostics clients.
void publish_station_loop_diagnostics(
    const core::StationLoopDiagnosticsSnapshot& snapshot) noexcept;

/// Moves one accepted non-secret ordinary-configuration request into station-task ownership.
[[nodiscard]] bool take_configuration_mutation_request(
    ConfigurationMutationSubmissionRequest& output) noexcept;

/// Publishes the terminal result of one station-owned ordinary-configuration transaction.
void publish_configuration_mutation_result(std::uint64_t request_id,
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

/// Serializes history mutation against bounded HTTP snapshot/range reads.
[[nodiscard]] history::TrendHistoryStatus ingest_status_history(
    const core::StationSnapshot& snapshot) noexcept;

}  // namespace enenra::web
