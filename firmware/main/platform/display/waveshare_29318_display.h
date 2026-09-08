#pragma once

/// @file
/// @brief LVGL target adapter for the selected Waveshare 29318 module.

#include <array>
#include <cstdint>

#include "driver/i2c_master.h"
#include "enenra/presentation/display_ui.h"
#include "esp_lcd_panel_io.h"
#include "esp_lcd_panel_ops.h"
#include "esp_lcd_touch.h"
#include "lvgl.h"

namespace enenra::station {

/// Owns module-specific controller I/O while presentation owns the platform-neutral LVGL tree.
class Waveshare29318Display final {
 public:
  [[nodiscard]] bool initialize(i2c_master_bus_handle_t system_i2c_bus) noexcept;

 private:
  [[nodiscard]] bool initialize_lcd() noexcept;
  [[nodiscard]] bool initialize_touch(i2c_master_bus_handle_t system_i2c_bus) noexcept;
  [[nodiscard]] bool probe_micro_sd() noexcept;
  [[nodiscard]] bool initialize_lvgl() noexcept;
  static void process_touch_coordinates(esp_lcd_touch_handle_t touch, std::uint16_t* x,
                                        std::uint16_t* y, std::uint16_t* strength,
                                        std::uint8_t* point_count,
                                        std::uint8_t maximum_point_count) noexcept;
  static void read_touch(lv_indev_t* input, lv_indev_data_t* data) noexcept;
  static void observe_gui_task(lv_timer_t* timer) noexcept;
  static void handle_display_event(lv_event_t* event) noexcept;
  static void handle_ui_activation(void* context) noexcept;

  esp_lcd_panel_io_handle_t lcd_io_{};
  esp_lcd_panel_handle_t panel_{};
  esp_lcd_panel_io_handle_t touch_io_{};
  esp_lcd_touch_handle_t touch_{};
  lv_display_t* display_{};
  lv_indev_t* touch_input_{};
  presentation::DisplayUi ui_{};
  alignas(4) std::array<std::uint8_t, 512> sd_sector_{};
  std::uint16_t last_touch_x_{};
  std::uint16_t last_touch_y_{};
  std::int64_t flush_started_us_{};
  std::uint32_t touch_error_count_{};
  bool first_flush_reported_{};
};

}  // namespace enenra::station
