#pragma once

/// @file
/// @brief SCD4x provider and allocation-free variant-profiled runtime driver.

#include <array>
#include <cstdint>
#include <span>

#include "enenra/core/driver_lifecycle.h"
#include "enenra/core/sensor_driver.h"
#include "enenra/core/sensor_registry.h"
#include "enenra/sensors/scd4x_registration.h"
#include "scd4x_protocol.h"

namespace enenra::sensors {

class Scd4xDriver final : public core::ISensorDriver {
 public:
  Scd4xDriver() noexcept = default;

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
  [[nodiscard]] core::OperationStatus maintain(core::MaintenanceOperation operation,
                                               core::MonotonicTimeMs now_ms) noexcept override;
  [[nodiscard]] core::DriverOperationResult shutdown(
      core::MonotonicTimeMs now_ms) noexcept override;

 private:
  friend class Scd4xProvider;

  enum class Phase : std::uint8_t {
    inactive,
    normal_poll,
    normal_ready_response,
    normal_measurement_response,
    recovery_wait,
    recovery_stop,
    recovery_reinit,
    recovery_start,
    reprobe_variant_command,
    reprobe_variant_response,
    reprobe_serial_command,
    reprobe_serial_response,
    failed_wait,
  };

  void configure(core::II2cBus& bus, core::DriverIdentity identity, scd4x::Variant variant,
                 bool automatic_self_calibration_enabled) noexcept;
  void reset_instance() noexcept;
  [[nodiscard]] core::DriverOperationResult service_normal(core::MonotonicTimeMs now_ms) noexcept;
  [[nodiscard]] core::DriverOperationResult service_recovery(core::MonotonicTimeMs now_ms) noexcept;
  [[nodiscard]] core::DriverOperationResult acquisition_error(
      core::OperationError error, core::MonotonicTimeMs now_ms) noexcept;
  [[nodiscard]] core::DriverOperationResult fail_recovery(core::OperationError error,
                                                          core::MonotonicTimeMs now_ms) noexcept;
  [[nodiscard]] core::DriverOperationResult accepted_measurement(
      std::span<const std::uint8_t> frame, core::MonotonicTimeMs now_ms) noexcept;
  [[nodiscard]] core::IoResult write_command(std::uint16_t command) noexcept;
  [[nodiscard]] core::IoResult write_ambient_pressure(std::uint16_t pressure_hpa) noexcept;
  [[nodiscard]] bool accepts_runtime_input() const noexcept;

  core::II2cBus* bus_{};
  core::DriverIdentity identity_{};
  core::DriverLifecycle lifecycle_{};
  scd4x::Variant variant_{scd4x::Variant::unknown};
  Phase phase_{Phase::inactive};
  core::MonotonicTimeMs next_action_ms_{};
  core::MonotonicTimeMs measurement_progress_ms_{};
  core::MonotonicTimeMs warmup_started_ms_{};
  bool has_warmup_start_{};
  bool automatic_self_calibration_enabled_{};
  bool reprobe_mode_{};
  std::uint16_t applied_pressure_hpa_{};
  bool has_applied_pressure_{};
  core::DriverInputDiagnostic pressure_input_{};
  core::BoundedVector<core::Metric, 3> metrics_{};
};

class Scd4xProvider final : public core::ISensorDriverProvider {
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
    wake,
    stop,
    reinit,
    variant_command,
    variant_response,
    serial_command,
    serial_response,
    asc_command,
    asc_response,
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
  scd4x::Variant variant_{scd4x::Variant::unknown};
  Scd4xDriver driver_;
};

}  // namespace enenra::sensors
