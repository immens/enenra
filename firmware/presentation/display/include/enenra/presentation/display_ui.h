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
  };

  struct MetricObjects {
    lv_obj_t* label{};
    lv_obj_t* value{};
    lv_obj_t* unit{};
    lv_obj_t* state{};
    lv_chart_series_t* series{};
  };

  struct MetricLayout {
    std::size_t visible_count{};
    std::size_t visible_index{};
  };

  [[nodiscard]] bool create_card(lv_obj_t* screen, std::size_t index) noexcept;
  [[nodiscard]] std::span<MetricObjects> metric_objects(MetricGroup group) noexcept;
  void update_card(std::size_t index) noexcept;
  static void update_card_trends(CardObjects& objects, std::span<MetricObjects> metric_objects,
                                 std::span<const DisplayTrendSeries> trends) noexcept;
  static void update_card_metrics(std::span<MetricObjects> metric_objects,
                                  std::span<const DisplayMetricLine> metrics) noexcept;
  static void update_metric_line(MetricObjects& objects, const DisplayMetricLine& metric,
                                 MetricLayout layout) noexcept;

  lv_obj_t* screen_{};
  lv_obj_t* overall_{};
  lv_obj_t* factor_{};
  lv_obj_t* action_{};
  lv_obj_t* hardware_{};
  lv_obj_t* content_{};
  std::array<CardObjects, static_cast<std::size_t>(MetricGroup::count)> cards_{};
  std::array<MetricObjects, kSummaryMetricCapacity> metric_objects_{};
  DisplayMainView view_{};
};

}  // namespace enenra::presentation
