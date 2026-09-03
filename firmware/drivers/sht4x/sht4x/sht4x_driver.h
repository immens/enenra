#pragma once

/// @file
/// @brief SHT4x family provider and allocation-free runtime driver.

#include <cstdint>
#include <span>

#include "enenra/core/driver_lifecycle.h"
#include "enenra/core/sensor_driver.h"
#include "enenra/core/sensor_registry.h"
#include "enenra/sensors/sht4x_registration.h"

namespace enenra::sensors {

class Sht4xDriver final : public core::ISensorDriver {
 public:
  Sht4xDriver() noexcept;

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
  friend class Sht4xProvider;

  enum class Phase : std::uint8_t {
    inactive,
    trigger_measurement,
    read_measurement,
    recovery_wait,
    recovery_reset_wait,
    recovery_serial_read,
    failed_wait,
    failed_serial_read,
  };

  void configure(core::II2cBus& bus, core::DriverIdentity identity) noexcept;
  void reset_instance() noexcept;
  [[nodiscard]] core::DriverOperationResult service_acquisition(
      core::MonotonicTimeMs now_ms) noexcept;
  [[nodiscard]] core::DriverOperationResult service_recovery(core::MonotonicTimeMs now_ms) noexcept;
  [[nodiscard]] core::DriverOperationResult acquisition_error(
      core::OperationError error, core::MonotonicTimeMs now_ms) noexcept;
  [[nodiscard]] core::DriverOperationResult fail_recovery(core::OperationError error,
                                                          core::MonotonicTimeMs now_ms) noexcept;
  [[nodiscard]] core::DriverOperationResult complete_serial_check(
      core::MonotonicTimeMs now_ms) noexcept;
  [[nodiscard]] core::IoResult write_command(std::uint8_t command) noexcept;

  core::II2cBus* bus_{};
  core::DriverIdentity identity_{};
  core::DriverLifecycle lifecycle_{};
  Phase phase_{Phase::inactive};
  core::MonotonicTimeMs next_action_ms_{};
  core::MonotonicTimeMs measurement_started_ms_{};
  std::uint8_t previous_accuracy_caveats_{};
  core::BoundedVector<core::Metric, 2> metrics_{};
};

class Sht4xProvider final : public core::ISensorDriverProvider {
 public:
  [[nodiscard]] std::span<const core::ProbeEndpoint> endpoints() const noexcept override;
  [[nodiscard]] core::ProbeResult begin_probe(core::ProbeEndpoint endpoint,
                                              core::MonotonicTimeMs now_ms) noexcept override;
  [[nodiscard]] core::ProbeResult step_probe(core::II2cBus& bus,
                                             core::MonotonicTimeMs now_ms) noexcept override;
  [[nodiscard]] core::ISensorDriver* create(core::II2cBus& bus) noexcept override;
  void reset() noexcept override;

 private:
  enum class Phase : std::uint8_t { idle, serial_command, serial_read, terminal };

  core::ProbeEndpoint endpoint_{};
  core::ProbeResult result_{};
  Phase phase_{Phase::idle};
  Sht4xDriver driver_;
};

}  // namespace enenra::sensors
