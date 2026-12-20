#pragma once

/// @file
/// @brief LVGL target adapter for the selected Waveshare 29318 module.

#include <array>
#include <atomic>
#include <cstdint>

#include "driver/i2c_master.h"
#include "enenra/core/station_model.h"
#include "enenra/history/trend_history.h"
#include "enenra/presentation/brightness_position.h"
#include "enenra/presentation/display_diagnostics_projector.h"
#include "enenra/presentation/display_main_view.h"
#include "enenra/presentation/display_ui.h"
#include "esp_lcd_panel_io.h"
#include "esp_lcd_panel_ops.h"
#include "esp_lcd_touch.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"
#include "lvgl.h"
#include "platform/display/lcd_backlight.h"
#include "platform/display/lcd_transition.h"

namespace enenra::station {

/// Owns module-specific controller I/O while presentation owns the platform-neutral LVGL tree.
class Waveshare29318Display final {
 public:
  /// Claim the active-high backlight at zero duty before loading station settings.
  void initialize_backlight() noexcept { backlight_.initialize(); }
  /// Start once. The bus and adapter live for the entire boot, including late panel startup.
  void start(i2c_master_bus_handle_t system_i2c_bus, int touch_timeout_ms) noexcept;
  /// Station publishes the shared level. Only the GUI drives PWM.
  void set_brightness(presentation::BrightnessTarget target) noexcept;
  /// Release the first fade after the station has selected its startup target.
  void start_backlight() noexcept { backlight_started_.store(true, std::memory_order_release); }
  void publish(const core::StationSnapshot* snapshot, core::MonotonicTimeMs now_ms,
               const history::TrendHistoryService* history,
               const presentation::DisplayStatusBar& bar = {}) noexcept;
  /// Station-task-only request check; the GUI requests low-rate snapshots only while visible.
  [[nodiscard]] bool diagnostics_due(core::MonotonicTimeMs now_ms) const noexcept;
  [[nodiscard]] core::RecurringTaskDiagnosticsSnapshot task_diagnostics() const noexcept;
  void publish_diagnostics(const core::StationSnapshot* snapshot, core::MonotonicTimeMs now_ms,
                           const presentation::DisplayDiagnosticsSources& sources) noexcept;
  /// Station-task-only path for NET-007. Credentials never enter the diagnostic queue.
  void publish_bootstrap(const network::NetworkBootstrapPresentationSnapshot& source,
                         const network::OptionalIpv4Address& address) noexcept;
  [[nodiscard]] bool take_password_recovery() noexcept {
    return password_requested_.exchange(false, std::memory_order_relaxed);
  }
  void finish_password_recovery(bool succeeded) noexcept {
    password_result_.store(succeeded ? Recovery::succeeded : Recovery::failed,
                           std::memory_order_relaxed);
  }
  [[nodiscard]] bool take_storage_retry() noexcept;
  [[nodiscard]] presentation::WifiSetupAction take_wifi_setup_action() noexcept;
  void finish_wifi_setup(presentation::WifiSetupResult result) noexcept;

 private:
  enum class Startup : std::uint8_t { pending, ready, failed };
  std::atomic<Startup> startup_{Startup::pending};
  [[nodiscard]] bool initialize(i2c_master_bus_handle_t system_i2c_bus,
                                int touch_timeout_ms) noexcept;
  [[nodiscard]] bool initialize_lcd() noexcept;
  [[nodiscard]] bool initialize_touch(i2c_master_bus_handle_t system_i2c_bus,
                                      int timeout_ms) noexcept;
  [[nodiscard]] bool initialize_lvgl(bool touch_ready) noexcept;
  void update_backlight(lv_timer_t* timer) noexcept;
  static void handle_touch_interrupt(esp_lcd_touch_handle_t touch) noexcept;
  static void read_touch(lv_indev_t* input, lv_indev_data_t* data) noexcept;
  static void apply_pending_view(lv_timer_t* timer) noexcept;

  esp_lcd_panel_io_handle_t lcd_io_{};
  esp_lcd_panel_handle_t panel_{};
  esp_lcd_panel_io_handle_t touch_io_{};
  esp_lcd_touch_handle_t touch_{};
  lv_display_t* display_{};
  lv_indev_t* touch_input_{};
  QueueHandle_t update_queue_{};
  StaticQueue_t update_queue_control_{};
  QueueHandle_t diagnostics_queue_{};
  StaticQueue_t diagnostics_queue_control_{};
  QueueHandle_t bootstrap_queue_{};
  StaticQueue_t bootstrap_queue_control_{};
  std::array<std::uint8_t, sizeof(presentation::DisplayBootstrapView)> bootstrap_queue_storage_{};
  presentation::DisplayBootstrapView bootstrap_outgoing_{};
  presentation::DisplayBootstrapView bootstrap_incoming_{};
  std::atomic_bool diagnostics_requested_;
  std::atomic<TaskHandle_t> gui_task_;
  enum class Recovery : std::uint8_t { none, succeeded, failed };
  std::atomic_bool password_requested_;
  std::atomic<Recovery> password_result_;
  std::atomic_bool storage_retry_requested_;
  std::atomic<presentation::WifiSetupAction> wifi_setup_action_;
  std::atomic<presentation::WifiSetupResult> wifi_setup_result_;
  core::MonotonicTimeMs next_diagnostics_ms_{};
  alignas(alignof(presentation::DisplayMainView))
      std::array<std::uint8_t, sizeof(presentation::DisplayMainView)> update_queue_storage_{};
  presentation::DisplayUi ui_{};
  std::atomic<presentation::BrightnessTarget> requested_brightness_{
      presentation::BrightnessTarget{.position = presentation::BrightnessLevel::high}};
  LcdBacklight backlight_{};
  LcdTransition transition_{};
  std::atomic_bool backlight_started_;
  std::uint16_t last_touch_x_{};
  std::uint16_t last_touch_y_{};
  std::uint32_t touch_error_count_{};
  core::MonotonicTimeMs next_projection_ms_{};
  bool projection_scheduled_{};
  bool touch_pressed_{};
};

}  // namespace enenra::station
