#pragma once

/// @file
/// @brief Maintenance request ownership and station-task diagnostics.

#include <span>

#include "enenra/core/maintenance.h"
#include "enenra/core/significant_events.h"
#include "enenra/core/system_control.h"
#include "enenra/web/maintenance_api.h"

namespace enenra::station {

/// Coordinates one Web maintenance request on the station task.
class StationMaintenance final {
 public:
  void take_request(std::span<core::ISensorDriver* const> discovered_drivers,
                    core::SystemControlAction system_action,
                    std::span<core::ISensorDriver* const> running_drivers,
                    core::SignificantEventRing& events, core::MonotonicTimeMs now_ms) noexcept;
  void publish_progress(std::span<core::ISensorDriver* const> running_drivers,
                        core::SignificantEventRing& events, core::MonotonicTimeMs now_ms) noexcept;
  void publish_diagnostics(std::span<core::ISensorDriver* const> discovered_drivers,
                           core::MonotonicTimeMs now_ms) noexcept;
  void observe_driver_change(const core::MaintenanceDiagnostic& before,
                             const core::MaintenanceDiagnostic& after) noexcept;

  [[nodiscard]] bool active() const noexcept { return active_; }

 private:
  core::MaintenanceDiagnosticsSnapshot diagnostics_{};
  web::MaintenanceSubmissionRequest request_{};
  core::MaintenanceDiagnostic progress_{};
  bool diagnostics_dirty_{true};
  bool active_{};
};

}  // namespace enenra::station
