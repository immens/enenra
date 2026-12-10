#pragma once

/// @file
/// @brief Fixed-capacity firmware, platform, reset, and resource diagnostic contracts.

#include <cstddef>
#include <cstdint>
#include <string_view>

#include "enenra/core/bounded_text.h"

namespace enenra::core {

inline constexpr std::size_t kDiagnosticIdentityTextCapacity = 32U;
inline constexpr std::size_t kDiagnosticSha256TextCapacity = 64U;
inline constexpr std::size_t kDiagnosticBoardTextCapacity = 64U;
inline constexpr std::size_t kDiagnosticBuildDateTextCapacity = 15U;
inline constexpr std::size_t kDiagnosticBuildTimeTextCapacity = 15U;

using DiagnosticIdentityText = BoundedText<kDiagnosticIdentityTextCapacity>;
using DiagnosticSha256Text = BoundedText<kDiagnosticSha256TextCapacity>;
using DiagnosticBoardText = BoundedText<kDiagnosticBoardTextCapacity>;
using DiagnosticBuildDateText = BoundedText<kDiagnosticBuildDateTextCapacity>;
using DiagnosticBuildTimeText = BoundedText<kDiagnosticBuildTimeTextCapacity>;

enum class PlatformResetReason : std::uint8_t {
  unknown,
  power_on,
  external_pin,
  software,
  panic,
  interrupt_watchdog,
  task_watchdog,
  other_watchdog,
  deep_sleep,
  brownout,
  sdio,
  usb,
  jtag,
  efuse,
  power_glitch,
  cpu_lockup,
};

struct FirmwareBuildIdentity {
  DiagnosticIdentityText project{};
  DiagnosticIdentityText version{};
  DiagnosticBuildDateText compiled_date{};
  DiagnosticBuildTimeText compiled_time{};
  DiagnosticIdentityText idf_version{};
  DiagnosticSha256Text app_elf_sha256{};
  DiagnosticBoardText board_profile{};
};

struct PlatformIdentity {
  std::uint8_t core_count{};
  std::uint16_t silicon_revision{};
  std::uint16_t configured_cpu_mhz{};
};

/// Current and lifetime-low free capacity for one heap capability pool, in bytes.
struct MemoryPoolSnapshot {
  std::uint32_t total_bytes{};
  std::uint32_t free_bytes{};
  std::uint32_t minimum_free_bytes{};
  std::uint32_t largest_free_block_bytes{};
  std::uint16_t used_percent_hundredths{};
  std::uint16_t peak_used_percent_hundredths{};
};

/// Stack high-water data for the task that captured the snapshot, in bytes.
struct TaskStackSnapshot {
  std::uint32_t total_bytes{};
  std::uint32_t minimum_free_bytes{};
  std::uint16_t peak_used_percent_hundredths{};
  friend constexpr bool operator==(const TaskStackSnapshot&,
                                   const TaskStackSnapshot&) noexcept = default;
};

/// Exact compile-time feature facts for the running image.
struct BuildFeatureSnapshot {
  std::uint16_t sensor_driver_capacity{};
  bool sensor_station{};
  bool network{};
  bool trend_history{};
  bool web_status{};
  bool mqtt_telemetry{};
  bool rgb_output{};
  bool protected_storage{};
};

/// One task's execution evidence, not CPU utilization. affinity_core=-1 means unpinned; otherwise
/// it is the allowed core ID. observed_core is where this capture ran. Priority is effective at
/// capture, so temporary kernel priority inheritance may differ from the configured base priority.
struct TaskExecutionSnapshot {
  std::int8_t affinity_core{-1};
  std::uint8_t observed_core{};
  std::uint8_t priority{};
  friend constexpr bool operator==(const TaskExecutionSnapshot&,
                                   const TaskExecutionSnapshot&) noexcept = default;
};

struct PlatformResourceSnapshot {
  MemoryPoolSnapshot internal_heap{};
  MemoryPoolSnapshot psram{};
  TaskStackSnapshot current_task_stack{};
  TaskExecutionSnapshot current_task_execution{};
};

/// Completed bounded observation window for the serialized station scheduler.
struct StationLoopDiagnosticsSnapshot {
  bool available{};
  bool station_task_stack_available{};
  std::uint32_t cycle_count{};
  std::uint64_t window_duration_ms{};
  std::uint64_t cycle_wall_total_us{};
  std::uint64_t cycle_wall_max_us{};
  std::uint64_t scheduler_late_max_ms{};
  std::uint16_t cycle_wall_share_percent_hundredths{};
  TaskStackSnapshot station_task_stack{};
  TaskExecutionSnapshot task_execution{};
  friend constexpr bool operator==(const StationLoopDiagnosticsSnapshot&,
                                   const StationLoopDiagnosticsSnapshot&) noexcept = default;
};

struct StationLoopObservation {
  std::uint64_t scheduled_deadline_ms{};
  std::uint64_t cycle_started_us{};
  std::uint64_t cycle_finished_us{};
};

/// Resource and placement evidence for one project-owned recurring task.
struct RecurringTaskDiagnosticsSnapshot {
  bool available{};
  TaskStackSnapshot task_stack{};
  TaskExecutionSnapshot task_execution{};
  friend constexpr bool operator==(const RecurringTaskDiagnosticsSnapshot&,
                                   const RecurringTaskDiagnosticsSnapshot&) noexcept = default;
};

/// Accumulates station-loop latency evidence without sampling platform resources or creating work.
class StationLoopDiagnostics final {
 public:
  /// Records one completed serialized station pass. Returns true when the next 30-second window
  /// closes.
  [[nodiscard]] bool observe(const StationLoopObservation& observation) noexcept;
  [[nodiscard]] const StationLoopDiagnosticsSnapshot& snapshot() const noexcept {
    return snapshot_;
  }

 private:
  static constexpr std::uint64_t kWindowDurationUs = 30'000'000U;

  StationLoopDiagnosticsSnapshot snapshot_{};
  std::uint64_t window_started_us_{};
  std::uint64_t cycle_wall_total_us_{};
  std::uint64_t cycle_wall_max_us_{};
  std::uint64_t scheduler_late_max_ms_{};
  std::uint32_t cycle_count_{};
  bool window_active_{};
};

/// One request-time snapshot. It is neither persisted nor periodically sampled by ordinary builds.
struct PlatformDiagnosticsSnapshot {
  FirmwareBuildIdentity build{};
  PlatformIdentity platform{};
  PlatformResetReason reset_reason{PlatformResetReason::unknown};
  std::uint32_t reset_code{};
  std::uint64_t uptime_ms{};
  PlatformResourceSnapshot resources{};
  StationLoopDiagnosticsSnapshot station_loop{};
  RecurringTaskDiagnosticsSnapshot weather_worker{};
  RecurringTaskDiagnosticsSnapshot mqtt_worker{};
  RecurringTaskDiagnosticsSnapshot gui_task{};
  BuildFeatureSnapshot features{};
};

/// Returns rounded used capacity in hundredths of one percent, saturated to 100.00%.
[[nodiscard]] constexpr std::uint16_t used_percent_hundredths(
    const std::uint32_t total_bytes, const std::uint32_t free_bytes) noexcept {
  if (total_bytes == 0U) {
    return 0U;
  }
  const std::uint32_t bounded_free = free_bytes < total_bytes ? free_bytes : total_bytes;
  const std::uint64_t used = total_bytes - bounded_free;
  return static_cast<std::uint16_t>((used * 10'000U + total_bytes / 2U) / total_bytes);
}

[[nodiscard]] std::string_view to_string(PlatformResetReason reason) noexcept;

}  // namespace enenra::core
