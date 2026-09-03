#include "enenra/core/maintenance.h"

#include <doctest/doctest.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

namespace {

namespace core = enenra::core;

class MaintenanceDriver final : public core::ISensorDriver {
 public:
  explicit MaintenanceDriver(const std::uint64_t instance_id,
                             const std::size_t operation_count = 1U) noexcept
      : identity_{.driver_type = "test",
                  .manufacturer = "Test",
                  .model = "Maintained",
                  .bus_id = 0U,
                  .address = 0x69U,
                  .instance_id = instance_id},
        operation_count_(operation_count) {
    diagnostic_.maintenance.available = true;
    diagnostic_.maintenance.state = core::MaintenanceState::idle;
  }

  [[nodiscard]] const core::DriverIdentity& identity() const noexcept override { return identity_; }
  [[nodiscard]] std::span<const core::SourceCapabilityDescriptor> capabilities()
      const noexcept override {
    return {};
  }
  [[nodiscard]] const core::DriverTimingProfile& timing_profile() const noexcept override {
    return timing_;
  }
  [[nodiscard]] std::span<const core::DriverInputDescriptor> input_descriptors()
      const noexcept override {
    return {};
  }
  [[nodiscard]] core::DriverInputResult update_input(const core::DriverInputUpdate&,
                                                     core::MonotonicTimeMs) noexcept override {
    return {.status = core::OperationStatus::unsupported,
            .state = core::DriverInputState::rejected};
  }
  [[nodiscard]] std::span<const core::DriverInputDiagnostic> input_diagnostics()
      const noexcept override {
    return {};
  }
  [[nodiscard]] core::DriverState state() const noexcept override {
    return core::DriverState::operational;
  }
  [[nodiscard]] core::DriverOperationResult start(core::MonotonicTimeMs) noexcept override {
    return {};
  }
  [[nodiscard]] core::DriverOperationResult service(core::MonotonicTimeMs) noexcept override {
    return {};
  }
  [[nodiscard]] core::DriverDiagnosticSnapshot diagnostics() const noexcept override {
    return diagnostic_;
  }
  [[nodiscard]] std::span<const core::MaintenanceOperation> maintenance_operations()
      const noexcept override {
    return {operations_.data(), operation_count_};
  }
  [[nodiscard]] core::OperationStatus maintain(
      const core::MaintenanceOperation operation, const core::MonotonicTimeMs now_ms,
      const core::MaintenanceParameters) noexcept override {
    last_operation_ = operation;
    last_request_ms_ = now_ms;
    return maintenance_result_;
  }
  [[nodiscard]] core::DriverOperationResult shutdown(core::MonotonicTimeMs) noexcept override {
    return {};
  }

  void set_maintenance_result(const core::OperationStatus result) noexcept {
    maintenance_result_ = result;
  }
  [[nodiscard]] core::MaintenanceOperation last_operation() const noexcept {
    return last_operation_;
  }
  [[nodiscard]] core::MonotonicTimeMs last_request_ms() const noexcept { return last_request_ms_; }

 private:
  core::DriverIdentity identity_{};
  core::DriverTimingProfile timing_{};
  core::DriverDiagnosticSnapshot diagnostic_{};
  std::array<core::MaintenanceOperation, 2> operations_{
      core::MaintenanceOperation::fan_cleaning,
      core::MaintenanceOperation::fan_cleaning,
  };
  std::size_t operation_count_{};
  core::OperationStatus maintenance_result_{core::OperationStatus::pending};
  core::MaintenanceOperation last_operation_{core::MaintenanceOperation::none};
  core::MonotonicTimeMs last_request_ms_{};
};

TEST_CASE("maintenance diagnostics copies every runtime capability") {
  MaintenanceDriver first{11U};
  MaintenanceDriver second{12U, 0U};
  std::array<core::ISensorDriver*, 2> drivers{&first, &second};
  core::MaintenanceDiagnosticsSnapshot snapshot{};
  CHECK_EQ(core::build_maintenance_diagnostics(drivers, 100U, snapshot),
           core::MaintenanceDiagnosticsStatus::ok);
  CHECK_EQ(snapshot.captured_ms, 100U);
  CHECK_EQ(snapshot.devices.size(), 2U);
  CHECK_EQ(snapshot.devices[0].instance_id, 11U);
  CHECK_EQ(snapshot.devices[0].operations.size(), 1U);
  CHECK_EQ(snapshot.devices[0].operations[0], core::MaintenanceOperation::fan_cleaning);
  CHECK(snapshot.devices[1].operations.empty());
}

TEST_CASE("maintenance diagnostics rejects duplicate identities and operation descriptors") {
  MaintenanceDriver first{11U};
  MaintenanceDriver duplicate{11U};
  std::array<core::ISensorDriver*, 2> drivers{&first, &duplicate};
  core::MaintenanceDiagnosticsSnapshot snapshot{};
  CHECK_EQ(core::build_maintenance_diagnostics(drivers, 100U, snapshot),
           core::MaintenanceDiagnosticsStatus::duplicate_driver);

  MaintenanceDriver duplicate_operation{12U, 2U};
  std::array<core::ISensorDriver*, 1> invalid_operations{&duplicate_operation};
  CHECK_EQ(core::build_maintenance_diagnostics(invalid_operations, 100U, snapshot),
           core::MaintenanceDiagnosticsStatus::duplicate_operation);
}

TEST_CASE("maintenance admission routes one typed operation to one concrete instance") {
  MaintenanceDriver first{11U};
  MaintenanceDriver second{12U};
  second.set_maintenance_result(core::OperationStatus::not_ready);
  std::array<core::ISensorDriver*, 2> drivers{&first, &second};

  CHECK_EQ(core::request_maintenance(drivers, 11U, core::MaintenanceOperation::fan_cleaning, 200U),
           core::OperationStatus::pending);
  CHECK_EQ(first.last_operation(), core::MaintenanceOperation::fan_cleaning);
  CHECK_EQ(first.last_request_ms(), 200U);
  CHECK_EQ(second.last_operation(), core::MaintenanceOperation::none);
  CHECK_EQ(core::request_maintenance(drivers, 12U, core::MaintenanceOperation::fan_cleaning, 201U),
           core::OperationStatus::not_ready);
  CHECK_EQ(core::request_maintenance(drivers, 99U, core::MaintenanceOperation::fan_cleaning, 202U),
           core::OperationStatus::no_match);
  CHECK_EQ(core::request_maintenance(drivers, 11U, core::MaintenanceOperation::forced_recalibration,
                                     203U),
           core::OperationStatus::unsupported);
  CHECK_EQ(core::request_maintenance(drivers, 0U, core::MaintenanceOperation::fan_cleaning, 204U),
           core::OperationStatus::invalid_argument);
}

}  // namespace
