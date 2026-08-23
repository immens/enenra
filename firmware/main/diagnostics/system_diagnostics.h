#pragma once

/// @file
/// @brief Target-only, allocation-free MCU platform and resource diagnostics.

#include <cstdint>

namespace enenra::diagnostics {

/// Logs the reset/platform profile and an initial resource snapshot.
void log_system_startup() noexcept;

/// Samples bounded system-resource and station-loop evidence for a development build.
///
/// The object is statically owned by the station composition root and is called only from the
/// ESP-IDF main task. Cycle elapsed values are wall time, including bounded peripheral waits and
/// diagnostics; their window share is deliberately not presented as whole-device CPU utilization.
class SystemDiagnostics final {
 public:
  /// Records one complete station scheduler pass and emits a rate-limited snapshot when due.
  ///
  /// @param cycle_id Current non-zero station cycle correlation value.
  /// @param scheduled_deadline_ms Monotonic scheduler deadline that woke this pass, in
  /// milliseconds.
  /// @param cycle_started_us Monotonic wall time immediately after the scheduler wait, in
  /// microseconds.
  /// @param cycle_finished_us Monotonic wall time after the complete station pass, in microseconds.
  void observe_cycle(std::uint64_t cycle_id, std::uint64_t scheduled_deadline_ms,
                     std::uint64_t cycle_started_us, std::uint64_t cycle_finished_us) noexcept;

 private:
  static constexpr std::uint64_t kSnapshotIntervalUs = 30'000'000U;

  std::uint64_t window_started_us_{};
  std::uint64_t accumulated_cycle_elapsed_us_{};
  std::uint64_t maximum_cycle_elapsed_us_{};
  std::uint64_t maximum_scheduler_late_ms_{};
  std::uint32_t cycle_count_{};
};

}  // namespace enenra::diagnostics
