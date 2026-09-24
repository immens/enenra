#pragma once

/// @file
/// @brief SCD30 provider and allocation-free runtime driver.

#include <cstdint>
#include <span>

#include "enenra/core/driver_lifecycle.h"
#include "enenra/core/sensor_driver.h"
#include "enenra/core/sensor_registry.h"
#include "enenra/sensors/scd30_registration.h"
#include "enenra/sensors/scd_calibration.h"

namespace enenra::sensors {

class Scd30Driver final : public core::ISensorDriver {
 public:
  Scd30Driver() noexcept = default;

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
  friend class Scd30Provider;

  enum class Phase : std::uint8_t {
    inactive,
    startup_interval_response,
    calibration,
    normal_poll,
    normal_ready_response,
    normal_measurement_response,
    recovery_wait,
    recovery_reset_wait,
    reprobe_firmware_command,
    reprobe_firmware_response,
    reprobe_serial_command,
    reprobe_serial_response,
    recovery_interval_command,
    recovery_interval_response,
    recovery_start,
    failed_wait,
  };

  void configure(core::II2cBus& bus, core::DriverIdentity identity) noexcept;
  void reset_instance() noexcept;
  void restart_measurement(core::MonotonicTimeMs now_ms) noexcept;
  [[nodiscard]] core::DriverOperationResult service_normal(core::MonotonicTimeMs now_ms) noexcept;
  [[nodiscard]] core::DriverOperationResult service_recovery(core::MonotonicTimeMs now_ms) noexcept;
  [[nodiscard]] core::DriverOperationResult accepted_measurement(
      std::span<const std::uint8_t> frame, core::MonotonicTimeMs now_ms) noexcept;
  [[nodiscard]] core::DriverOperationResult acquisition_error(
      core::OperationError error, core::MonotonicTimeMs now_ms) noexcept;
  [[nodiscard]] core::DriverOperationResult start_recovery(core::OperationError error,
                                                           core::MonotonicTimeMs now_ms) noexcept;
  [[nodiscard]] core::DriverOperationResult fail_recovery(core::OperationError error,
                                                          core::MonotonicTimeMs now_ms) noexcept;
  [[nodiscard]] core::IoResult write_command(std::uint16_t command) noexcept;
  [[nodiscard]] core::IoResult write_start_measurement(std::uint16_t pressure_hpa) noexcept;
  [[nodiscard]] bool accepts_runtime_input() const noexcept;

  static constexpr ScdCalibrationProfile kCalibrationProfile{
      .get_asc = 0x5306,
      .set_asc = 0x5306,
      .frc = 0x5204,
      .stop = 0,
      .start = 0,
      .persist = 0,
      .reset = 0,
      .command_delay_ms = 16,
      .minimum_reference_ppm = 400,
      .maximum_reference_ppm = 2'000,
      .preparation_ms = 120'000,
      .reference_schedule = core::AutomaticCalibrationSchedule::daily_reference,
      .transaction_budget_ms = 250};
  ScdCalibration calibration_{kCalibrationProfile};
  core::II2cBus* bus_{};
  core::DriverIdentity identity_{};
  core::DriverLifecycle lifecycle_{};
  Phase phase_{Phase::inactive};
  core::MonotonicTimeMs next_action_ms_{};
  core::MonotonicTimeMs measurement_started_ms_{};
  core::MonotonicTimeMs measurement_progress_ms_{};
  bool reprobe_mode_{};
  std::uint16_t applied_pressure_hpa_{};
  bool has_applied_pressure_{};
  bool co2_accuracy_caveat_{};
  core::DriverInputDiagnostic pressure_input_{};
  core::BoundedVector<core::Metric, 3> metrics_{};
};

class Scd30Provider final : public core::ISensorDriverProvider {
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
    firmware_command,
    firmware_response,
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
  Scd30Driver driver_;
};

}  // namespace enenra::sensors
