#include "diagnostics/system_diagnostics.h"

#if defined(ENENRA_SYSTEM_DIAGNOSTICS_ENABLED)

#include <algorithm>
#include <cinttypes>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <string_view>

#include "diagnostics/cycle_log_format.h"
#include "esp_chip_info.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_system.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "sdkconfig.h"

namespace enenra::diagnostics {
namespace {

constexpr char kSystemLogTag[] = "system";
constexpr char kPhaseStartup[] = "startup";
constexpr char kPhaseSystem[] = "system";

[[nodiscard]] constexpr std::uint32_t used_percent_hundredths(const std::uint64_t total,
                                                              const std::uint64_t free) noexcept {
  if (total == 0U) {
    return 0U;
  }
  const std::uint64_t used = free < total ? total - free : 0U;
  return static_cast<std::uint32_t>((used * 10'000U + total / 2U) / total);
}

[[nodiscard]] constexpr std::uint32_t share_percent_hundredths(const std::uint64_t part,
                                                               const std::uint64_t whole) noexcept {
  if (whole == 0U) {
    return 0U;
  }
  return static_cast<std::uint32_t>((part * 10'000U + whole / 2U) / whole);
}

[[nodiscard]] constexpr std::string_view reset_reason_name(
    const esp_reset_reason_t reason) noexcept {
  switch (reason) {
    case ESP_RST_POWERON:
      return "power_on";
    case ESP_RST_EXT:
      return "external_pin";
    case ESP_RST_SW:
      return "software";
    case ESP_RST_PANIC:
      return "panic";
    case ESP_RST_INT_WDT:
      return "interrupt_watchdog";
    case ESP_RST_TASK_WDT:
      return "task_watchdog";
    case ESP_RST_WDT:
      return "other_watchdog";
    case ESP_RST_DEEPSLEEP:
      return "deep_sleep";
    case ESP_RST_BROWNOUT:
      return "brownout";
    case ESP_RST_SDIO:
      return "sdio";
    case ESP_RST_USB:
      return "usb";
    case ESP_RST_JTAG:
      return "jtag";
    case ESP_RST_EFUSE:
      return "efuse";
    case ESP_RST_PWR_GLITCH:
      return "power_glitch";
    case ESP_RST_CPU_LOCKUP:
      return "cpu_lockup";
    case ESP_RST_UNKNOWN:
    default:
      return "unknown";
  }
}

void log_resource_snapshot(const std::uint64_t cycle_id, const char* const phase,
                           const std::uint64_t uptime_ms) noexcept {
  multi_heap_info_t internal_heap{};
  multi_heap_info_t psram_heap{};
  heap_caps_get_info(&internal_heap, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
  heap_caps_get_info(&psram_heap, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
  const UBaseType_t station_stack_min_free_bytes = uxTaskGetStackHighWaterMark(nullptr);
  const std::size_t internal_total_bytes =
      heap_caps_get_total_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
  const std::size_t psram_total_bytes =
      heap_caps_get_total_size(MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
  const std::uint32_t internal_used_pct =
      used_percent_hundredths(internal_total_bytes, internal_heap.total_free_bytes);
  const std::uint32_t internal_peak_used_pct =
      used_percent_hundredths(internal_total_bytes, internal_heap.minimum_free_bytes);
  const std::uint32_t psram_used_pct =
      used_percent_hundredths(psram_total_bytes, psram_heap.total_free_bytes);
  const std::uint32_t psram_peak_used_pct =
      used_percent_hundredths(psram_total_bytes, psram_heap.minimum_free_bytes);
  const std::uint32_t station_stack_peak_used_pct =
      used_percent_hundredths(CONFIG_ESP_MAIN_TASK_STACK_SIZE, station_stack_min_free_bytes);

  ESP_LOGD(kSystemLogTag,
           ENENRA_CYCLE_LOG_PREFIX
           "event=system.resources uptime_ms=%" PRIu64
           " internal_total_bytes=%zu internal_free_bytes=%zu internal_used_pct=%" PRIu32
           ".%02" PRIu32 " internal_min_free_bytes=%zu internal_peak_used_pct=%" PRIu32
           ".%02" PRIu32
           " internal_largest_block_bytes=%zu psram_total_bytes=%zu psram_free_bytes=%zu"
           " psram_used_pct=%" PRIu32 ".%02" PRIu32
           " psram_min_free_bytes=%zu psram_peak_used_pct=%" PRIu32 ".%02" PRIu32
           " psram_largest_block_bytes=%zu station_stack_total_bytes=%u"
           " station_stack_min_free_bytes=%u station_stack_peak_used_pct=%" PRIu32 ".%02" PRIu32,
           cycle_id, phase, uptime_ms, internal_total_bytes, internal_heap.total_free_bytes,
           internal_used_pct / 100U, internal_used_pct % 100U, internal_heap.minimum_free_bytes,
           internal_peak_used_pct / 100U, internal_peak_used_pct % 100U,
           internal_heap.largest_free_block, psram_total_bytes, psram_heap.total_free_bytes,
           psram_used_pct / 100U, psram_used_pct % 100U, psram_heap.minimum_free_bytes,
           psram_peak_used_pct / 100U, psram_peak_used_pct % 100U, psram_heap.largest_free_block,
           static_cast<unsigned>(CONFIG_ESP_MAIN_TASK_STACK_SIZE),
           static_cast<unsigned>(station_stack_min_free_bytes), station_stack_peak_used_pct / 100U,
           station_stack_peak_used_pct % 100U);
}

}  // namespace

void log_system_startup() noexcept {
  esp_chip_info_t chip{};
  esp_chip_info(&chip);
  const esp_reset_reason_t reason = esp_reset_reason();
  const std::string_view reason_name = reset_reason_name(reason);

  ESP_LOGD(kSystemLogTag,
           ENENRA_CYCLE_LOG_PREFIX
           "event=system.platform target=esp32s3 cores=%u revision=%u configured_cpu_mhz=%u"
           " reset_reason=%.*s reset_code=%u internal_total_bytes=%zu psram_total_bytes=%zu"
           " cpu_load_monitoring=disabled",
           std::uint64_t{0}, kPhaseStartup, static_cast<unsigned>(chip.cores),
           static_cast<unsigned>(chip.revision),
           static_cast<unsigned>(CONFIG_ESP_DEFAULT_CPU_FREQ_MHZ),
           static_cast<int>(reason_name.size()), reason_name.data(), static_cast<unsigned>(reason),
           heap_caps_get_total_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT),
           heap_caps_get_total_size(MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
  log_resource_snapshot(0U, kPhaseStartup, 0U);
}

void SystemDiagnostics::observe_cycle(const std::uint64_t cycle_id,
                                      const std::uint64_t scheduled_deadline_ms,
                                      const std::uint64_t cycle_started_us,
                                      const std::uint64_t cycle_finished_us) noexcept {
  if (cycle_finished_us < cycle_started_us) {
    return;
  }

  const std::uint64_t elapsed_us = cycle_finished_us - cycle_started_us;
  accumulated_cycle_elapsed_us_ += elapsed_us;
  maximum_cycle_elapsed_us_ = std::max(maximum_cycle_elapsed_us_, elapsed_us);
  if (cycle_count_ != std::numeric_limits<std::uint32_t>::max()) {
    ++cycle_count_;
  }

  const std::uint64_t cycle_started_ms = cycle_started_us / 1'000U;
  if (scheduled_deadline_ms != std::numeric_limits<std::uint64_t>::max() &&
      cycle_started_ms > scheduled_deadline_ms) {
    maximum_scheduler_late_ms_ =
        std::max(maximum_scheduler_late_ms_, cycle_started_ms - scheduled_deadline_ms);
  }

  if (window_started_us_ == 0U) {
    window_started_us_ = cycle_started_us;
    return;
  }
  const std::uint64_t window_elapsed_us = cycle_finished_us - window_started_us_;
  if (window_elapsed_us < kSnapshotIntervalUs) {
    return;
  }

  log_resource_snapshot(cycle_id, kPhaseSystem, cycle_finished_us / 1'000U);
  const std::uint32_t wall_share_pct =
      share_percent_hundredths(accumulated_cycle_elapsed_us_, window_elapsed_us);
  ESP_LOGD(kSystemLogTag,
           ENENRA_CYCLE_LOG_PREFIX
           "event=system.scheduler window_ms=%" PRIu64 " cycles=%" PRIu32
           " station_cycle_wall_total_us=%" PRIu64 " station_cycle_wall_max_us=%" PRIu64
           " station_cycle_wall_share_pct=%" PRIu32 ".%02" PRIu32 " scheduler_late_max_ms=%" PRIu64,
           cycle_id, kPhaseSystem, window_elapsed_us / 1'000U, cycle_count_,
           accumulated_cycle_elapsed_us_, maximum_cycle_elapsed_us_, wall_share_pct / 100U,
           wall_share_pct % 100U, maximum_scheduler_late_ms_);

  window_started_us_ = cycle_finished_us;
  accumulated_cycle_elapsed_us_ = 0U;
  maximum_cycle_elapsed_us_ = 0U;
  maximum_scheduler_late_ms_ = 0U;
  cycle_count_ = 0U;
}

}  // namespace enenra::diagnostics

#endif
