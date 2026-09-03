#pragma once

/// @file
/// @brief Bounded SCD command sequencing shared by the two CO2 driver implementations.

#include "enenra/core/sensor_driver.h"

namespace enenra::sensors {

/// Driver-owned wire policy. Zero stop/persist/reset means that command is not applicable.
struct ScdCalibrationProfile {
  std::uint16_t get_asc;
  std::uint16_t set_asc;
  std::uint16_t frc;
  std::uint16_t stop;
  std::uint16_t start;
  std::uint16_t persist;
  std::uint16_t reset;
  std::uint16_t command_delay_ms;
  std::uint16_t minimum_reference_ppm;
  std::uint16_t maximum_reference_ppm;
  core::MonotonicTimeMs preparation_ms;
  core::AutomaticCalibrationSchedule reference_schedule{
      core::AutomaticCalibrationSchedule::unavailable};
  /// Upper bound of a transport call on the accepted endpoint; dispatch is timestamped before I/O.
  core::MonotonicTimeMs transaction_budget_ms{};
};

/// MAINT-012: no allocation, sleeping, automatic retries, or project-owned persistence.
/// The driver serializes calls on its task and aborts on acquisition/recovery/shutdown failure.
/// During FRC preparation ordinary acquisition continues; during command execution it is excluded.
class ScdCalibration final {
 public:
  /// The driver-owned immutable profile must outlive this sequencer.
  explicit ScdCalibration(const ScdCalibrationProfile& profile) noexcept : profile_(profile) {}
  void reset() noexcept;
  void seed_asc(bool enabled, core::MonotonicTimeMs checked_ms) noexcept;
  void invalidate_asc() noexcept;
  /// Only use while the manufacturer's getter is legal; never stops acquisition by itself.
  void read_asc(core::MonotonicTimeMs now_ms) noexcept;
  [[nodiscard]] core::OperationStatus begin(core::MaintenanceOperation operation,
                                            core::MaintenanceParameters parameters,
                                            core::MonotonicTimeMs now_ms) noexcept;
  /// Returns true once command execution releases acquisition; check diagnostic result separately.
  [[nodiscard]] bool service(core::II2cBus& bus, std::uint8_t address,
                             core::MonotonicTimeMs now_ms) noexcept;
  void abort(core::OperationError error, core::MonotonicTimeMs now_ms) noexcept;
  void sample_accepted(core::MonotonicTimeMs now_ms) noexcept;
  [[nodiscard]] bool active() const noexcept;
  [[nodiscard]] bool ready_for_request() const noexcept {
    return !active() && !needs_fresh_sample_;
  }
  [[nodiscard]] bool blocks_acquisition() const noexcept;
  [[nodiscard]] core::MonotonicTimeMs next_action_ms() const noexcept { return next_ms_; }
  [[nodiscard]] core::MaintenanceDiagnostic diagnostic() const noexcept { return diagnostic_; }
  [[nodiscard]] core::AutomaticCalibrationDiagnostic asc() const noexcept {
    auto result = asc_;
    result.minimum_reference_ppm = profile_.minimum_reference_ppm;
    result.maximum_reference_ppm = profile_.maximum_reference_ppm;
    result.preparation_ms = profile_.preparation_ms;
    result.reference_schedule = profile_.reference_schedule;
    return result;
  }

 private:
  enum class Phase : std::uint8_t {
    idle,
    prepare,
    dispatch,
    stopped,
    read_asc,
    asc_response,
    mutation,
    mutation_response,
    frc_response,
    persist_wait,
    verify_asc,
    restart,
    await_sample
  };
  [[nodiscard]] static core::OperationError read_word(core::II2cBus& bus, std::uint8_t address,
                                                      std::uint16_t& value) noexcept;
  void fail(core::OperationError error, core::MonotonicTimeMs now_ms) noexcept;
  const ScdCalibrationProfile& profile_;
  core::MaintenanceDiagnostic diagnostic_{};
  core::AutomaticCalibrationDiagnostic asc_{};
  core::MaintenanceParameters parameters_{};
  core::MonotonicTimeMs next_ms_{};
  Phase phase_{Phase::idle};
  bool read_only_{};
  bool stopped_{};
  bool verifying_{};
  bool needs_fresh_sample_{};
};

static_assert(sizeof(ScdCalibration) <= 160U);

}  // namespace enenra::sensors
