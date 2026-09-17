#pragma once

/// @file
/// @brief Positive-ID BME280/BMP280 provider and bounded runtime driver.

#include <array>
#include <cstdint>
#include <span>

#include "bme280_bmp280_protocol.h"
#include "enenra/core/driver_lifecycle.h"
#include "enenra/core/sensor_driver.h"
#include "enenra/core/sensor_registry.h"
#include "enenra/sensors/bme280_bmp280_registration.h"

namespace enenra::sensors {

class Bme280Bmp280Driver final : public core::ISensorDriver {
 public:
  Bme280Bmp280Driver() noexcept;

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
  [[nodiscard]] const core::RawUnavailableTrace* raw_unavailable_trace() const noexcept override;
  [[nodiscard]] std::span<const core::MaintenanceOperation> maintenance_operations()
      const noexcept override;
  [[nodiscard]] core::OperationStatus maintain(
      core::MaintenanceOperation operation, core::MonotonicTimeMs now_ms,
      core::MaintenanceParameters parameters = {}) noexcept override;
  [[nodiscard]] core::DriverOperationResult shutdown(
      core::MonotonicTimeMs now_ms) noexcept override;

 private:
  friend class Bme280Bmp280Provider;

  enum class Phase : std::uint8_t {
    inactive,
    initialization_wait,
    calibration_temperature_pressure,
    calibration_humidity,
    configure_humidity,
    configure_filter,
    trigger_measurement,
    read_measurement,
    recovery_wait,
    failed_wait,
    reprobe,
  };

  void configure(core::II2cBus& bus, core::DriverIdentity identity,
                 bme280_bmp280::Variant variant) noexcept;
  void reset_instance() noexcept;
  [[nodiscard]] core::DriverOperationResult initialize_step(core::MonotonicTimeMs now_ms) noexcept;
  [[nodiscard]] core::DriverOperationResult acquire_step(core::MonotonicTimeMs now_ms) noexcept;
  void capture_raw_unavailable(const bme280_bmp280::RawMeasurement& raw,
                               std::span<const std::uint8_t> frame,
                               core::MonotonicTimeMs now_ms) noexcept;
  [[nodiscard]] core::DriverOperationResult start_initialization(core::MonotonicTimeMs now_ms,
                                                                 bool recovery) noexcept;
  [[nodiscard]] core::DriverOperationResult handle_error(core::OperationError error,
                                                         core::MonotonicTimeMs now_ms) noexcept;
  [[nodiscard]] core::DriverOperationResult initialization_error(
      core::OperationError error, core::MonotonicTimeMs now_ms) noexcept;
  [[nodiscard]] core::DriverOperationResult fail_recovery(core::OperationError error,
                                                          core::MonotonicTimeMs now_ms) noexcept;
  [[nodiscard]] core::IoResult write_register(std::uint8_t reg, std::uint8_t value) noexcept;
  [[nodiscard]] core::IoResult read_registers(std::uint8_t reg,
                                              std::span<std::uint8_t> bytes) noexcept;

  core::II2cBus* bus_{};
  core::DriverIdentity identity_{};
  core::DriverLifecycle lifecycle_{};
  bme280_bmp280::Variant variant_{bme280_bmp280::Variant::unknown};
  bme280_bmp280::Calibration calibration_{};
  Phase phase_{Phase::inactive};
  core::MonotonicTimeMs next_action_ms_{};
  core::MonotonicTimeMs measurement_started_ms_{};
  bool recovering_{};
  core::RawUnavailableTrace raw_unavailable_trace_{};
  std::array<std::uint8_t, 8> previous_accepted_frame_{};
  core::MonotonicTimeMs previous_accepted_ms_{};
  bool previous_accepted_present_{};
  core::BoundedVector<core::Metric, 3> metrics_{};
};

class Bme280Bmp280Provider final : public core::ISensorDriverProvider {
 public:
  [[nodiscard]] std::span<const core::ProbeEndpoint> endpoints() const noexcept override;
  [[nodiscard]] core::ProbeResult begin_probe(core::ProbeEndpoint endpoint,
                                              core::MonotonicTimeMs now_ms) noexcept override;
  [[nodiscard]] core::ProbeResult step_probe(core::II2cBus& bus,
                                             core::MonotonicTimeMs now_ms) noexcept override;
  [[nodiscard]] core::ISensorDriver* create(core::II2cBus& bus) noexcept override;
  void reset() noexcept override;

 private:
  core::ProbeEndpoint endpoint_{};
  core::ProbeResult result_{};
  bme280_bmp280::Variant variant_{bme280_bmp280::Variant::unknown};
  Bme280Bmp280Driver driver_;
};

}  // namespace enenra::sensors
