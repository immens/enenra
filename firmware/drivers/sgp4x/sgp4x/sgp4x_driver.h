#pragma once

/// @file
/// @brief Fixed-storage SGP4x runtime, paired input ownership, and provider.

#include <array>

#include "enenra/core/driver_lifecycle.h"
#include "enenra/core/sensor_registry.h"
#include "sgp4x_algorithm.h"
#include "sgp4x_probe.h"

namespace enenra::sensors {

class Sgp4xDriver final : public core::ISensorDriver {
 public:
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
  friend class Sgp4xProvider;
  /// Provider reset is called only after shutdown; next create/start rebuilds all runtime state.
  void reset() noexcept;
  enum class Phase : std::uint8_t {
    inactive,
    off_wait,
    conditioning_wait,
    measurement_wait,
    response,
    recovery_wait,
    reprobe
  };
  void configure(core::II2cBus& bus, core::DriverIdentity identity, sgp4x::Model model) noexcept;
  [[nodiscard]] core::DriverOperationResult pending() const noexcept;
  [[nodiscard]] core::DriverOperationResult initialize(core::MonotonicTimeMs now_ms) noexcept;
  [[nodiscard]] core::DriverOperationResult measure(core::MonotonicTimeMs now_ms) noexcept;
  [[nodiscard]] core::DriverOperationResult read_measurement(core::MonotonicTimeMs now_ms) noexcept;
  [[nodiscard]] core::DriverOperationResult recover(core::MonotonicTimeMs now_ms) noexcept;
  [[nodiscard]] core::DriverOperationResult restart_failure(core::OperationError error,
                                                            core::MonotonicTimeMs now_ms) noexcept;
  [[nodiscard]] core::DriverOperationResult acquisition_failure(
      core::OperationError error, core::MonotonicTimeMs now_ms) noexcept;
  [[nodiscard]] core::IoResult stop_heater() noexcept;
  [[nodiscard]] bool input_usable(std::size_t index, core::MonotonicTimeMs now_ms) const noexcept;
  void record_inputs(bool canonical_pair, core::IoResult result,
                     core::MonotonicTimeMs now_ms) noexcept;
  void append_index(core::CapabilityId capability, std::uint32_t value,
                    core::MonotonicTimeMs now_ms) noexcept;

  core::II2cBus* bus_{};
  core::DriverIdentity identity_{};
  sgp4x::Model model_{sgp4x::Model::sgp41};
  sgp4x::GasIndexAlgorithm algorithm_{};
  sgp4x::Probe recovery_probe_{};
  core::DriverLifecycle lifecycle_{};
  Phase phase_{Phase::inactive};
  core::MonotonicTimeMs next_action_ms_{};
  core::MonotonicTimeMs conditioning_started_ms_{};
  core::MonotonicTimeMs measurement_slot_ms_{};
  std::uint32_t accepted_samples_{};
  bool recovering_{};
  bool reprobe_attempt_{};
  std::array<core::Metric, 2> inputs_{};
  std::array<core::DriverInputDiagnostic, 2> input_diagnostics_{};
  core::BoundedVector<core::Metric, 2> metrics_{};
};

class Sgp4xProvider final : public core::ISensorDriverProvider {
 public:
  [[nodiscard]] std::span<const core::ProbeEndpoint> endpoints() const noexcept override;
  [[nodiscard]] core::ProbeResult begin_probe(core::ProbeEndpoint endpoint,
                                              core::MonotonicTimeMs now_ms) noexcept override;
  [[nodiscard]] core::ProbeResult step_probe(core::II2cBus& bus,
                                             core::MonotonicTimeMs now_ms) noexcept override;
  [[nodiscard]] core::ISensorDriver* create(core::II2cBus& bus) noexcept override;
  void reset() noexcept override;

 private:
  sgp4x::Probe probe_{};
  Sgp4xDriver driver_{};
};

}  // namespace enenra::sensors
