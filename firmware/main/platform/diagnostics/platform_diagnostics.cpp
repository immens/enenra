#include "enenra/platform/platform_diagnostics.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <string_view>

#include "enenra/core/profile_capacity.h"
#include "enenra_build_timestamp.h"
#include "esp_app_desc.h"
#include "esp_chip_info.h"
#include "esp_heap_caps.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "sdkconfig.h"

namespace enenra::platform {
namespace {

static_assert(core::kSensorDriverCapacity <= std::numeric_limits<std::uint16_t>::max());

[[nodiscard]] constexpr core::PlatformResetReason map_reset_reason(
    const esp_reset_reason_t reason) noexcept {
  switch (reason) {
    case ESP_RST_POWERON:
      return core::PlatformResetReason::power_on;
    case ESP_RST_EXT:
      return core::PlatformResetReason::external_pin;
    case ESP_RST_SW:
      return core::PlatformResetReason::software;
    case ESP_RST_PANIC:
      return core::PlatformResetReason::panic;
    case ESP_RST_INT_WDT:
      return core::PlatformResetReason::interrupt_watchdog;
    case ESP_RST_TASK_WDT:
      return core::PlatformResetReason::task_watchdog;
    case ESP_RST_WDT:
      return core::PlatformResetReason::other_watchdog;
    case ESP_RST_DEEPSLEEP:
      return core::PlatformResetReason::deep_sleep;
    case ESP_RST_BROWNOUT:
      return core::PlatformResetReason::brownout;
    case ESP_RST_SDIO:
      return core::PlatformResetReason::sdio;
    case ESP_RST_USB:
      return core::PlatformResetReason::usb;
    case ESP_RST_JTAG:
      return core::PlatformResetReason::jtag;
    case ESP_RST_EFUSE:
      return core::PlatformResetReason::efuse;
    case ESP_RST_PWR_GLITCH:
      return core::PlatformResetReason::power_glitch;
    case ESP_RST_CPU_LOCKUP:
      return core::PlatformResetReason::cpu_lockup;
    case ESP_RST_UNKNOWN:
    default:
      return core::PlatformResetReason::unknown;
  }
}

[[nodiscard]] constexpr std::uint32_t bounded_u32(const std::size_t value) noexcept {
  return value <= std::numeric_limits<std::uint32_t>::max()
             ? static_cast<std::uint32_t>(value)
             : std::numeric_limits<std::uint32_t>::max();
}

[[nodiscard]] core::MemoryPoolSnapshot capture_heap(const std::uint32_t capabilities) noexcept {
  multi_heap_info_t info{};
  heap_caps_get_info(&info, capabilities);
  core::MemoryPoolSnapshot result{
      .total_bytes = bounded_u32(heap_caps_get_total_size(capabilities)),
      .free_bytes = bounded_u32(info.total_free_bytes),
      .minimum_free_bytes = bounded_u32(info.minimum_free_bytes),
      .largest_free_block_bytes = bounded_u32(info.largest_free_block),
  };
  result.used_percent_hundredths =
      core::used_percent_hundredths(result.total_bytes, result.free_bytes);
  result.peak_used_percent_hundredths =
      core::used_percent_hundredths(result.total_bytes, result.minimum_free_bytes);
  return result;
}

[[nodiscard]] bool encode_sha256(const std::span<const std::uint8_t, 32U> source,
                                 core::DiagnosticSha256Text& output) noexcept {
  constexpr std::array<char, 16U> hexadecimal{'0', '1', '2', '3', '4', '5', '6', '7',
                                              '8', '9', 'a', 'b', 'c', 'd', 'e', 'f'};
  std::array<char, core::kDiagnosticSha256TextCapacity> encoded{};
  for (std::size_t index = 0U; index < source.size(); ++index) {
    encoded[index * 2U] = hexadecimal[source[index] >> 4U];
    encoded[(index * 2U) + 1U] = hexadecimal[source[index] & 0x0FU];
  }
  return output.assign(std::string_view{encoded.data(), encoded.size()});
}

}  // namespace

core::TaskExecutionSnapshot capture_current_task_execution() noexcept {
  static_assert(configMAX_PRIORITIES <= std::numeric_limits<std::uint8_t>::max());
  const BaseType_t affinity = xTaskGetCoreID(nullptr);
  return {.affinity_core =
              affinity == tskNO_AFFINITY ? std::int8_t{-1} : static_cast<std::int8_t>(affinity),
          .observed_core = static_cast<std::uint8_t>(xPortGetCoreID()),
          .priority = static_cast<std::uint8_t>(uxTaskPriorityGet(nullptr))};
}

bool capture_current_task_stack(const std::uint32_t current_task_stack_total_bytes,
                                core::TaskStackSnapshot& output) noexcept {
  output.total_bytes = current_task_stack_total_bytes;
  output.minimum_free_bytes = bounded_u32(uxTaskGetStackHighWaterMark(nullptr));
  output.peak_used_percent_hundredths =
      core::used_percent_hundredths(output.total_bytes, output.minimum_free_bytes);
  return true;
}

bool capture_platform_resources(const std::uint32_t current_task_stack_total_bytes,
                                core::PlatformResourceSnapshot& output) noexcept {
  output.internal_heap = capture_heap(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
  output.psram = capture_heap(MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
  output.current_task_execution = capture_current_task_execution();
  return capture_current_task_stack(current_task_stack_total_bytes, output.current_task_stack);
}

bool capture_platform_diagnostics(const std::uint32_t current_task_stack_total_bytes,
                                  core::PlatformDiagnosticsSnapshot& output) noexcept {
  const esp_app_desc_t* const application = esp_app_get_description();
  if (application == nullptr) {
    return false;
  }

  esp_chip_info_t chip{};
  esp_chip_info(&chip);
  const esp_reset_reason_t reset = esp_reset_reason();
  output = {};
  if (!output.build.project.assign(application->project_name) ||
      !output.build.version.assign(application->version) ||
      !output.build.compiled_date.assign(build_identity::kDateUtc) ||
      !output.build.compiled_time.assign(build_identity::kTimeUtc) ||
      !output.build.idf_version.assign(application->idf_ver) ||
      !output.build.board_profile.assign(CONFIG_ENENRA_BOARD_PROFILE_NAME) ||
      !encode_sha256(application->app_elf_sha256, output.build.app_elf_sha256)) {
    return false;
  }
  output.platform.core_count = chip.cores;
  output.platform.silicon_revision = chip.revision;
  output.platform.configured_cpu_mhz = CONFIG_ESP_DEFAULT_CPU_FREQ_MHZ;
  output.reset_reason = map_reset_reason(reset);
  output.reset_code = static_cast<std::uint32_t>(reset);
  output.uptime_ms = static_cast<std::uint64_t>(esp_timer_get_time()) / 1'000U;
  output.features.sensor_driver_capacity = static_cast<std::uint16_t>(core::kSensorDriverCapacity);
  output.features.sensor_station = true;
  output.features.network = true;
  output.features.trend_history = true;
  output.features.web_status = true;
  output.features.mqtt_telemetry = true;
  output.features.rgb_output = true;
#if CONFIG_ENENRA_OUTPUT_SSD1306
  output.features.ssd1306_output = true;
#endif
#if CONFIG_ENENRA_STORAGE_HMAC_PROTECTION
  output.features.protected_storage = true;
#endif
  return capture_platform_resources(current_task_stack_total_bytes, output.resources);
}

}  // namespace enenra::platform
