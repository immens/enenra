#pragma once

/// @file
/// @brief Allocation-free composition of the first diagnostics read.

#include <optional>

#include "enenra/core/ambient_light.h"
#include "enenra/mqtt/mqtt_telemetry.h"
#include "enenra/network/network_runtime.h"
#include "enenra/time/system_time.h"
#include "enenra/web/maintenance_api.h"

namespace enenra::web {

/// Non-owning view of request-local copies made under the station and system-health locks.
struct DiagnosticsOverview {
  std::optional<core::MonotonicTimeMs> station_copied_ms;
  std::optional<core::MonotonicTimeMs> runtime_copied_ms;
  const core::StationSnapshot* station{};
  const core::MaintenanceDiagnosticsSnapshot* maintenance{};
  const MaintenanceSubmissionSnapshot* maintenance_submission{};
  const network::NetworkDiagnosticsSnapshot* network{};
  const mqtt::PublisherDiagnostics* mqtt{};
  const core::AmbientLightSnapshot* light{};
  const time::WallClockSnapshot* time{};
};

[[nodiscard]] WebStatusApiStatus stream_diagnostics_overview_json(
    const DiagnosticsOverview& overview, JsonChunkSink sink) noexcept;

}  // namespace enenra::web
