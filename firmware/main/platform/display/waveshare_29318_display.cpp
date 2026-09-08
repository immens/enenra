#include "platform/display/waveshare_29318_display.h"

#include <algorithm>
#include <array>
#include <cinttypes>
#include <cstddef>
#include <cstdint>

#include "driver/gpio.h"
#include "driver/sdspi_host.h"
#include "driver/spi_master.h"
#include "esp_err.h"
#include "esp_heap_caps.h"
#include "esp_lcd_io_i2c.h"
#include "esp_lcd_io_spi.h"
#include "esp_lcd_st7796.h"
#include "esp_lcd_touch_ft6336u.h"
#include "esp_log.h"
#include "esp_lvgl_port.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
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
constexpr gpio_num_t kLcdBacklight = GPIO_NUM_18;
constexpr gpio_num_t kTouchInterrupt = GPIO_NUM_17;
constexpr gpio_num_t kTouchReset = GPIO_NUM_16;
constexpr std::uint16_t kWidth = 480;
constexpr std::uint16_t kHeight = 320;
constexpr std::uint16_t kDrawBufferRows = 20;
constexpr std::uint32_t kPixelClockHz = 20'000'000;
constexpr std::uint32_t kGuiTaskStackBytes = 6'144;
constexpr std::uint32_t kGuiObservationDelayMs = 150;
constexpr std::size_t kDrawBufferPixels = kWidth * kDrawBufferRows;
constexpr std::size_t kSpiTransferBytes = kDrawBufferPixels * sizeof(std::uint16_t);

struct NativeTouchPoint {
  std::uint16_t x{};
  std::uint16_t y{};
  bool valid{};
};

[[nodiscard]] constexpr NativeTouchPoint map_touch_coordinates(
    const std::uint16_t native_x, const std::uint16_t native_y) noexcept {
  if (native_x >= kHeight || native_y >= kWidth) {
    return {};
  }
  return {
      .x = native_y,
      .y = static_cast<std::uint16_t>(kHeight - 1U - native_x),
      .valid = true,
  };
}

static_assert(map_touch_coordinates(319, 0).x == 0 && map_touch_coordinates(319, 0).y == 0);
static_assert(map_touch_coordinates(319, 479).x == 479 && map_touch_coordinates(319, 479).y == 0);
static_assert(map_touch_coordinates(0, 479).x == 479 && map_touch_coordinates(0, 479).y == 319);
static_assert(map_touch_coordinates(0, 0).x == 0 && map_touch_coordinates(0, 0).y == 319);

[[nodiscard]] bool configure_safe_pins() noexcept {
  static_cast<void>(gpio_set_level(kLcdCs, 1));
  static_cast<void>(gpio_set_level(kSdCs, 1));
  static_cast<void>(gpio_set_level(kLcdBacklight, 0));
  static_cast<void>(gpio_set_level(kLcdReset, 1));
  static_cast<void>(gpio_set_level(kTouchReset, 1));

  gpio_config_t outputs{};
  outputs.pin_bit_mask = (1ULL << kLcdCs) | (1ULL << kSdCs) | (1ULL << kLcdBacklight) |
                         (1ULL << kLcdReset) | (1ULL << kTouchReset);
  outputs.mode = GPIO_MODE_OUTPUT;
  outputs.pull_up_en = GPIO_PULLUP_DISABLE;
  outputs.pull_down_en = GPIO_PULLDOWN_DISABLE;
  outputs.intr_type = GPIO_INTR_DISABLE;
  return gpio_config(&outputs) == ESP_OK;
}

void restore_sd_chip_select() noexcept {
  gpio_config_t output{};
  output.pin_bit_mask = 1ULL << kSdCs;
  output.mode = GPIO_MODE_OUTPUT;
  output.pull_up_en = GPIO_PULLUP_DISABLE;
  output.pull_down_en = GPIO_PULLDOWN_DISABLE;
  output.intr_type = GPIO_INTR_DISABLE;
  static_cast<void>(gpio_config(&output));
  static_cast<void>(gpio_set_level(kSdCs, 1));
}

}  // namespace

// ESP-IDF logging macros expand to nested control flow that inflates this metric.
// NOLINTNEXTLINE(readability-function-cognitive-complexity)
bool Waveshare29318Display::initialize(const i2c_master_bus_handle_t system_i2c_bus) noexcept {
  const std::size_t internal_before =
      heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
  const std::size_t psram_before = heap_caps_get_free_size(MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
  if (!configure_safe_pins()) {
    ESP_LOGE(kLogTag, "event=display.safe_gpio_failed");
    return false;
  }

  const bool lcd_ready = initialize_lcd();
  const bool touch_ready = lcd_ready && initialize_touch(system_i2c_bus);
  const bool micro_sd_ready = lcd_ready && probe_micro_sd();
  const bool lvgl_ready = lcd_ready && touch_ready && initialize_lvgl();
  const std::size_t internal_after = heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
  const std::size_t psram_after = heap_caps_get_free_size(MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
  ESP_LOGI(kLogTag,
           "event=display.initialized lcd=%s touch=%s lvgl=%s micro_sd=%s resolution=%ux%u "
           "draw_buffers=2x%zu_pixels internal_delta_bytes=%zu psram_delta_bytes=%zu",
           lcd_ready ? "ready" : "failed", touch_ready ? "ready" : "failed",
           lvgl_ready ? "ready" : "failed", micro_sd_ready ? "readable" : "unavailable", kWidth,
           kHeight, kDrawBufferPixels, internal_before - std::min(internal_before, internal_after),
           psram_before - std::min(psram_before, psram_after));
  return lvgl_ready;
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

  esp_lcd_panel_io_spi_config_t io_config{};
  io_config.cs_gpio_num = kLcdCs;
  io_config.dc_gpio_num = kLcdDc;
  io_config.spi_mode = 0;
  io_config.pclk_hz = kPixelClockHz;
  io_config.trans_queue_depth = 4;
  io_config.lcd_cmd_bits = 8;
  io_config.lcd_param_bits = 8;
  status = esp_lcd_new_panel_io_spi(kSpiHost, &io_config, &lcd_io_);
  if (status != ESP_OK) {
    ESP_LOGE(kLogTag, "event=display.panel_io_failed status=%s", esp_err_to_name(status));
    return false;
  }

  esp_lcd_panel_dev_config_t panel_config{};
  panel_config.reset_gpio_num = kLcdReset;
  panel_config.rgb_ele_order = LCD_RGB_ELEMENT_ORDER_BGR;
  panel_config.bits_per_pixel = 16;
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
    status = esp_lcd_panel_swap_xy(panel_, true);
  }
  if (status == ESP_OK) {
    status = esp_lcd_panel_mirror(panel_, false, false);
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
bool Waveshare29318Display::initialize_touch(
    const i2c_master_bus_handle_t system_i2c_bus) noexcept {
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
  touch_config.process_coordinates = process_touch_coordinates;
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
bool Waveshare29318Display::probe_micro_sd() noexcept {
  esp_err_t status = sdspi_host_init();
  if (status != ESP_OK) {
    ESP_LOGE(kLogTag, "event=display.micro_sd_probe_failed stage=host status=%s",
             esp_err_to_name(status));
    return false;
  }

  sdspi_device_config_t device_config = SDSPI_DEVICE_CONFIG_DEFAULT();
  device_config.host_id = kSpiHost;
  device_config.gpio_cs = kSdCs;
  sdspi_dev_handle_t device_handle{-1};
  status = sdspi_host_init_device(&device_config, &device_handle);
  if (status != ESP_OK) {
    restore_sd_chip_select();
    ESP_LOGI(kLogTag, "event=display.micro_sd_unavailable stage=attach status=%s",
             esp_err_to_name(status));
    return false;
  }

  sdmmc_host_t host = SDSPI_HOST_DEFAULT();
  host.slot = device_handle;
  sdmmc_card_t card{};
  const char* failure_stage = "initialize";
  status = sdmmc_card_init(&host, &card);
  if (status == ESP_OK && (card.csd.sector_size <= 0 ||
                           static_cast<std::size_t>(card.csd.sector_size) > sd_sector_.size())) {
    failure_stage = "geometry";
    status = ESP_ERR_INVALID_SIZE;
  }
  if (status == ESP_OK) {
    failure_stage = "read";
    status = sdmmc_read_sectors(&card, sd_sector_.data(), 0, 1);
  }

  const esp_err_t remove_status = sdspi_host_remove_device(device_handle);
  restore_sd_chip_select();
  if (remove_status != ESP_OK) {
    ESP_LOGE(kLogTag, "event=display.micro_sd_remove_failed status=%s",
             esp_err_to_name(remove_status));
  }
  if (status != ESP_OK) {
    ESP_LOGI(kLogTag, "event=display.micro_sd_unavailable stage=%s status=%s", failure_stage,
             esp_err_to_name(status));
    return false;
  }
  if (remove_status != ESP_OK) {
    return false;
  }

  const std::uint64_t capacity_bytes = static_cast<std::uint64_t>(card.csd.capacity) *
                                       static_cast<std::uint64_t>(card.csd.sector_size);
  ESP_LOGI(kLogTag,
           "event=display.micro_sd_read_succeeded product=%.8s capacity_bytes=%" PRIu64
           " sector_bytes=%d",
           card.cid.name, capacity_bytes, card.csd.sector_size);
  return true;
}

// ESP-IDF logging macros expand to nested control flow that inflates this metric.
// NOLINTNEXTLINE(readability-function-cognitive-complexity)
bool Waveshare29318Display::initialize_lvgl() noexcept {
  lvgl_port_cfg_t port_config = ESP_LVGL_PORT_INIT_CONFIG();
  port_config.task_priority = 4;
  port_config.task_stack = kGuiTaskStackBytes;
  port_config.task_affinity = 1;
  port_config.task_max_sleep_ms = 500;
  port_config.timer_period_ms = 5;
  const esp_err_t port_status = lvgl_port_init(&port_config);
  if (port_status != ESP_OK) {
    ESP_LOGE(kLogTag, "event=display.lvgl_port_initialization_failed status=%s",
             esp_err_to_name(port_status));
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
  display_config.rotation.swap_xy = true;
  display_config.flags.buff_dma = 1;
  display_config.flags.buff_spiram = 1;
  display_config.flags.swap_bytes = 0;
  display_ = lvgl_port_add_disp(&display_config);
  if (display_ == nullptr) {
    ESP_LOGE(kLogTag, "event=display.lvgl_display_registration_failed");
    return false;
  }

  if (!lvgl_port_lock(0)) {
    ESP_LOGE(kLogTag, "event=display.lvgl_lock_failed");
    return false;
  }
  lv_display_add_event_cb(display_, handle_display_event, LV_EVENT_FLUSH_START, this);
  lv_display_add_event_cb(display_, handle_display_event, LV_EVENT_FLUSH_FINISH, this);
  touch_input_ = lv_indev_create();
  if (touch_input_ != nullptr) {
    lv_indev_set_type(touch_input_, LV_INDEV_TYPE_POINTER);
    lv_indev_set_read_cb(touch_input_, read_touch);
    lv_indev_set_display(touch_input_, display_);
    lv_indev_set_driver_data(touch_input_, this);
  }
  const bool ui_ready = touch_input_ != nullptr &&
                        ui_.create(display_, handle_ui_activation, static_cast<void*>(this));
  lv_timer_t* const observation =
      ui_ready ? lv_timer_create(observe_gui_task, kGuiObservationDelayMs, this) : nullptr;
  if (observation != nullptr) {
    lv_timer_set_repeat_count(observation, 1);
  }
  if (ui_ready && observation != nullptr) {
    lv_refr_now(display_);
  }
  lvgl_port_unlock();

  if (!ui_ready || observation == nullptr) {
    ESP_LOGE(kLogTag, "event=display.lvgl_object_creation_failed");
    return false;
  }
  static_cast<void>(gpio_set_level(kLcdBacklight, 1));
  return true;
}

// The callback signature and adjacent coordinate/output arrays are fixed by esp_lcd_touch.
// NOLINTBEGIN(bugprone-easily-swappable-parameters)
void Waveshare29318Display::process_touch_coordinates(
    const esp_lcd_touch_handle_t touch, std::uint16_t* const x, std::uint16_t* const y,
    std::uint16_t* const strength, std::uint8_t* const point_count,
    const std::uint8_t maximum_point_count) noexcept {
  static_cast<void>(touch);
  if (x == nullptr || y == nullptr || point_count == nullptr) {
    return;
  }

  const std::uint8_t input_count = std::min(*point_count, maximum_point_count);
  std::uint8_t output_count{};
  for (std::uint8_t index = 0; index < input_count; ++index) {
    const NativeTouchPoint mapped = map_touch_coordinates(x[index], y[index]);
    if (!mapped.valid) {
      continue;
    }
    x[output_count] = mapped.x;
    y[output_count] = mapped.y;
    if (strength != nullptr) {
      strength[output_count] = strength[index];
    }
    ++output_count;
  }
  *point_count = output_count;
}
// NOLINTEND(bugprone-easily-swappable-parameters)

// Runs only in the LVGL task; the touch interrupt avoids idle I2C traffic. ESP-IDF logging
// macros expand to nested control flow that inflates this metric.
// NOLINTNEXTLINE(readability-function-cognitive-complexity)
void Waveshare29318Display::read_touch(lv_indev_t* const input,
                                       lv_indev_data_t* const data) noexcept {
  if (input == nullptr || data == nullptr) {
    return;
  }
  data->state = LV_INDEV_STATE_RELEASED;
  auto* const self = static_cast<Waveshare29318Display*>(lv_indev_get_driver_data(input));
  if (self == nullptr || self->touch_ == nullptr || gpio_get_level(kTouchInterrupt) != 0) {
    return;
  }

  esp_err_t status = esp_lcd_touch_read_data(self->touch_);
  std::array<esp_lcd_touch_point_data_t, 2> points{};
  std::uint8_t point_count{};
  if (status == ESP_OK) {
    status = esp_lcd_touch_get_data(self->touch_, points.data(), &point_count,
                                    static_cast<std::uint8_t>(points.size()));
  }
  if (status != ESP_OK) {
    ++self->touch_error_count_;
    ESP_LOGW(kLogTag, "event=display.touch_read_failed status=%s error_count=%" PRIu32,
             esp_err_to_name(status), self->touch_error_count_);
    return;
  }
  if (point_count == 0U) {
    return;
  }

  self->last_touch_x_ = points[0].x;
  self->last_touch_y_ = points[0].y;
  data->point.x = points[0].x;
  data->point.y = points[0].y;
  data->state = LV_INDEV_STATE_PRESSED;
}

void Waveshare29318Display::observe_gui_task(lv_timer_t* const timer) noexcept {
  auto* const self = timer == nullptr
                         ? nullptr
                         : static_cast<Waveshare29318Display*>(lv_timer_get_user_data(timer));
  if (self == nullptr) {
    return;
  }
  ESP_LOGI(kLogTag,
           "event=display.lvgl_task_observed core=%d stack_free_bytes=%" PRIu32
           " internal_free_bytes=%zu psram_free_bytes=%zu",
           xPortGetCoreID(), static_cast<std::uint32_t>(uxTaskGetStackHighWaterMark(nullptr)),
           heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT),
           heap_caps_get_free_size(MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
}

// ESP-IDF logging macros expand to nested control flow that inflates this metric.
// NOLINTNEXTLINE(readability-function-cognitive-complexity)
void Waveshare29318Display::handle_display_event(lv_event_t* const event) noexcept {
  if (event == nullptr) {
    return;
  }
  auto* const self = static_cast<Waveshare29318Display*>(lv_event_get_user_data(event));
  if (self == nullptr || self->first_flush_reported_) {
    return;
  }

  const lv_event_code_t code = lv_event_get_code(event);
  if (code == LV_EVENT_FLUSH_START) {
    self->flush_started_us_ = esp_timer_get_time();
    return;
  }
  if (code == LV_EVENT_FLUSH_FINISH && self->flush_started_us_ != 0) {
    const std::int64_t duration_us = esp_timer_get_time() - self->flush_started_us_;
    self->first_flush_reported_ = true;
    ESP_LOGI(kLogTag, "event=display.first_flush_callback_completed duration_us=%" PRId64,
             duration_us);
  }
}

void Waveshare29318Display::handle_ui_activation(void* const context) noexcept {
  auto* const self = static_cast<Waveshare29318Display*>(context);
  if (self == nullptr) {
    return;
  }
  ESP_LOGI(kLogTag,
           "event=display.touch_path_confirmed screen_x=%u screen_y=%u task_core=%d "
           "stack_free_bytes=%" PRIu32,
           self->last_touch_x_, self->last_touch_y_, xPortGetCoreID(),
           static_cast<std::uint32_t>(uxTaskGetStackHighWaterMark(nullptr)));
}

}  // namespace enenra::station
