#pragma once

/// @file
/// @brief SCD41 provider and allocation-free runtime driver.

#include <array>
#include <cstdint>
#include <span>

#include "aqi/core/sensor_driver.h"
#include "aqi/core/sensor_registry.h"

namespace aqi::sensors {

class Scd41Driver final : public core::ISensorDriver {
 public:
  Scd41Driver() noexcept = default;

  [[nodiscard]] const core::DriverIdentity& identity() const noexcept override;
  [[nodiscard]] std::span<const core::SourceCapabilityDescriptor> capabilities()
      const noexcept override;
  [[nodiscard]] const core::DriverTimingProfile& timing_profile() const noexcept override;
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
  friend class Scd41Provider;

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

  void configure(core::II2cBus& bus, core::DriverIdentity identity,
                 bool automatic_self_calibration_enabled) noexcept;
  void reset_instance() noexcept;
  [[nodiscard]] core::DriverOperationResult service_normal(core::MonotonicTimeMs now_ms) noexcept;
  [[nodiscard]] core::DriverOperationResult service_recovery(core::MonotonicTimeMs now_ms) noexcept;
  [[nodiscard]] core::DriverOperationResult acquisition_error(
      core::OperationStatus status, core::MonotonicTimeMs now_ms) noexcept;
  [[nodiscard]] core::DriverOperationResult fail_recovery(core::OperationStatus status,
                                                          core::MonotonicTimeMs now_ms) noexcept;
  [[nodiscard]] core::DriverOperationResult accepted_measurement(
      std::span<const std::uint8_t> frame, core::MonotonicTimeMs now_ms) noexcept;
  [[nodiscard]] core::OperationStatus write_command(std::uint16_t command) noexcept;

  core::II2cBus* bus_{};
  core::DriverIdentity identity_{};
  core::DriverState state_{core::DriverState::unavailable};
  Phase phase_{Phase::inactive};
  core::MonotonicTimeMs next_action_ms_{};
  core::MonotonicTimeMs warmup_started_ms_{};
  core::MonotonicTimeMs last_success_ms_{};
  core::OperationStatus last_error_{core::OperationStatus::ok};
  std::uint32_t consecutive_errors_{};
  std::uint8_t recovery_cycle_{};
  bool has_warmup_start_{};
  bool automatic_self_calibration_enabled_{};
  bool reprobe_mode_{};
};

class Scd41Provider final : public core::ISensorDriverProvider {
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
  std::uint16_t variant_{};
  Scd41Driver driver_;
};

/// Adds the statically owned SCD41 provider to the common startup registry.
[[nodiscard]] core::ProviderRegistryStatus register_scd41_provider(
    core::SensorProviderRegistry& registry) noexcept;

}  // namespace aqi::sensors
