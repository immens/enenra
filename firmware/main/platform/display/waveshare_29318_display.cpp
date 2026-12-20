#include "platform/display/waveshare_29318_display.h"

#include <algorithm>
#include <array>
#include <cinttypes>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <string_view>

#include "driver/gpio.h"
#include "driver/sdspi_host.h"
#include "driver/spi_master.h"
#include "enenra/presentation/display_main_projector.h"
#include "esp_attr.h"
#include "esp_err.h"
#include "esp_heap_caps.h"
#include "esp_lcd_io_i2c.h"
#include "esp_lcd_io_spi.h"
#include "esp_lcd_st7796.h"
#include "esp_lcd_touch_ft6336u.h"
#include "esp_log.h"
#include "esp_lvgl_port.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "sdmmc_cmd.h"

namespace enenra::station {
namespace {

constexpr char kLogTag[] = "display";
constexpr spi_host_device_t kSpiHost = SPI2_HOST;
constexpr gpio_num_t kMiso = GPIO_NUM_42;
constexpr gpio_num_t kMosi = GPIO_NUM_2;
constexpr gpio_num_t kSclk = GPIO_NUM_1;
constexpr gpio_num_t kSdCs = GPIO_NUM_38;
constexpr gpio_num_t kLcdCs = GPIO_NUM_39;
constexpr gpio_num_t kLcdDc = GPIO_NUM_41;
constexpr gpio_num_t kLcdReset = GPIO_NUM_40;
constexpr std::array<std::uint16_t, 4> kBacklightLevels{100, 300, 600, 1000};

constexpr gpio_num_t kTouchInterrupt = GPIO_NUM_17;
constexpr gpio_num_t kTouchReset = GPIO_NUM_16;
constexpr std::uint16_t kWidth = 320;
constexpr std::uint16_t kHeight = 480;
constexpr std::uint16_t kDrawBufferRows = 20;
constexpr int kLcdSpiMode = 3;
constexpr std::uint32_t kPixelClockHz = 40'000'000;
constexpr std::uint32_t kGuiTaskStackBytes = 7'680;
constexpr std::uint32_t kStartupStackBytes = 6'144;
constexpr TickType_t kStartupWaitTicks = pdMS_TO_TICKS(1'200);
constexpr std::int8_t kGuiTaskCore = 1;
constexpr std::uint32_t kGuiTickMs = 5U;
constexpr std::uint32_t kViewPollMs = 100;
constexpr core::MonotonicTimeMs kMinimumProjectionIntervalMs = 500U;
constexpr std::size_t kDrawBufferPixels = kWidth * kDrawBufferRows;
constexpr std::size_t kSpiTransferBytes = kDrawBufferPixels * sizeof(std::uint16_t);

constexpr std::uint8_t kCommandSetEnableOne[] = {0xC3};
constexpr std::uint8_t kCommandSetEnableTwo[] = {0x96};
constexpr std::uint8_t kDisplayInversionControl[] = {0x01};
constexpr std::uint8_t kDisplayFunctionControl[] = {0x80, 0x22, 0x3B};
constexpr std::uint8_t kDisplayOutputAdjustment[] = {0x40, 0x8A, 0x00, 0x00,
                                                     0x29, 0x19, 0xA5, 0x33};
constexpr std::uint8_t kPowerControlTwo[] = {0x06};
constexpr std::uint8_t kPowerControlThree[] = {0xA7};
constexpr std::uint8_t kVcomControl[] = {0x18};
constexpr std::uint8_t kPositiveGamma[] = {0xF0, 0x09, 0x0B, 0x06, 0x04, 0x15, 0x2F,
                                           0x54, 0x42, 0x3C, 0x17, 0x14, 0x18, 0x1B};
constexpr std::uint8_t kNegativeGamma[] = {0xE0, 0x09, 0x0B, 0x06, 0x04, 0x03, 0x2B,
                                           0x43, 0x42, 0x3B, 0x16, 0x14, 0x17, 0x1B};
constexpr std::uint8_t kCommandSetDisableOne[] = {0x3C};
constexpr std::uint8_t kCommandSetDisableTwo[] = {0x69};

constexpr st7796_lcd_init_cmd_t kWavesharePanelInitCommands[] = {
    {0xF0, kCommandSetEnableOne, sizeof(kCommandSetEnableOne), 0},
    {0xF0, kCommandSetEnableTwo, sizeof(kCommandSetEnableTwo), 0},
    {0xB4, kDisplayInversionControl, sizeof(kDisplayInversionControl), 0},
    {0xB6, kDisplayFunctionControl, sizeof(kDisplayFunctionControl), 0},
    {0xE8, kDisplayOutputAdjustment, sizeof(kDisplayOutputAdjustment), 0},
    {0xC1, kPowerControlTwo, sizeof(kPowerControlTwo), 0},
    {0xC2, kPowerControlThree, sizeof(kPowerControlThree), 0},
    {0xC5, kVcomControl, sizeof(kVcomControl), 0},
    {0xE0, kPositiveGamma, sizeof(kPositiveGamma), 0},
    {0xE1, kNegativeGamma, sizeof(kNegativeGamma), 0},
    {0xF0, kCommandSetDisableOne, sizeof(kCommandSetDisableOne), 0},
    {0xF0, kCommandSetDisableTwo, sizeof(kCommandSetDisableTwo), 0},
    {0x38, nullptr, 0, 0},
};

struct DisplayProjectionStorage {
  presentation::DisplayMainView outgoing{};
  presentation::DisplayMainView incoming{};
  presentation::DisplayMainView last_published{};
  std::uint64_t history_revision{};
  bool has_last_published{};
};

EXT_RAM_BSS_ATTR DisplayProjectionStorage g_display_projection_storage;
struct DisplayDiagnosticsStorage {
  presentation::DisplayDiagnosticsView outgoing{};
  presentation::DisplayDiagnosticsView incoming{};
  alignas(alignof(presentation::DisplayDiagnosticsView))
      std::array<std::uint8_t, sizeof(presentation::DisplayDiagnosticsView)> queue{};
};
EXT_RAM_BSS_ATTR DisplayDiagnosticsStorage g_display_diagnostics_storage;
static_assert(sizeof(presentation::DisplayMainView) <= 2'048U,
              "Primary display view unexpectedly exceeded its bounded copy budget");

// LVGL otherwise spins on a missing DMA completion and starves the watched idle task.
// An empty ESP-LCD command drains queued color transfers without sending any bytes.
void wait_for_pixels(lv_display_t* display) noexcept {
  auto* const io = static_cast<esp_lcd_panel_io_handle_t>(lv_display_get_user_data(display));
  if (esp_lcd_panel_io_tx_param(io, -1, nullptr, 0) != ESP_OK) {
    ESP_LOGE(kLogTag, "event=display.drain_failed");
    // Never return a possibly DMA-owned buffer to LVGL.
    vTaskSuspend(nullptr);
  }
}

[[nodiscard]] bool configure_safe_pins() noexcept {
  static_cast<void>(gpio_set_level(kLcdCs, 1));
  static_cast<void>(gpio_set_level(kSdCs, 1));
  static_cast<void>(gpio_set_level(kLcdReset, 1));
  static_cast<void>(gpio_set_level(kTouchReset, 1));

  gpio_config_t outputs{};
  outputs.pin_bit_mask =
      (1ULL << kLcdCs) | (1ULL << kSdCs) | (1ULL << kLcdReset) | (1ULL << kTouchReset);
  outputs.mode = GPIO_MODE_OUTPUT;
  outputs.pull_up_en = GPIO_PULLUP_DISABLE;
  outputs.pull_down_en = GPIO_PULLDOWN_DISABLE;
  outputs.intr_type = GPIO_INTR_DISABLE;
  return gpio_config(&outputs) == ESP_OK;
}

#ifdef ENENRA_DIAGNOSTIC_LOG_TAGS
void check_card_read(sdmmc_card_t& card, esp_err_t status) noexcept {
  if (esp_log_level_get(kLogTag) < ESP_LOG_DEBUG) {
    return;
  }
  const char* stage = "initialize";
  if (status == ESP_OK) {
    stage = "read";
    alignas(4) static std::array<std::uint8_t, 512> sector{};
    status = card.csd.sector_size == sector.size() ? sdmmc_read_sectors(&card, sector.data(), 0, 1)
                                                   : ESP_ERR_INVALID_SIZE;
  }
  ESP_LOGI(kLogTag, "event=display.micro_sd_read stage=%s status=%s", stage,
           esp_err_to_name(status));
}
#endif

// A card in native SD mode can respond to LCD traffic even with CS high.
esp_err_t prepare_card_for_shared_spi() noexcept {
  esp_err_t status = sdspi_host_init();
  if (status != ESP_OK) {
    return status;
  }
  sdspi_device_config_t config = SDSPI_DEVICE_CONFIG_DEFAULT();
  config.host_id = kSpiHost;
  config.gpio_cs = kSdCs;
  sdspi_dev_handle_t handle{-1};
  status = sdspi_host_init_device(&config, &handle);
  if (status != ESP_OK) {
    return status;
  }
  sdmmc_host_t host = SDSPI_HOST_DEFAULT();
  host.slot = handle;
  sdmmc_card_t card{};
  // The slot may be empty. Only bus setup and cleanup failures block the panel.
  [[maybe_unused]] const esp_err_t card_status = sdmmc_card_init(&host, &card);
#ifdef ENENRA_DIAGNOSTIC_LOG_TAGS
  check_card_read(card, card_status);
#endif
  status = sdspi_host_remove_device(handle);
  if (status != ESP_OK) {
    return status;
  }
  // SDSPI releases CS as an input. Drive it high throughout LCD operation.
  status = gpio_set_level(kSdCs, 1);
  return status == ESP_OK ? gpio_set_direction(kSdCs, GPIO_MODE_OUTPUT) : status;
}

}  // namespace

// ESP-IDF logging macros expand into nested control flow.
// NOLINTNEXTLINE(readability-function-cognitive-complexity)
void Waveshare29318Display::start(const i2c_master_bus_handle_t system_i2c_bus,
                                  const int touch_timeout_ms) noexcept {
  // The panel may be blocked inside the SDK when the station continues. Never
  // cancel it or reuse the stack, SPI handles or buffers underneath it.
  static StaticTask_t task{};
  static std::array<StackType_t, kStartupStackBytes> stack{};
  struct Arguments {
    Waveshare29318Display* display;
    i2c_master_bus_handle_t bus;
    int timeout_ms;
  };
  static Arguments args{};
  args = {this, system_i2c_bus, touch_timeout_ms};
  const auto run = [](void* context) {
    const auto& boot = *static_cast<Arguments*>(context);
    const bool ready = boot.display->initialize(boot.bus, boot.timeout_ms);
    boot.display->startup_.store(ready ? Startup::ready : Startup::failed,
                                 std::memory_order_release);
    vTaskDelete(nullptr);
  };
  if (xTaskCreateStaticPinnedToCore(run, "lcd_start", kStartupStackBytes, &args, 4, stack.data(),
                                    &task, kGuiTaskCore) == nullptr) {
    startup_.store(Startup::failed, std::memory_order_release);
    ESP_LOGE(kLogTag, "event=display.start_task_failed");
    return;
  }
  const auto started = xTaskGetTickCount();
  while (startup_.load(std::memory_order_acquire) == Startup::pending) {
    if (xTaskGetTickCount() - started >= kStartupWaitTicks) {
      ESP_LOGW(kLogTag, "event=display.start_deferred");
      return;
    }
    vTaskDelay(1);
  }
}

// ESP-IDF logging macros expand to nested control flow that inflates this metric.
// NOLINTNEXTLINE(readability-function-cognitive-complexity)
bool Waveshare29318Display::initialize(const i2c_master_bus_handle_t system_i2c_bus,
                                       const int touch_timeout_ms) noexcept {
  const std::size_t internal_before =
      heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
  const std::size_t psram_before = heap_caps_get_free_size(MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
  if (!configure_safe_pins()) {
    ESP_LOGE(kLogTag, "event=display.safe_gpio_failed");
    return false;
  }
  update_queue_ = xQueueCreateStatic(1U, sizeof(presentation::DisplayMainView),
                                     update_queue_storage_.data(), &update_queue_control_);
  if (update_queue_ == nullptr) {
    ESP_LOGE(kLogTag, "event=display.update_queue_creation_failed");
    return false;
  }
  diagnostics_queue_ =
      xQueueCreateStatic(1U, sizeof(presentation::DisplayDiagnosticsView),
                         g_display_diagnostics_storage.queue.data(), &diagnostics_queue_control_);
  if (diagnostics_queue_ == nullptr) {
    return false;
  }
  bootstrap_queue_ = xQueueCreateStatic(1U, sizeof(presentation::DisplayBootstrapView),
                                        bootstrap_queue_storage_.data(), &bootstrap_queue_control_);
  if (bootstrap_queue_ == nullptr) {
    return false;
  }

  const bool lcd_ready = initialize_lcd();
  const bool touch_ready = lcd_ready && initialize_touch(system_i2c_bus, touch_timeout_ms);
  const bool lvgl_ready = lcd_ready && initialize_lvgl(touch_ready);
  const std::size_t internal_after = heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
  const std::size_t psram_after = heap_caps_get_free_size(MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
  ESP_LOGI(kLogTag,
           "event=display.initialized lcd=%s touch=%s lvgl=%s resolution=%ux%u "
           "draw_buffers=2x%zu_pixels internal_delta_bytes=%zu psram_delta_bytes=%zu",
           lcd_ready ? "ready" : "failed", touch_input_ != nullptr ? "ready" : "failed",
           lvgl_ready ? "ready" : "failed", kWidth, kHeight, kDrawBufferPixels,
           internal_before - std::min(internal_before, internal_after),
           psram_before - std::min(psram_before, psram_after));
  return lvgl_ready;
}

// FreeRTOS and ESP-IDF logging macros expand into nested control flow not present in this adapter.
// NOLINTNEXTLINE(readability-function-cognitive-complexity)
void Waveshare29318Display::publish(const core::StationSnapshot* const snapshot,
                                    const core::MonotonicTimeMs now_ms,
                                    const history::TrendHistoryService* const history,
                                    const presentation::DisplayStatusBar& bar) noexcept {
  if (startup_.load(std::memory_order_acquire) != Startup::ready) {
    return;
  }
  if (snapshot != nullptr && projection_scheduled_ && now_ms < next_projection_ms_) {
    return;
  }
  projection_scheduled_ = snapshot != nullptr;
  next_projection_ms_ = core::monotonic_deadline_after(now_ms, kMinimumProjectionIntervalMs);
  auto& storage = g_display_projection_storage;
  const auto revision = history != nullptr ? history->revision() : 0U;
  const auto* previous = storage.has_last_published && revision == storage.history_revision
                             ? &storage.last_published
                             : nullptr;
  presentation::DisplayMainProjector::project(snapshot, now_ms, history, storage.outgoing, previous,
                                              bar);
  storage.history_revision = revision;
  if (g_display_projection_storage.has_last_published &&
      g_display_projection_storage.outgoing == g_display_projection_storage.last_published) {
    return;
  }
  g_display_projection_storage.last_published = g_display_projection_storage.outgoing;
  g_display_projection_storage.has_last_published = true;
  if (xQueueOverwrite(update_queue_, &g_display_projection_storage.outgoing) != pdPASS) {
    ESP_LOGE(kLogTag, "event=display.update_publish_failed");
  }
}

bool Waveshare29318Display::diagnostics_due(const core::MonotonicTimeMs now_ms) const noexcept {
  return startup_.load(std::memory_order_acquire) == Startup::ready &&
         diagnostics_requested_.load(std::memory_order_relaxed) && now_ms >= next_diagnostics_ms_;
}

core::RecurringTaskDiagnosticsSnapshot Waveshare29318Display::task_diagnostics() const noexcept {
  const TaskHandle_t task = gui_task_.load(std::memory_order_relaxed);
  if (task == nullptr) {
    return {};
  }
  const auto free_bytes = static_cast<std::uint32_t>(uxTaskGetStackHighWaterMark(task));
  return {
      .available = true,
      .task_stack = {.total_bytes = kGuiTaskStackBytes,
                     .minimum_free_bytes = free_bytes,
                     .peak_used_percent_hundredths =
                         core::used_percent_hundredths(kGuiTaskStackBytes, free_bytes)},
      .task_execution = {.affinity_core = kGuiTaskCore,
                         .observed_core = static_cast<std::uint8_t>(kGuiTaskCore),
                         .priority = static_cast<std::uint8_t>(uxTaskPriorityGet(task))},
  };
}

bool Waveshare29318Display::take_storage_retry() noexcept {
  return storage_retry_requested_.exchange(false, std::memory_order_relaxed);
}

presentation::WifiSetupAction Waveshare29318Display::take_wifi_setup_action() noexcept {
  return wifi_setup_action_.exchange(presentation::WifiSetupAction::none,
                                     std::memory_order_relaxed);
}

void Waveshare29318Display::finish_wifi_setup(const presentation::WifiSetupResult result) noexcept {
  wifi_setup_result_.store(result, std::memory_order_relaxed);
}

void Waveshare29318Display::publish_diagnostics(
    const core::StationSnapshot* snapshot, const core::MonotonicTimeMs now_ms,
    const presentation::DisplayDiagnosticsSources& sources) noexcept {
  if (!diagnostics_due(now_ms)) {
    return;
  }
  presentation::DisplayDiagnosticsProjector::project(snapshot, now_ms, sources,
                                                     g_display_diagnostics_storage.outgoing);
  next_diagnostics_ms_ = core::monotonic_deadline_after(now_ms, 1'000U);
  static_cast<void>(xQueueOverwrite(diagnostics_queue_, &g_display_diagnostics_storage.outgoing));
}

void Waveshare29318Display::publish_bootstrap(
    const network::NetworkBootstrapPresentationSnapshot& source,
    const network::OptionalIpv4Address& address) noexcept {
  if (startup_.load(std::memory_order_acquire) != Startup::ready) {
    return;
  }
  if (!source.applicable()) {
    if (bootstrap_outgoing_.available()) {
      bootstrap_outgoing_ = {};
      // Overwrite the mailbox bytes even if the GUI already consumed the previous message.
      static_cast<void>(xQueueOverwrite(bootstrap_queue_, &bootstrap_outgoing_));
    }
    return;
  }

  presentation::DisplayText<24> url{};
  if (address.present) {
    const auto& ip = address.value.octets;
    static_cast<void>(
        std::snprintf(url.data(), url.size(), "http://%u.%u.%u.%u", ip[0], ip[1], ip[2], ip[3]));
  }
  const auto& access = *source.access;
  if (std::string_view{bootstrap_outgoing_.ssid.data()} == access.ssid.view() &&
      std::string_view{bootstrap_outgoing_.passphrase.data()} == access.passphrase.view() &&
      bootstrap_outgoing_.url == url) {
    return;
  }
  std::copy_n(access.ssid.c_str(), bootstrap_outgoing_.ssid.size(),
              bootstrap_outgoing_.ssid.begin());
  std::copy_n(access.passphrase.c_str(), bootstrap_outgoing_.passphrase.size(),
              bootstrap_outgoing_.passphrase.begin());
  bootstrap_outgoing_.url = url;
  static_cast<void>(xQueueOverwrite(bootstrap_queue_, &bootstrap_outgoing_));
}

// ESP-IDF logging macros expand to nested control flow that inflates this metric.
// NOLINTNEXTLINE(readability-function-cognitive-complexity)
bool Waveshare29318Display::initialize_lcd() noexcept {
  spi_bus_config_t bus_config{};
  bus_config.mosi_io_num = kMosi;
  bus_config.miso_io_num = kMiso;
  bus_config.sclk_io_num = kSclk;
  bus_config.quadwp_io_num = GPIO_NUM_NC;
  bus_config.quadhd_io_num = GPIO_NUM_NC;
  bus_config.max_transfer_sz = kSpiTransferBytes;
  esp_err_t status = spi_bus_initialize(kSpiHost, &bus_config, SPI_DMA_CH_AUTO);
  if (status != ESP_OK) {
    ESP_LOGE(kLogTag, "event=display.spi_initialization_failed status=%s", esp_err_to_name(status));
    return false;
  }

  status = prepare_card_for_shared_spi();
  if (status != ESP_OK) {
    ESP_LOGE(kLogTag, "event=display.shared_spi_failed status=%s", esp_err_to_name(status));
    return false;
  }

  esp_lcd_panel_io_spi_config_t io_config{};
  io_config.cs_gpio_num = kLcdCs;
  io_config.dc_gpio_num = kLcdDc;
  io_config.spi_mode = kLcdSpiMode;
  io_config.pclk_hz = kPixelClockHz;
  io_config.trans_queue_depth = 4;
  io_config.lcd_cmd_bits = 8;
  io_config.lcd_param_bits = 8;
  // The module uses conventional four-wire SPI: D/C is low for commands and high for
  // parameters and color data.
  io_config.flags.dc_high_on_cmd = 0;
  io_config.flags.dc_low_on_data = 0;
  io_config.flags.dc_low_on_param = 0;
  status = esp_lcd_new_panel_io_spi(kSpiHost, &io_config, &lcd_io_);
  if (status != ESP_OK) {
    ESP_LOGE(kLogTag, "event=display.panel_io_failed status=%s", esp_err_to_name(status));
    return false;
  }

  esp_lcd_panel_dev_config_t panel_config{};
  panel_config.reset_gpio_num = kLcdReset;
  panel_config.rgb_ele_order = LCD_RGB_ELEMENT_ORDER_BGR;
  panel_config.bits_per_pixel = 16;
  st7796_vendor_config_t vendor_config{};
  vendor_config.init_cmds = kWavesharePanelInitCommands;
  vendor_config.init_cmds_size = std::size(kWavesharePanelInitCommands);
  panel_config.vendor_config = &vendor_config;
  status = esp_lcd_new_panel_st7796(lcd_io_, &panel_config, &panel_);
  if (status == ESP_OK) {
    status = esp_lcd_panel_reset(panel_);
  }
  if (status == ESP_OK) {
    status = esp_lcd_panel_init(panel_);
  }
  if (status == ESP_OK) {
    status = esp_lcd_panel_invert_color(panel_, true);
  }
  if (status == ESP_OK) {
    status = esp_lcd_panel_disp_on_off(panel_, true);
  }
  if (status != ESP_OK) {
    ESP_LOGE(kLogTag, "event=display.panel_initialization_failed status=%s",
             esp_err_to_name(status));
    return false;
  }
  return true;
}

// ESP-IDF logging macros expand to nested control flow that inflates this metric.
// NOLINTNEXTLINE(readability-function-cognitive-complexity)
bool Waveshare29318Display::initialize_touch(const i2c_master_bus_handle_t system_i2c_bus,
                                             const int timeout_ms) noexcept {
  if (system_i2c_bus == nullptr) {
    ESP_LOGE(kLogTag, "event=display.touch_bus_unavailable");
    return false;
  }

  esp_lcd_panel_io_i2c_config_t io_config{};
  io_config.scl_speed_hz = 400'000;
  io_config.dev_addr = ESP_LCD_TOUCH_IO_I2C_FT6336U_ADDRESS;
  io_config.control_phase_bytes = 1;
  io_config.lcd_cmd_bits = 8;
  io_config.flags.disable_control_phase = 1;
  io_config.transaction_timeout_ms = timeout_ms;
  esp_err_t status = esp_lcd_new_panel_io_i2c(system_i2c_bus, &io_config, &touch_io_);
  if (status != ESP_OK) {
    ESP_LOGE(kLogTag, "event=display.touch_io_failed address=0x38 status=%s",
             esp_err_to_name(status));
    return false;
  }

  esp_lcd_touch_config_t touch_config{};
  touch_config.x_max = kWidth;
  touch_config.y_max = kHeight;
  touch_config.rst_gpio_num = kTouchReset;
  touch_config.int_gpio_num = kTouchInterrupt;
  touch_config.levels.reset = 0;
  touch_config.levels.interrupt = 0;
  touch_config.interrupt_callback = handle_touch_interrupt;
  touch_config.user_data = this;
  status = esp_lcd_touch_new_i2c_ft6336u(touch_io_, &touch_config, &touch_);
  if (status != ESP_OK) {
    ESP_LOGE(kLogTag, "event=display.touch_initialization_failed address=0x38 status=%s",
             esp_err_to_name(status));
    return false;
  }
  return true;
}

// ESP-IDF logging macros expand to nested control flow that inflates this metric.
// NOLINTNEXTLINE(readability-function-cognitive-complexity)
bool Waveshare29318Display::initialize_lvgl(const bool touch_ready) noexcept {
  lvgl_port_cfg_t port_config = ESP_LVGL_PORT_INIT_CONFIG();
  port_config.task_priority = 4;
  port_config.task_stack = kGuiTaskStackBytes;
  port_config.task_affinity = kGuiTaskCore;
  port_config.task_max_sleep_ms = 500;
  port_config.timer_period_ms = kGuiTickMs;
  const esp_err_t port_status = lvgl_port_init(&port_config);
  if (port_status != ESP_OK) {
    ESP_LOGE(kLogTag, "event=display.lvgl_port_initialization_failed status=%s",
             esp_err_to_name(port_status));
    if (port_status == ESP_ERR_TIMEOUT) {
      // The port can still notify its caller after a late lv_init(). Keep that
      // task handle valid. Its stack and control block are already static.
      startup_.store(Startup::failed, std::memory_order_release);
      vTaskSuspend(nullptr);
    }
    return false;
  }

  lvgl_port_display_cfg_t display_config{};
  display_config.io_handle = lcd_io_;
  display_config.panel_handle = panel_;
  display_config.buffer_size = kDrawBufferPixels;
  display_config.double_buffer = true;
  display_config.hres = kWidth;
  display_config.vres = kHeight;
  // The SPI panel consumes the high byte first. Render directly in wire order so the PSRAM-backed
  // DMA buffer is not mutated by an in-place byte swap immediately before transmission.
  display_config.color_format = LV_COLOR_FORMAT_RGB565_SWAPPED;
  // The module-specific controller init and FT6336U both expose native portrait coordinates;
  // no panel or input transform is required.
  display_config.flags.buff_dma = 1;
  display_config.flags.buff_spiram = 1;
  display_config.flags.swap_bytes = 0;
  // The port's mutex is recursive. Install the wait callback before the GUI
  // can refresh the newly registered display.
  if (!lvgl_port_lock(200)) {
    ESP_LOGE(kLogTag, "event=display.lvgl_lock_failed");
    return false;
  }
  display_ = lvgl_port_add_disp(&display_config);
  if (display_ == nullptr) {
    lvgl_port_unlock();
    ESP_LOGE(kLogTag, "event=display.lvgl_display_registration_failed");
    return false;
  }
  lv_display_set_user_data(display_, lcd_io_);
  lv_display_set_flush_wait_cb(display_, wait_for_pixels);
  touch_input_ = touch_ready ? lv_indev_create() : nullptr;
  if (touch_input_ != nullptr) {
    lv_indev_set_type(touch_input_, LV_INDEV_TYPE_POINTER);
    lv_indev_set_mode(touch_input_, LV_INDEV_MODE_EVENT);
    lv_indev_set_read_cb(touch_input_, read_touch);
    lv_indev_set_display(touch_input_, display_);
    lv_indev_set_driver_data(touch_input_, this);
  }
  presentation::DisplayMainProjector::project(nullptr, 0U, nullptr,
                                              g_display_projection_storage.incoming);
  const bool ui_ready = ui_.create(display_, g_display_projection_storage.incoming);
  lv_timer_t* const view_timer =
      ui_ready ? lv_timer_create(apply_pending_view, kViewPollMs, this) : nullptr;
  if (ui_ready && view_timer != nullptr) {
    lv_refr_now(display_);
    wait_for_pixels(display_);
    backlight_.first_frame_ready();
  }
  lvgl_port_unlock();

  if (!ui_ready || view_timer == nullptr) {
    ESP_LOGE(kLogTag, "event=display.lvgl_object_creation_failed");
    return false;
  }
  return true;
}

void Waveshare29318Display::set_brightness(const presentation::BrightnessTarget target) noexcept {
  // Retain the fade until LVGL sees the new position, even across repeated station polls.
  if (requested_brightness_.load(std::memory_order_relaxed).position != target.position) {
    requested_brightness_.store(target, std::memory_order_relaxed);
  }
}

void Waveshare29318Display::update_backlight(lv_timer_t* const timer) noexcept {
  if (!backlight_started_.load(std::memory_order_acquire)) {
    return;
  }
  const auto request = requested_brightness_.load(std::memory_order_relaxed);
  const auto target = request.position.map(kBacklightLevels);
  const auto current = backlight_.level();
  const bool active = transition_.active();
  if (!active && target == current) {
    return;
  }
  if (!backlight_.can_update()) {
    // The GUI clock is quantized. Retry an early tick without skipping a segment.
    if (active) {
      lv_timer_set_period(timer, kGuiTickMs);
    }
    return;
  }
  if (!active && current == 0U && backlight_.start_ramp(target)) {
    return;
  }
  const auto duration = request.fade_ms == 0U ? LcdBacklight::kDefaultFadeMs : request.fade_ms;
  const auto next = transition_.next({.from = current, .to = target, .duration_ms = duration},
                                     LcdBacklight::kSegmentMs, lv_tick_get());
  if (!backlight_.fade_to(next) || next == target) {
    transition_ = {};
  }
  lv_timer_set_period(timer, transition_.active() ? LcdBacklight::kSegmentMs : kViewPollMs);
}

void IRAM_ATTR
Waveshare29318Display::handle_touch_interrupt(const esp_lcd_touch_handle_t touch) noexcept {
  if (touch == nullptr) {
    return;
  }
  auto* const self = static_cast<Waveshare29318Display*>(touch->config.user_data);
  if (self == nullptr || self->startup_.load(std::memory_order_acquire) != Startup::ready ||
      self->touch_input_ == nullptr) {
    return;
  }
  static_cast<void>(lvgl_port_task_wake(LVGL_PORT_EVENT_TOUCH, self->touch_input_));
}

// Runs only in the LVGL task; the touch interrupt avoids idle I2C traffic. ESP-IDF logging
// macros expand to nested control flow that inflates this metric.
// NOLINTNEXTLINE(readability-function-cognitive-complexity)
void Waveshare29318Display::read_touch(lv_indev_t* const input,
                                       lv_indev_data_t* const data) noexcept {
  if (input == nullptr || data == nullptr) {
    return;
  }
  auto* const self = static_cast<Waveshare29318Display*>(lv_indev_get_driver_data(input));
  if (self == nullptr || self->touch_ == nullptr) {
    data->state = LV_INDEV_STATE_RELEASED;
    return;
  }
  data->point.x = self->last_touch_x_;
  data->point.y = self->last_touch_y_;
  data->state = LV_INDEV_STATE_RELEASED;

  esp_err_t status = esp_lcd_touch_read_data(self->touch_);
  std::array<esp_lcd_touch_point_data_t, 1> points{};
  std::uint8_t point_count{};
  if (status == ESP_OK) {
    status = esp_lcd_touch_get_data(self->touch_, points.data(), &point_count,
                                    static_cast<std::uint8_t>(points.size()));
  }
  if (status != ESP_OK) {
    self->touch_pressed_ = false;
    // Cancel the gesture so a failed read cannot activate the pressed control.
    lv_indev_reset(input, nullptr);
    ++self->touch_error_count_;
    ESP_LOGW(kLogTag, "event=display.touch_read_failed status=%s error_count=%" PRIu32,
             esp_err_to_name(status), self->touch_error_count_);
    return;
  }
  if (point_count == 0U) {
    self->touch_pressed_ = false;
    return;
  }
  if (points[0].x >= kWidth || points[0].y >= kHeight) {
    ++self->touch_error_count_;
    self->touch_pressed_ = false;
    lv_indev_reset(input, nullptr);
    ESP_LOGW(kLogTag,
             "event=display.touch_coordinate_rejected screen_x=%u screen_y=%u error_count=%" PRIu32,
             static_cast<unsigned>(points[0].x), static_cast<unsigned>(points[0].y),
             self->touch_error_count_);
    return;
  }

  self->last_touch_x_ = points[0].x;
  self->last_touch_y_ = points[0].y;
  if (!self->touch_pressed_) {
    ESP_LOGD(kLogTag, "event=display.touch_pressed screen_x=%u screen_y=%u",
             static_cast<unsigned>(self->last_touch_x_),
             static_cast<unsigned>(self->last_touch_y_));
  }
  self->touch_pressed_ = true;
  data->point.x = points[0].x;
  data->point.y = points[0].y;
  data->state = LV_INDEV_STATE_PRESSED;
}

void Waveshare29318Display::apply_pending_view(lv_timer_t* const timer) noexcept {
  auto* const self = timer == nullptr
                         ? nullptr
                         : static_cast<Waveshare29318Display*>(lv_timer_get_user_data(timer));
  if (self == nullptr || self->update_queue_ == nullptr) {
    return;
  }
  self->update_backlight(timer);
  if (self->gui_task_.load(std::memory_order_relaxed) == nullptr) {
    self->gui_task_.store(xTaskGetCurrentTaskHandle(), std::memory_order_relaxed);
  }
  if (xQueueReceive(self->update_queue_, &g_display_projection_storage.incoming, 0U) == pdTRUE) {
    self->ui_.update(g_display_projection_storage.incoming);
  }
  if (xQueueReceive(self->diagnostics_queue_, &g_display_diagnostics_storage.incoming, 0U) ==
      pdTRUE) {
    self->ui_.update_diagnostics(g_display_diagnostics_storage.incoming);
  }
  if (xQueueReceive(self->bootstrap_queue_, &self->bootstrap_incoming_, 0U) == pdTRUE) {
    self->ui_.update_bootstrap(self->bootstrap_incoming_);
  }
  const auto wifi_result = self->wifi_setup_result_.exchange(presentation::WifiSetupResult::none,
                                                             std::memory_order_relaxed);
  if (wifi_result != presentation::WifiSetupResult::none) {
    self->ui_.finish_wifi_setup(wifi_result);
  }
  const auto wifi_action = self->ui_.take_wifi_setup_action();
  if (wifi_action != presentation::WifiSetupAction::none) {
    self->wifi_setup_action_.store(wifi_action, std::memory_order_relaxed);
  }
  const auto recovery = self->password_result_.exchange(Recovery::none, std::memory_order_relaxed);
  if (recovery != Recovery::none) {
    self->ui_.finish_password_recovery(recovery == Recovery::succeeded);
  }
  if (self->ui_.take_password_recovery()) {
    self->password_requested_.store(true, std::memory_order_relaxed);
  }
  self->ui_.service();
  if (self->ui_.take_storage_retry()) {
    self->storage_retry_requested_.store(true, std::memory_order_relaxed);
  }
  self->diagnostics_requested_.store(self->ui_.diagnostics_requested(), std::memory_order_relaxed);
}

}  // namespace enenra::station
