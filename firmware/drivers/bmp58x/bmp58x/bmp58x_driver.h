#pragma once

/// @file
/// @brief Private BMP58x driver and provider.

#include "enenra/core/driver_lifecycle.h"
#include "enenra/core/sensor_driver.h"
#include "enenra/sensors/bmp58x_registration.h"

namespace enenra::sensors {

class Bmp58xDriver final : public core::ISensorDriver {
 public:
  void configure(core::II2cBus& bus, core::DriverIdentity identity) noexcept;
  [[nodiscard]] const core::DriverIdentity& identity() const noexcept override { return identity_; }
  [[nodiscard]] std::span<const core::SourceCapabilityDescriptor> capabilities()
      const noexcept override;
  [[nodiscard]] const core::DriverTimingProfile& timing_profile() const noexcept override;
  [[nodiscard]] std::span<const core::DriverInputDescriptor> input_descriptors()
      const noexcept override {
    return {};
  }
  [[nodiscard]] core::DriverInputResult update_input(
      const core::DriverInputUpdate& /*update*/,
      core::MonotonicTimeMs /*now_ms*/) noexcept override {
    return {.status = core::OperationStatus::unsupported,
            .state = core::DriverInputState::rejected};
  }
  [[nodiscard]] std::span<const core::DriverInputDiagnostic> input_diagnostics()
      const noexcept override {
    return {};
  }
  [[nodiscard]] core::DriverState state() const noexcept override { return lifecycle_.state(); }
  [[nodiscard]] core::DriverOperationResult start(core::MonotonicTimeMs now_ms) noexcept override;
  [[nodiscard]] core::DriverOperationResult service(core::MonotonicTimeMs now_ms) noexcept override;
  [[nodiscard]] core::DriverDiagnosticSnapshot diagnostics() const noexcept override;
  [[nodiscard]] std::span<const core::MaintenanceOperation> maintenance_operations()
      const noexcept override {
    return {};
  }
  [[nodiscard]] core::OperationStatus maintain(
      core::MaintenanceOperation /*operation*/, core::MonotonicTimeMs /*now_ms*/,
      core::MaintenanceParameters /*parameters*/) noexcept override {
    return core::OperationStatus::unsupported;
  }
  [[nodiscard]] core::DriverOperationResult shutdown(
      core::MonotonicTimeMs now_ms) noexcept override;

 private:
  enum class Phase : std::uint8_t {
    inactive,
    reset,
    reset_status,
    configure_standby,
    configure_channels,
    configure_ready,
    clear_ready,
    trigger,
    wait_ready,
    read_measurement,
    reprobe,
  };

  [[nodiscard]] core::DriverOperationResult write_step(std::uint8_t reg, std::uint8_t value,
                                                       core::OperationContext context, Phase next,
                                                       core::MonotonicTimeMs deadline,
                                                       core::MonotonicTimeMs now_ms) noexcept;
  [[nodiscard]] core::DriverOperationResult read_status(core::MonotonicTimeMs now_ms) noexcept;
  [[nodiscard]] core::DriverOperationResult read_measurement(core::MonotonicTimeMs now_ms) noexcept;
  [[nodiscard]] core::DriverOperationResult reprobe(core::MonotonicTimeMs now_ms) noexcept;
  [[nodiscard]] core::DriverOperationResult fail(core::OperationError error,
                                                 core::MonotonicTimeMs now_ms) noexcept;
  [[nodiscard]] core::DriverOperationResult pending(Phase phase,
                                                    core::MonotonicTimeMs deadline) noexcept;
  [[nodiscard]] core::OperationError read(std::uint8_t reg, std::span<std::uint8_t> bytes,
                                          core::OperationContext context) noexcept;

  core::DriverIdentity identity_{};
  core::II2cBus* bus_{};
  core::DriverLifecycle lifecycle_{};
  decltype(core::DriverDiagnosticSnapshot::device_status) device_status_{};
  std::array<core::Metric, 2> metrics_{};
  core::MonotonicTimeMs next_action_ms_{};
  core::MonotonicTimeMs triggered_ms_{};
  Phase phase_{Phase::inactive};
  bool recovering_{};
  bool reprobe_attempt_{};
  bool pressure_caveat_{};
};

class Bmp58xProvider final : public core::ISensorDriverProvider {
 public:
  [[nodiscard]] std::span<const core::ProbeEndpoint> endpoints() const noexcept override;
  [[nodiscard]] core::ProbeResult begin_probe(core::ProbeEndpoint endpoint,
                                              core::MonotonicTimeMs now_ms) noexcept override;
  [[nodiscard]] core::ProbeResult step_probe(core::II2cBus& bus,
                                             core::MonotonicTimeMs now_ms) noexcept override;
  [[nodiscard]] core::ISensorDriver* create(core::II2cBus& bus) noexcept override;
  void reset() noexcept override;

 private:
  Bmp58xDriver driver_{};
  core::ProbeEndpoint endpoint_{};
  core::ProbeResult result_{};
};

}  // namespace enenra::sensors
