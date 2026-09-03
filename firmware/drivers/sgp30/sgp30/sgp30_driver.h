#pragma once

/// @file
/// @brief SGP30 provider and allocation-free runtime driver.

#include <cstdint>
#include <span>

#include "enenra/core/driver_lifecycle.h"
#include "enenra/core/sensor_driver.h"
#include "enenra/core/sensor_registry.h"
#include "enenra/sensors/sgp30_registration.h"

namespace enenra::sensors {

class Sgp30Driver final : public core::ISensorDriver {
 public:
  Sgp30Driver() noexcept = default;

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
  friend class Sgp30Provider;

  enum class Phase : std::uint8_t {
    inactive,
    normal_wait,
    normal_measurement_response,
    recovery_wait,
    recovery_complete,
    reprobe_serial_command,
    reprobe_serial_response,
    reprobe_feature_command,
    reprobe_feature_response,
    failed_wait,
  };

  void configure(core::II2cBus& bus, core::DriverIdentity identity) noexcept;
  void reset_instance() noexcept;
  [[nodiscard]] core::DriverOperationResult service_normal(core::MonotonicTimeMs now_ms) noexcept;
  [[nodiscard]] core::DriverOperationResult service_recovery(core::MonotonicTimeMs now_ms) noexcept;
  [[nodiscard]] core::DriverOperationResult accepted_measurement(
      std::span<const std::uint8_t> frame, core::MonotonicTimeMs now_ms) noexcept;
  [[nodiscard]] core::DriverOperationResult acquisition_error(
      core::OperationError error, core::MonotonicTimeMs now_ms) noexcept;
  [[nodiscard]] core::DriverOperationResult fail_recovery(core::OperationError error,
                                                          core::MonotonicTimeMs now_ms) noexcept;
  [[nodiscard]] core::IoResult write_command(std::uint16_t command) noexcept;
  [[nodiscard]] core::IoResult write_absolute_humidity(std::uint16_t word) noexcept;
  [[nodiscard]] bool accepts_runtime_input() const noexcept;
  void restart_initialization(core::MonotonicTimeMs now_ms) noexcept;

  core::II2cBus* bus_{};
  core::DriverIdentity identity_{};
  core::DriverLifecycle lifecycle_{};
  Phase phase_{Phase::inactive};
  core::MonotonicTimeMs next_action_ms_{};
  core::MonotonicTimeMs last_measurement_command_ms_{};
  std::uint8_t initialization_samples_{};
  bool reprobe_mode_{};
  std::uint16_t applied_humidity_word_{};
  bool has_applied_humidity_{};
  core::DriverInputDiagnostic humidity_input_{};
  core::BoundedVector<core::Metric, 2> metrics_{};
};

class Sgp30Provider final : public core::ISensorDriverProvider {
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
    serial_command,
    serial_response,
    feature_command,
    feature_response,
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
  Sgp30Driver driver_;
};

}  // namespace enenra::sensors
