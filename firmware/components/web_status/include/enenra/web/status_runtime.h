#pragma once

/// @file
/// @brief Target composition seam for optional read-only Web status/configuration services.

#include "enenra/auth/owner_auth.h"
#include "enenra/core/configuration.h"
#include "enenra/core/platform_diagnostics.h"
#include "enenra/core/station_model.h"
#include "enenra/core/system_health.h"
#include "enenra/history/trend_history.h"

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
                                       const core::SystemHealthSnapshot& system_health) noexcept;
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

/// Serializes history mutation against bounded HTTP snapshot/range reads.
[[nodiscard]] history::TrendHistoryStatus ingest_status_history(
    const core::StationSnapshot& snapshot) noexcept;

}  // namespace enenra::web
