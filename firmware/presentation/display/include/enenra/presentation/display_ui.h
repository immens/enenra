#pragma once

/// @file
/// @brief Platform-neutral LVGL composition for the final portrait 320x480 display.

#include <array>

#include "enenra/presentation/display_main_view.h"
#include "lvgl.h"

namespace enenra::presentation {

/// Shared target/simulator object tree for the fixed 320x480 primary summary.
class DisplayUi final {
 public:
  [[nodiscard]] bool create(lv_display_t* display, const DisplayMainView& initial_view) noexcept;
  void update(const DisplayMainView& view) noexcept;

 private:
  struct CardObjects {
    lv_obj_t* panel{};
    lv_obj_t* title{};
    lv_obj_t* icon{};
    lv_obj_t* condition{};
    lv_obj_t* chart{};
    std::array<lv_chart_series_t*, DisplaySummaryCard::kTrendCapacity> chart_series{};
    std::array<lv_obj_t*, DisplaySummaryCard::kMetricCapacity> metric_labels{};
    std::array<lv_obj_t*, DisplaySummaryCard::kMetricCapacity> metric_values{};
    std::array<lv_obj_t*, DisplaySummaryCard::kMetricCapacity> metric_units{};
    std::array<lv_obj_t*, DisplaySummaryCard::kMetricCapacity> metric_states{};
  };

  struct MetricLayout {
    std::size_t line{};
    std::size_t visible_count{};
    std::size_t visible_index{};
  };

  [[nodiscard]] bool create_card(lv_obj_t* screen, std::size_t index) noexcept;
  void update_card(std::size_t index) noexcept;
  static void update_card_trends(CardObjects& objects, const DisplaySummaryCard& card) noexcept;
  static void update_card_metrics(CardObjects& objects, const DisplaySummaryCard& card) noexcept;
  static void update_metric_line(CardObjects& objects, const DisplayMetricLine& metric,
                                 MetricLayout layout) noexcept;

  lv_obj_t* screen_{};
  lv_obj_t* overall_{};
  lv_obj_t* factor_{};
  lv_obj_t* action_{};
  lv_obj_t* hardware_{};
  std::array<CardObjects, static_cast<std::size_t>(DisplayCardId::count)> cards_{};
  DisplayMainView view_{};
};

}  // namespace enenra::presentation
