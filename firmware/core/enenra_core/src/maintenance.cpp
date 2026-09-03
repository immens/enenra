#include "enenra/core/maintenance.h"

#include <algorithm>

namespace enenra::core {
namespace {

[[nodiscard]] bool valid_operation(const MaintenanceOperation operation) noexcept {
  return operation > MaintenanceOperation::none && operation < MaintenanceOperation::count;
}

[[nodiscard]] bool contains_operation(const std::span<const MaintenanceOperation> operations,
                                      const MaintenanceOperation candidate) noexcept {
  return std::ranges::any_of(operations,
                             [candidate](const MaintenanceOperation operation) noexcept {
                               return operation == candidate;
                             });
}

}  // namespace

MaintenanceDiagnosticsStatus build_maintenance_diagnostics(
    const std::span<ISensorDriver* const> drivers, const MonotonicTimeMs now_ms,
    MaintenanceDiagnosticsSnapshot& output) noexcept {
  output = {};
  output.captured_ms = now_ms;

  for (std::size_t index = 0U; index < drivers.size(); ++index) {
    ISensorDriver* const driver = drivers[index];
    if (driver == nullptr || driver->identity().instance_id == 0U) {
      return MaintenanceDiagnosticsStatus::invalid_driver;
    }
    for (std::size_t previous = 0U; previous < index; ++previous) {
      if (drivers[previous] != nullptr &&
          drivers[previous]->identity().instance_id == driver->identity().instance_id) {
        return MaintenanceDiagnosticsStatus::duplicate_driver;
      }
    }

    MaintenanceDeviceCapability device{.instance_id = driver->identity().instance_id};
    const std::span<const MaintenanceOperation> operations = driver->maintenance_operations();
    for (std::size_t operation_index = 0U; operation_index < operations.size(); ++operation_index) {
      const MaintenanceOperation operation = operations[operation_index];
      if (!valid_operation(operation)) {
        return MaintenanceDiagnosticsStatus::invalid_operation;
      }
      if (contains_operation(operations.first(operation_index), operation)) {
        return MaintenanceDiagnosticsStatus::duplicate_operation;
      }
      if (!device.operations.push_back(operation)) {
        return MaintenanceDiagnosticsStatus::capacity_exceeded;
      }
    }
    if (!output.devices.push_back(device)) {
      return MaintenanceDiagnosticsStatus::capacity_exceeded;
    }
  }
  return MaintenanceDiagnosticsStatus::ok;
}

OperationStatus request_maintenance(const std::span<ISensorDriver* const> drivers,
                                    const std::uint64_t instance_id,
                                    const MaintenanceOperation operation,
                                    const MonotonicTimeMs now_ms,
                                    const MaintenanceParameters parameters) noexcept {
  if (instance_id == 0U || !valid_operation(operation)) {
    return OperationStatus::invalid_argument;
  }

  ISensorDriver* matched{};
  for (ISensorDriver* const driver : drivers) {
    if (driver == nullptr || driver->identity().instance_id != instance_id) {
      continue;
    }
    if (matched != nullptr) {
      return OperationStatus::invalid_state;
    }
    matched = driver;
  }
  if (matched == nullptr) {
    return OperationStatus::no_match;
  }
  if (!contains_operation(matched->maintenance_operations(), operation)) {
    return OperationStatus::unsupported;
  }
  return matched->maintain(operation, now_ms, parameters);
}

std::string_view to_string(const MaintenanceDiagnosticsStatus status) noexcept {
  switch (status) {
    case MaintenanceDiagnosticsStatus::ok:
      return "ok";
    case MaintenanceDiagnosticsStatus::invalid_driver:
      return "invalid_driver";
    case MaintenanceDiagnosticsStatus::duplicate_driver:
      return "duplicate_driver";
    case MaintenanceDiagnosticsStatus::invalid_operation:
      return "invalid_operation";
    case MaintenanceDiagnosticsStatus::duplicate_operation:
      return "duplicate_operation";
    case MaintenanceDiagnosticsStatus::capacity_exceeded:
      return "capacity_exceeded";
  }
  return "invalid_driver";
}

}  // namespace enenra::core
