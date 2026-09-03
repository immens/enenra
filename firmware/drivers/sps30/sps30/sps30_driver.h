#pragma once

/// @file
/// @brief SPS30 provider and allocation-free runtime driver.

#include <cstdint>
#include <span>

#include "enenra/core/driver_lifecycle.h"
#include "enenra/core/sensor_driver.h"
#include "enenra/core/sensor_registry.h"
#include "enenra/sensors/sps30_registration.h"

namespace enenra::sensors {

class Sps30Driver final : public core::ISensorDriver {
 public:
  Sps30Driver() noexcept = default;

  [[nodiscard]] const core::DriverIdentity& identity() const noexcept override;
  [[nodiscard]] std::span<const core::SourceCapabilityDescriptor> capabilities()
      const noexcept override;
  [[nodiscard]] const core::DriverTimingProfile& timing_profile() const noexcept override;
  [[nodiscard]] std::span<const core::DriverInputDescriptor> input_descriptors()
      const noexcept override;
  [[nodiscard]] core::DriverInputResult update_input(
      const core::DriverInputUpdate& update, core::MonotonicTimeMs now_ms) noexcept override;
  [[nodiscard]] std::span<const core::DriverInputDiagnostic> input_diagnostics()
      const noexcept override;
  [[nodiscard]] core::DriverState state() const noexcept override;
  [[nodiscard]] core::DriverOperationResult start(core::MonotonicTimeMs now_ms) noexcept override;
  [[nodiscard]] core::DriverOperationResult service(core::MonotonicTimeMs now_ms) noexcept override;
  [[nodiscard]] core::DriverDiagnosticSnapshot diagnostics() const noexcept override;
  [[nodiscard]] std::span<const core::MaintenanceOperation> maintenance_operations()
      const noexcept override;
  [[nodiscard]] core::OperationStatus maintain(
      core::MaintenanceOperation operation, core::MonotonicTimeMs now_ms,
      core::MaintenanceParameters parameters = {}) noexcept override;
  [[nodiscard]] core::DriverOperationResult shutdown(
      core::MonotonicTimeMs now_ms) noexcept override;

 private:
  friend class Sps30Provider;

  enum class Phase : std::uint8_t {
    inactive,
    normal_poll,
    normal_status_response,
    normal_ready_response,
    normal_measurement_response,
    maintenance_cleaning_wait,
    recovery_wait,
    recovery_status_response,
    recovery_stop,
    recovery_start,
    recovery_complete,
    reprobe_product_command,
    reprobe_product_response,
    reprobe_serial_command,
    reprobe_serial_response,
    failed_wait,
  };

  enum class DeviceStatusReadMode : std::uint8_t { background, recovery };

  void configure(core::II2cBus& bus, core::DriverIdentity identity) noexcept;
  void reset_instance() noexcept;
  [[nodiscard]] core::DriverOperationResult service_normal(core::MonotonicTimeMs now_ms) noexcept;
  [[nodiscard]] core::DriverOperationResult service_recovery(core::MonotonicTimeMs now_ms) noexcept;
  [[nodiscard]] core::DriverOperationResult begin_device_status_read(
      core::MonotonicTimeMs now_ms, DeviceStatusReadMode mode) noexcept;
  [[nodiscard]] core::DriverOperationResult complete_device_status_read(
      core::MonotonicTimeMs now_ms, DeviceStatusReadMode mode) noexcept;
  [[nodiscard]] core::DriverOperationResult start_fan_cleaning(
      core::MonotonicTimeMs now_ms) noexcept;
  [[nodiscard]] core::DriverOperationResult fail_maintenance_and_recover(
      core::OperationError error, core::MonotonicTimeMs now_ms) noexcept;
  [[nodiscard]] core::DriverOperationResult accepted_measurement(
      std::span<const std::uint8_t> frame, core::MonotonicTimeMs now_ms) noexcept;
  [[nodiscard]] core::DriverOperationResult acquisition_error(
      core::OperationError error, core::MonotonicTimeMs now_ms,
      core::DiagnosticEventId event_id = core::DiagnosticEventId::acquisition_error,
      std::uint32_t event_detail = 0) noexcept;
  [[nodiscard]] core::DriverOperationResult fail_recovery(core::OperationError error,
                                                          core::MonotonicTimeMs now_ms) noexcept;
  [[nodiscard]] core::IoResult write_command(std::uint16_t command) noexcept;
  [[nodiscard]] core::IoResult write_start_measurement() noexcept;

  core::II2cBus* bus_{};
  core::DriverIdentity identity_{};
  core::DriverLifecycle lifecycle_{};
  Phase phase_{Phase::inactive};
  core::MonotonicTimeMs next_action_ms_{};
  core::MonotonicTimeMs measurement_started_ms_{};
  core::MonotonicTimeMs measurement_progress_ms_{};
  core::MonotonicTimeMs next_device_status_ms_{};
  std::uint16_t accuracy_not_guaranteed_mask_{};
  std::uint32_t reported_device_fault_mask_{};
  bool reprobe_mode_{};
  bool device_status_read_failed_{};
  core::DriverDiagnosticSnapshot::DeviceStatus device_status_{};
  core::MaintenanceDiagnostic maintenance_{};
  bool maintenance_requested_{};
  bool maintenance_needs_fresh_measurement_{};
  core::BoundedVector<core::Metric, 10> metrics_{};
};

class Sps30Provider final : public core::ISensorDriverProvider {
 public:
  [[nodiscard]] std::span<const core::ProbeEndpoint> endpoints() const noexcept override;
  [[nodiscard]] core::ProbeResult begin_probe(core::ProbeEndpoint endpoint,
                                              core::MonotonicTimeMs now_ms) noexcept override;
  [[nodiscard]] core::ProbeResult step_probe(core::II2cBus& bus,
                                             core::MonotonicTimeMs now_ms) noexcept override;
  [[nodiscard]] core::ISensorDriver* create(core::II2cBus& bus) noexcept override;
  void reset() noexcept override;

 private:
  enum class Phase : std::uint8_t {
    idle,
    product_command,
    product_response,
    serial_command,
    serial_response,
    terminal,
  };

  [[nodiscard]] core::ProbeResult pending(core::MonotonicTimeMs next_action_ms) const noexcept;
  [[nodiscard]] core::ProbeResult terminal(core::ProbeState state,
                                           core::OperationStatus status) noexcept;
  [[nodiscard]] core::OperationStatus write_command(core::II2cBus& bus,
                                                    std::uint16_t command) const noexcept;

  core::ProbeEndpoint endpoint_{};
  core::ProbeResult result_{};
  Phase phase_{Phase::idle};
  Sps30Driver driver_;
};

}  // namespace enenra::sensors
