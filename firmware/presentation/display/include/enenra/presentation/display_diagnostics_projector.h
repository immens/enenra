#pragma once

/// @file
/// @brief Pure projection of existing complete diagnostic contracts, without service access.

#include "enenra/core/platform_diagnostics.h"
#include "enenra/core/station_model.h"
#include "enenra/core/system_health.h"
#include "enenra/mqtt/mqtt_telemetry.h"
#include "enenra/network/network_runtime.h"
#include "enenra/presentation/display_diagnostics_view.h"
#include "enenra/time/system_time.h"
#include "enenra/weather/weather.h"

namespace enenra::presentation {

/// References are borrowed only for project(); the output owns every displayed value.
struct DisplayDiagnosticsSources {
  const core::SystemHealthSnapshot& system;
  const network::NetworkDiagnosticsSnapshot& network;
  const time::WallClockSnapshot& time;
  const weather::WeatherSnapshot& weather;
  const mqtt::PublisherDiagnostics& mqtt;
  const core::PlatformDiagnosticsSnapshot& platform;
  bool web_running{};
};

class DisplayDiagnosticsProjector final {
 public:
  /// Serialized station context; no allocation, peripheral I/O or mutation. Null model is supported
  /// during blocked startup; values then remain unavailable while subsystem diagnostics stay
  /// usable.
  static void project(const core::StationSnapshot* model, core::MonotonicTimeMs now_ms,
                      const DisplayDiagnosticsSources& sources,
                      DisplayDiagnosticsView& output) noexcept;
};

}  // namespace enenra::presentation
