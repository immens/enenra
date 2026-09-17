#pragma once

/// @file
/// @brief Allocation-free SFA40 provider and continuous-measurement driver.

#include <cstdint>
#include <span>

#include "enenra/core/driver_lifecycle.h"
#include "enenra/core/sensor_registry.h"
#include "enenra/sensors/sfa4x_registration.h"

namespace enenra::sensors {

class Sfa4xDriver final : public core::ISensorDriver {
 public:
  Sfa4xDriver() noexcept;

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
  friend class Sfa4xProvider;

  enum class Phase : std::uint8_t {
    inactive,
    start_command,
    measure_command,
    measure_read,
    recovery_stop,
    recovery_serial_command,
    recovery_serial_read,
    failed_wait,
  };

  void configure(core::II2cBus& bus, core::DriverIdentity identity) noexcept;
  void reset_instance() noexcept;
  [[nodiscard]] core::IoResult write_command(std::uint16_t command) noexcept;
  [[nodiscard]] core::DriverOperationResult acquisition_error(
      core::OperationError error, core::MonotonicTimeMs now_ms) noexcept;
  [[nodiscard]] core::DriverOperationResult recovery_error(core::OperationError error,
                                                           core::MonotonicTimeMs now_ms) noexcept;
  [[nodiscard]] core::DriverOperationResult service_recovery(core::MonotonicTimeMs now_ms) noexcept;

  core::II2cBus* bus_{};
  core::DriverIdentity identity_{};
  core::DriverLifecycle lifecycle_{};
  Phase phase_{Phase::inactive};
  core::MonotonicTimeMs next_action_ms_{};
  core::MonotonicTimeMs continuous_started_ms_{};
  core::MonotonicTimeMs read_command_ms_{};
  bool previous_accuracy_caveat_{};
  core::BoundedVector<core::Metric, 1> metrics_{};
};

class Sfa4xProvider final : public core::ISensorDriverProvider {
 public:
  [[nodiscard]] std::span<const core::ProbeEndpoint> endpoints() const noexcept override;
  [[nodiscard]] core::ProbeResult begin_probe(core::ProbeEndpoint endpoint,
                                              core::MonotonicTimeMs now_ms) noexcept override;
  [[nodiscard]] core::ProbeResult step_probe(core::II2cBus& bus,
                                             core::MonotonicTimeMs now_ms) noexcept override;
  [[nodiscard]] core::ISensorDriver* create(core::II2cBus& bus) noexcept override;
  void reset() noexcept override;

 private:
  enum class Phase : std::uint8_t { idle, stop, serial_command, serial_read, terminal };
  core::ProbeEndpoint endpoint_{};
  core::ProbeResult result_{};
  Phase phase_{Phase::idle};
  bool stop_attempted_{};
  Sfa4xDriver driver_;
};

}  // namespace enenra::sensors
