#pragma once

/// @file
/// @brief Platform-neutral LVGL composition for the final portrait 320x480 display.

#include <array>

#include "enenra/presentation/display_diagnostics_ui.h"
#include "enenra/presentation/display_main_view.h"
#include "lvgl.h"

namespace enenra::presentation {

/// Shared target/simulator object tree for the fixed 320x480 primary summary.
class DisplayUi final {
 public:
  [[nodiscard]] bool create(lv_display_t* display, const DisplayMainView& initial_view) noexcept;
  void update(const DisplayMainView& view) noexcept;
  /// GUI-owned snapshot must retain a stable address/lifetime; never pass producer-task storage.
  void update_diagnostics(const DisplayDiagnosticsView& view) noexcept;
  void update_bootstrap(const DisplayBootstrapView& view) noexcept;
  /// GUI-context navigation; rebuilds only the selected tree in the fixed LVGL pool.
  void show_page(DisplayPage page) noexcept;
  /// Uses the native display input clock from the existing GUI service cadence.
  void service() noexcept;
  [[nodiscard]] DisplayPage page() const noexcept { return page_; }
  [[nodiscard]] bool diagnostics_active() const noexcept { return page_ != DisplayPage::status; }
  [[nodiscard]] bool diagnostics_requested() const noexcept {
    return diagnostics_active() || !view_.has_model;
  }
  [[nodiscard]] bool take_password_recovery() noexcept {
    return diagnostics_.take_password_recovery();
  }
  void finish_password_recovery(bool succeeded) noexcept {
    diagnostics_.finish_password_recovery(succeeded);
  }
  [[nodiscard]] bool take_storage_retry() noexcept { return diagnostics_.take_storage_retry(); }
  [[nodiscard]] WifiSetupAction take_wifi_setup_action() noexcept {
    return diagnostics_.take_wifi_setup_action();
  }
  void finish_wifi_setup(WifiSetupResult result) noexcept {
    diagnostics_.finish_wifi_setup(result, page_ == DisplayPage::network);
  }

 private:
  struct CardObjects {
    lv_obj_t* panel{};
    lv_obj_t* title{};
    lv_obj_t* icon{};
    lv_obj_t* condition{};
    lv_obj_t* trend_period{};
  };

  struct MetricObjects {
    lv_obj_t* label{};
    lv_obj_t* value{};
    lv_obj_t* unit{};
    lv_obj_t* state{};
    lv_obj_t* quality{};
    lv_obj_t* chart{};
    lv_chart_series_t* series{};
  };

  struct MetricLayout {
    std::size_t visible_count{};
    std::size_t visible_index{};
  };

  [[nodiscard]] bool create_card(lv_obj_t* screen, std::size_t index) noexcept;
  [[nodiscard]] bool create_main() noexcept;
  [[nodiscard]] lv_obj_t* create_root() noexcept;
  void populate_page(DisplayPage page) noexcept;
  static void on_gesture(lv_event_t* event) noexcept;
  static void open_recovery(lv_event_t* event) noexcept;
  void create_position_cue(std::array<lv_obj_t*, 4>* dots = nullptr) noexcept;
  [[nodiscard]] std::span<MetricObjects> metric_objects(MetricGroup group) noexcept;
  void update_status_bar(const DisplayStatusBar& bar) noexcept;
  void update_condition(const DisplayMainView& view) noexcept;
  void update_card(std::size_t index, const DisplayMainView& view) noexcept;
  static void update_trend(MetricObjects& objects, const DisplayTrendSeries& trend) noexcept;
  static void update_card_metrics(std::span<MetricObjects> metric_objects,
                                  std::span<const DisplayMetricLine> metrics) noexcept;
  static void update_metric_line(MetricObjects& objects, const DisplayMetricLine& metric,
                                 MetricLayout layout) noexcept;

  lv_obj_t* screen_{};
  lv_display_t* display_{};
  DisplayPage page_{DisplayPage::status};
  DisplayDiagnosticsUi diagnostics_{};
  DisplayBootstrapView bootstrap_{};
  const DisplayDiagnosticsView* diagnostics_view_{};
  lv_obj_t* overall_{};
  lv_obj_t* factor_{};
  lv_obj_t* storage_reason_{};
  lv_obj_t* clock_{};
  lv_obj_t* temperature_{};
  lv_obj_t* network_icon_{};
  lv_obj_t* fault_icon_{};
  lv_obj_t* weather_icon_{};
  lv_obj_t* recovery_{};
  lv_obj_t* content_{};
  std::array<CardObjects, static_cast<std::size_t>(MetricGroup::count)> cards_{};
  std::array<MetricObjects, kSummaryMetricCapacity> metric_objects_{};
  DisplayMainView view_{};
};

}  // namespace enenra::presentation
