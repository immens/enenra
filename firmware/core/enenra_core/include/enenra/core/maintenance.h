#pragma once

/// @file
/// @brief Fixed-capacity sensor-maintenance admission and diagnostics contracts.

#include <cstdint>
#include <span>

#include "enenra/core/profile_capacity.h"
#include "enenra/core/sensor_driver.h"

namespace enenra::core {

inline constexpr std::size_t kMaximumMaintenanceOperationsPerDriver =
    static_cast<std::size_t>(MaintenanceOperation::count) - 1U;

struct MaintenanceDeviceCapability {
  std::uint64_t instance_id{};
  BoundedVector<MaintenanceOperation, kMaximumMaintenanceOperationsPerDriver> operations{};
};

/// One self-contained station-task copy of maintenance capabilities.
///
/// Current identity/health already travels through `StationSnapshot`; this separate object carries
/// only the operation capability that intentionally stays outside the current-view JSON contract.
struct MaintenanceDiagnosticsSnapshot {
  MonotonicTimeMs captured_ms{};
  BoundedVector<MaintenanceDeviceCapability, kSensorDriverCapacity> devices{};
};

enum class MaintenanceDiagnosticsStatus : std::uint8_t {
  ok,
  invalid_driver,
  duplicate_driver,
  invalid_operation,
  duplicate_operation,
  capacity_exceeded,
};

/// Builds one coherent diagnostics copy without retaining the supplied driver span.
[[nodiscard]] MaintenanceDiagnosticsStatus build_maintenance_diagnostics(
    std::span<ISensorDriver* const> drivers, MonotonicTimeMs now_ms,
    MaintenanceDiagnosticsSnapshot& output) noexcept;

/// Routes one typed operation to exactly one positively identified runtime driver.
///
/// The caller owns serialization and progress tracking. This function performs no polling,
/// persistence, recovery, logging, or presentation work.
[[nodiscard]] OperationStatus request_maintenance(std::span<ISensorDriver* const> drivers,
                                                  std::uint64_t instance_id,
                                                  MaintenanceOperation operation,
                                                  MonotonicTimeMs now_ms,
                                                  MaintenanceParameters parameters = {}) noexcept;

[[nodiscard]] std::string_view to_string(MaintenanceDiagnosticsStatus status) noexcept;

}  // namespace enenra::core
