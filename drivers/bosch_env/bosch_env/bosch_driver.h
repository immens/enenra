#pragma once

/// @file
/// @brief Positive-ID BME280/BMP280 provider and bounded runtime driver.

#include <array>
#include <cstdint>
#include <span>

#include "aqi/core/driver_lifecycle.h"
#include "aqi/core/sensor_driver.h"
#include "aqi/core/sensor_registry.h"
#include "aqi/sensors/bosch_env_registration.h"
#include "bosch_protocol.h"

namespace aqi::sensors {

class BoschEnvironmentalDriver final : public core::ISensorDriver {
 public:
  BoschEnvironmentalDriver() noexcept;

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
  friend class BoschEnvironmentalProvider;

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
                 bosch::Variant variant) noexcept;
  void reset_instance() noexcept;
  [[nodiscard]] core::DriverOperationResult initialize_step(core::MonotonicTimeMs now_ms) noexcept;
  [[nodiscard]] core::DriverOperationResult acquire_step(core::MonotonicTimeMs now_ms) noexcept;
  [[nodiscard]] core::DriverOperationResult start_initialization(core::MonotonicTimeMs now_ms,
                                                                 bool recovery) noexcept;
  [[nodiscard]] core::DriverOperationResult handle_error(core::OperationStatus status,
                                                         core::MonotonicTimeMs now_ms) noexcept;
  [[nodiscard]] core::DriverOperationResult initialization_error(
      core::OperationStatus status, core::MonotonicTimeMs now_ms) noexcept;
  [[nodiscard]] core::DriverOperationResult fail_recovery(core::OperationStatus status,
                                                          core::MonotonicTimeMs now_ms) noexcept;
  [[nodiscard]] core::OperationStatus write_register(std::uint8_t reg, std::uint8_t value) noexcept;
  [[nodiscard]] core::OperationStatus read_registers(std::uint8_t reg,
                                                     std::span<std::uint8_t> bytes) noexcept;

  core::II2cBus* bus_{};
  core::DriverIdentity identity_{};
  core::DriverLifecycle lifecycle_{};
  bosch::Variant variant_{bosch::Variant::unknown};
  bosch::Calibration calibration_{};
  Phase phase_{Phase::inactive};
  core::MonotonicTimeMs next_action_ms_{};
  core::MonotonicTimeMs measurement_started_ms_{};
  bool recovering_{};
  core::BoundedVector<core::Metric, 3> metrics_{};
};

class BoschEnvironmentalProvider final : public core::ISensorDriverProvider {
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
  bosch::Variant variant_{bosch::Variant::unknown};
  BoschEnvironmentalDriver driver_;
};

}  // namespace aqi::sensors
