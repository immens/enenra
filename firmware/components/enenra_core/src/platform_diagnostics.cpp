#include "enenra/core/platform_diagnostics.h"

#include <algorithm>
#include <limits>

namespace enenra::core {

std::string_view to_string(const PlatformResetReason reason) noexcept {
  switch (reason) {
    case PlatformResetReason::unknown:
      return "unknown";
    case PlatformResetReason::power_on:
      return "power_on";
    case PlatformResetReason::external_pin:
      return "external_pin";
    case PlatformResetReason::software:
      return "software";
    case PlatformResetReason::panic:
      return "panic";
    case PlatformResetReason::interrupt_watchdog:
      return "interrupt_watchdog";
    case PlatformResetReason::task_watchdog:
      return "task_watchdog";
    case PlatformResetReason::other_watchdog:
      return "other_watchdog";
    case PlatformResetReason::deep_sleep:
      return "deep_sleep";
    case PlatformResetReason::brownout:
      return "brownout";
    case PlatformResetReason::sdio:
      return "sdio";
    case PlatformResetReason::usb:
      return "usb";
    case PlatformResetReason::jtag:
      return "jtag";
    case PlatformResetReason::efuse:
      return "efuse";
    case PlatformResetReason::power_glitch:
      return "power_glitch";
    case PlatformResetReason::cpu_lockup:
      return "cpu_lockup";
  }
  return "unknown";
}

bool StationLoopDiagnostics::observe(const StationLoopObservation& observation) noexcept {
  const std::uint64_t scheduled_deadline_ms = observation.scheduled_deadline_ms;
  const std::uint64_t cycle_started_us = observation.cycle_started_us;
  const std::uint64_t cycle_finished_us = observation.cycle_finished_us;
  if (cycle_finished_us < cycle_started_us) {
    return false;
  }
  if (!window_active_) {
    window_started_us_ = cycle_started_us;
    window_active_ = true;
  }

  const std::uint64_t elapsed_us = cycle_finished_us - cycle_started_us;
  cycle_wall_total_us_ =
      elapsed_us <= std::numeric_limits<std::uint64_t>::max() - cycle_wall_total_us_
          ? cycle_wall_total_us_ + elapsed_us
          : std::numeric_limits<std::uint64_t>::max();
  cycle_wall_max_us_ = std::max(cycle_wall_max_us_, elapsed_us);
  if (cycle_count_ != std::numeric_limits<std::uint32_t>::max()) {
    ++cycle_count_;
  }

  const std::uint64_t cycle_started_ms = cycle_started_us / 1'000U;
  if (scheduled_deadline_ms != std::numeric_limits<std::uint64_t>::max() &&
      cycle_started_ms > scheduled_deadline_ms) {
    scheduler_late_max_ms_ =
        std::max(scheduler_late_max_ms_, cycle_started_ms - scheduled_deadline_ms);
  }

  const std::uint64_t window_elapsed_us = cycle_finished_us - window_started_us_;
  if (window_elapsed_us < kWindowDurationUs) {
    return false;
  }
  const std::uint64_t bounded_wall_us =
      cycle_wall_total_us_ < window_elapsed_us ? cycle_wall_total_us_ : window_elapsed_us;
  snapshot_ = {
      .available = true,
      .cycle_count = cycle_count_,
      .window_duration_ms = window_elapsed_us / 1'000U,
      .cycle_wall_total_us = cycle_wall_total_us_,
      .cycle_wall_max_us = cycle_wall_max_us_,
      .scheduler_late_max_ms = scheduler_late_max_ms_,
      .cycle_wall_share_percent_hundredths = static_cast<std::uint16_t>(
          (bounded_wall_us * 10'000U + window_elapsed_us / 2U) / window_elapsed_us),
  };

  window_started_us_ = cycle_finished_us;
  cycle_wall_total_us_ = 0U;
  cycle_wall_max_us_ = 0U;
  scheduler_late_max_ms_ = 0U;
  cycle_count_ = 0U;
  return true;
}

}  // namespace enenra::core
