#include "enenra/presentation/display_ui.h"

#include <array>
#include <cstdint>
#include <string_view>

#include "enenra/ui/design_tokens.h"
#include "enenra/ui/icons.h"

namespace enenra::presentation {
namespace {

constexpr std::int32_t kCardWidth = 304;
constexpr std::int32_t kCardHeight = 87;
constexpr std::array<std::int32_t, 4> kCardX{8, 8, 8, 8};
constexpr std::array<std::int32_t, 4> kCardY{118, 207, 296, 385};
constexpr std::array<const lv_image_dsc_t*, 4> kCardIcons{
    &ui::icons::kMetricCo224, &ui::icons::kMetricParticulate24, &ui::icons::kMetricVoc24,
    &ui::icons::kGroupComfort24};

[[nodiscard]] constexpr lv_color_t color(const std::uint32_t rgb888) noexcept {
  const auto red = static_cast<std::uint8_t>((rgb888 >> 16U) & 0xFFU);
  const auto green = static_cast<std::uint8_t>((rgb888 >> 8U) & 0xFFU);
  const auto blue = static_cast<std::uint8_t>(rgb888 & 0xFFU);
  return LV_COLOR_MAKE(red, green, blue);
}

[[nodiscard]] constexpr lv_color_t tone_color(const DisplayTone tone) noexcept {
  switch (tone) {
    case DisplayTone::good:
      return color(ui::tokens::kAccent);
    case DisplayTone::fair:
    case DisplayTone::warning:
      return color(ui::tokens::kWarning);
    case DisplayTone::poor:
    case DisplayTone::very_poor:
    case DisplayTone::failure:
      return color(ui::tokens::kFailure);
    case DisplayTone::progress:
      return color(ui::tokens::kSecondary);
    case DisplayTone::neutral:
      return color(ui::tokens::kMuted);
  }
  return color(ui::tokens::kMuted);
}

void make_plain(lv_obj_t* const object) noexcept {
  lv_obj_remove_style_all(object);
  lv_obj_set_style_border_width(object, 0, LV_PART_MAIN);
  lv_obj_set_style_outline_width(object, 0, LV_PART_MAIN);
  lv_obj_set_style_shadow_width(object, 0, LV_PART_MAIN);
}

void configure_label(lv_obj_t* const label, const lv_color_t text_color,
                     const lv_font_t* const font) noexcept {
  lv_obj_set_style_text_color(label, text_color, LV_PART_MAIN);
  lv_obj_set_style_text_font(label, font, LV_PART_MAIN);
  lv_obj_set_style_text_opa(label, LV_OPA_COVER, LV_PART_MAIN);
}

void set_hidden(lv_obj_t* const object, const bool hidden) noexcept {
  if (hidden) {
    lv_obj_add_flag(object, LV_OBJ_FLAG_HIDDEN);
  } else {
    lv_obj_remove_flag(object, LV_OBJ_FLAG_HIDDEN);
  }
}

}  // namespace

bool DisplayUi::create(lv_display_t* const display, const DisplayMainView& initial_view) noexcept {
  if (display == nullptr || screen_ != nullptr) {
    return false;
  }

  lv_display_set_default(display);

  screen_ = lv_obj_create(nullptr);
  if (screen_ == nullptr) {
    return false;
  }
  make_plain(screen_);
  lv_obj_set_style_bg_color(screen_, color(ui::tokens::kCanvas), LV_PART_MAIN);
  lv_obj_set_style_bg_opa(screen_, LV_OPA_COVER, LV_PART_MAIN);
  lv_obj_remove_flag(screen_, LV_OBJ_FLAG_SCROLLABLE);

  overall_ = lv_label_create(screen_);
  factor_ = lv_label_create(screen_);
  action_ = lv_label_create(screen_);
  hardware_ = lv_label_create(screen_);
  if (overall_ == nullptr || factor_ == nullptr || action_ == nullptr || hardware_ == nullptr) {
    lv_obj_delete(screen_);
    screen_ = nullptr;
    return false;
  }
  configure_label(overall_, color(ui::tokens::kText), &lv_font_montserrat_40);
  lv_obj_set_pos(overall_, 9, 4);
  lv_obj_set_width(overall_, 136);

  configure_label(factor_, color(ui::tokens::kWarning), &lv_font_montserrat_18);
  lv_obj_set_pos(factor_, 148, 8);
  lv_obj_set_width(factor_, 163);
  lv_label_set_long_mode(factor_, LV_LABEL_LONG_WRAP);

  configure_label(action_, color(ui::tokens::kTextSecondary), &lv_font_montserrat_18);
  lv_obj_set_pos(action_, 9, 53);
  lv_obj_set_size(action_, 302, 42);
  lv_label_set_long_mode(action_, LV_LABEL_LONG_WRAP);

  configure_label(hardware_, color(ui::tokens::kFailure), &lv_font_montserrat_18);
  lv_obj_set_pos(hardware_, 9, 96);
  lv_obj_set_width(hardware_, 302);
  lv_label_set_long_mode(hardware_, LV_LABEL_LONG_CLIP);

  for (std::size_t index = 0U; index < cards_.size(); ++index) {
    if (!create_card(screen_, index)) {
      lv_obj_delete(screen_);
      screen_ = nullptr;
      return false;
    }
  }

  lv_screen_load(screen_);
  update(initial_view);
  return true;
}

bool DisplayUi::create_card(lv_obj_t* const screen, const std::size_t index) noexcept {
  CardObjects& objects = cards_[index];
  objects.panel = lv_obj_create(screen);
  if (objects.panel == nullptr) {
    return false;
  }
  make_plain(objects.panel);
  lv_obj_set_pos(objects.panel, kCardX[index], kCardY[index]);
  lv_obj_set_size(objects.panel, kCardWidth, kCardHeight);
  lv_obj_set_style_radius(objects.panel, 12, LV_PART_MAIN);
  lv_obj_set_style_bg_color(objects.panel, color(ui::tokens::kPanel), LV_PART_MAIN);
  lv_obj_set_style_bg_opa(objects.panel, LV_OPA_COVER, LV_PART_MAIN);
  lv_obj_set_style_border_width(objects.panel, 1, LV_PART_MAIN);
  lv_obj_set_style_border_color(objects.panel, color(ui::tokens::kChartGrid), LV_PART_MAIN);
  lv_obj_set_style_border_opa(objects.panel, LV_OPA_COVER, LV_PART_MAIN);
  lv_obj_remove_flag(objects.panel, LV_OBJ_FLAG_SCROLLABLE);

  objects.chart = lv_chart_create(objects.panel);
  if (objects.chart == nullptr) {
    return false;
  }
  make_plain(objects.chart);
  lv_obj_set_pos(objects.chart, 8, 28);
  lv_obj_set_size(objects.chart, kCardWidth - 16, kCardHeight - 34);
  lv_obj_set_style_bg_opa(objects.chart, LV_OPA_TRANSP, LV_PART_MAIN);
  lv_obj_set_style_line_width(objects.chart, 1, LV_PART_MAIN);
  lv_obj_set_style_line_color(objects.chart, color(ui::tokens::kChartGrid), LV_PART_MAIN);
  lv_obj_set_style_line_opa(objects.chart, LV_OPA_40, LV_PART_MAIN);
  lv_obj_set_style_line_width(objects.chart, 2, LV_PART_ITEMS);
  lv_obj_set_style_line_opa(objects.chart, LV_OPA_30, LV_PART_ITEMS);
  lv_obj_set_style_width(objects.chart, 0, LV_PART_INDICATOR);
  lv_obj_set_style_height(objects.chart, 0, LV_PART_INDICATOR);
  lv_chart_set_type(objects.chart, LV_CHART_TYPE_LINE);
  lv_chart_set_point_count(objects.chart, DisplayTrendSeries::kPointCapacity);
  lv_chart_set_axis_range(objects.chart, LV_CHART_AXIS_PRIMARY_Y, 0, 1000);
  lv_chart_set_div_line_count(objects.chart, 3, 0);
  for (std::size_t series = 0U; series < objects.chart_series.size(); ++series) {
    objects.chart_series[series] = lv_chart_add_series(
        objects.chart, series == 0U ? color(ui::tokens::kAccent) : color(ui::tokens::kSecondary),
        LV_CHART_AXIS_PRIMARY_Y);
    if (objects.chart_series[series] == nullptr) {
      return false;
    }
  }

  objects.title = lv_label_create(objects.panel);
  objects.icon = lv_image_create(objects.panel);
  objects.condition = lv_label_create(objects.panel);
  if (objects.title == nullptr || objects.icon == nullptr || objects.condition == nullptr) {
    return false;
  }
  configure_label(objects.title, color(ui::tokens::kTextSecondary), &lv_font_montserrat_18);
  lv_obj_set_pos(objects.title, 38, 5);
  lv_obj_set_pos(objects.icon, 9, 4);
  lv_image_set_src(objects.icon, kCardIcons[index]);
  lv_obj_set_style_image_recolor(objects.icon, color(ui::tokens::kTextSecondary), LV_PART_MAIN);
  lv_obj_set_style_image_recolor_opa(objects.icon, LV_OPA_COVER, LV_PART_MAIN);
  configure_label(objects.condition, color(ui::tokens::kMuted), &lv_font_montserrat_18);
  lv_obj_align(objects.condition, LV_ALIGN_TOP_RIGHT, -10, 5);

  for (std::size_t line = 0U; line < DisplaySummaryCard::kMetricCapacity; ++line) {
    objects.metric_labels[line] = lv_label_create(objects.panel);
    objects.metric_values[line] = lv_label_create(objects.panel);
    objects.metric_units[line] = lv_label_create(objects.panel);
    objects.metric_states[line] = lv_label_create(objects.panel);
    if (objects.metric_labels[line] == nullptr || objects.metric_values[line] == nullptr ||
        objects.metric_units[line] == nullptr || objects.metric_states[line] == nullptr) {
      return false;
    }
    configure_label(objects.metric_labels[line], color(ui::tokens::kTextSecondary),
                    &lv_font_montserrat_14);
    configure_label(objects.metric_values[line], color(ui::tokens::kText), &lv_font_montserrat_24);
    configure_label(objects.metric_units[line], color(ui::tokens::kMuted), &lv_font_montserrat_14);
    configure_label(objects.metric_states[line], color(ui::tokens::kMuted), &lv_font_montserrat_14);
  }
  return true;
}

void DisplayUi::update(const DisplayMainView& view) noexcept {
  if (screen_ == nullptr) {
    return;
  }
  view_ = view;
  lv_label_set_text_static(overall_, view_.overall.data());
  lv_label_set_text_static(factor_, view_.factor.data());
  lv_label_set_text_static(action_, view_.action.data());
  lv_label_set_text_static(hardware_, view_.hardware.data());
  lv_obj_set_style_text_color(overall_, tone_color(view_.overall_tone), LV_PART_MAIN);
  if (view_.has_hardware_alert) {
    lv_obj_remove_flag(hardware_, LV_OBJ_FLAG_HIDDEN);
  } else {
    lv_obj_add_flag(hardware_, LV_OBJ_FLAG_HIDDEN);
  }
  for (std::size_t index = 0U; index < cards_.size(); ++index) {
    update_card(index);
  }
}

void DisplayUi::update_card(const std::size_t index) noexcept {
  CardObjects& objects = cards_[index];
  const DisplaySummaryCard& card = view_.cards[index];
  if (!card.visible) {
    set_hidden(objects.panel, true);
    return;
  }
  set_hidden(objects.panel, false);
  lv_label_set_text_static(objects.title, card.title.data());
  lv_label_set_text_static(objects.condition, card.condition.data());
  const lv_color_t card_color = tone_color(card.tone);
  lv_obj_set_style_text_color(objects.condition, card_color, LV_PART_MAIN);
  set_hidden(objects.condition, std::string_view{card.condition.data()} == "GOOD");
  lv_obj_set_style_border_color(objects.panel, card_color, LV_PART_MAIN);
  lv_obj_set_style_border_width(objects.panel, card.attention ? 2 : 1, LV_PART_MAIN);
  update_card_trends(objects, card);
  update_card_metrics(objects, card);
}

void DisplayUi::update_card_trends(CardObjects& objects, const DisplaySummaryCard& card) noexcept {
  bool has_trend{};
  for (std::size_t series = 0U; series < card.trends.size(); ++series) {
    const DisplayTrendSeries& trend = card.trends[series];
    has_trend = has_trend || (trend.visible && trend.point_count > 0U);
    lv_chart_hide_series(objects.chart, objects.chart_series[series], !trend.visible);
    lv_chart_set_series_color(objects.chart, objects.chart_series[series], tone_color(trend.tone));
    for (std::size_t point = 0U; point < DisplayTrendSeries::kPointCapacity; ++point) {
      const std::int32_t value = point < trend.point_count && trend.points[point] >= 0
                                     ? trend.points[point]
                                     : LV_CHART_POINT_NONE;
      lv_chart_set_series_value_by_id(objects.chart, objects.chart_series[series], point, value);
    }
  }
  set_hidden(objects.chart, !has_trend);
  if (has_trend) {
    lv_chart_refresh(objects.chart);
  }
}

void DisplayUi::update_card_metrics(CardObjects& objects, const DisplaySummaryCard& card) noexcept {
  std::size_t visible_metric_count{};
  for (const DisplayMetricLine& metric : card.metrics) {
    visible_metric_count += metric.visible ? 1U : 0U;
  }
  std::size_t visible_metric_index{};
  for (std::size_t line = 0U; line < card.metrics.size(); ++line) {
    const DisplayMetricLine& metric = card.metrics[line];
    update_metric_line(objects, metric,
                       {.line = line,
                        .visible_count = visible_metric_count,
                        .visible_index = visible_metric_index});
    if (metric.visible) {
      ++visible_metric_index;
    }
  }
}

void DisplayUi::update_metric_line(CardObjects& objects, const DisplayMetricLine& metric,
                                   const MetricLayout layout) noexcept {
  const std::array<lv_obj_t*, 4> line_objects{
      objects.metric_labels[layout.line], objects.metric_values[layout.line],
      objects.metric_units[layout.line], objects.metric_states[layout.line]};
  for (lv_obj_t* const object : line_objects) {
    set_hidden(object, !metric.visible);
  }
  if (!metric.visible) {
    return;
  }
  lv_label_set_text_static(objects.metric_labels[layout.line], metric.label.data());
  lv_label_set_text_static(objects.metric_values[layout.line], metric.value.data());
  lv_label_set_text_static(objects.metric_units[layout.line], metric.unit.data());
  lv_label_set_text_static(objects.metric_states[layout.line], metric.state.data());
  lv_obj_set_style_text_color(objects.metric_states[layout.line], tone_color(metric.tone),
                              LV_PART_MAIN);

  if (layout.visible_count == 1U) {
    lv_obj_set_style_text_font(objects.metric_values[layout.line], &lv_font_montserrat_40,
                               LV_PART_MAIN);
    set_hidden(objects.metric_labels[layout.line], true);
    lv_obj_set_pos(objects.metric_values[layout.line], 10, 27);
    lv_obj_set_pos(objects.metric_units[layout.line], 116, 51);
    lv_obj_align(objects.metric_states[layout.line], LV_ALIGN_BOTTOM_RIGHT, -9, -5);
  } else {
    const std::int32_t column_x = layout.visible_index == 0U ? 10 : 159;
    lv_obj_set_style_text_font(objects.metric_values[layout.line], &lv_font_montserrat_24,
                               LV_PART_MAIN);
    lv_obj_set_pos(objects.metric_labels[layout.line], column_x, 30);
    lv_obj_set_pos(objects.metric_values[layout.line], column_x, 45);
    lv_obj_set_pos(objects.metric_units[layout.line], column_x + 69, 54);
    lv_obj_set_pos(objects.metric_states[layout.line], column_x, 67);
  }
  set_hidden(objects.metric_states[layout.line], std::string_view{metric.state.data()} == "LIVE");
}

}  // namespace enenra::presentation
