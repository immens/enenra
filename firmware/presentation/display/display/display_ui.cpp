#include "enenra/presentation/display_ui.h"

#include <array>
#include <cstdint>
#include <string_view>

#include "enenra/ui/design_tokens.h"
#include "enenra/ui/icons.h"

namespace enenra::presentation {
namespace {

constexpr std::int32_t kCardWidth = 304;
constexpr std::int32_t kMetricRowHeight = 64;
constexpr std::int32_t kCardHeaderHeight = 26;
constexpr std::array<const lv_image_dsc_t*, static_cast<std::size_t>(MetricGroup::count)>
    kCardIcons{&ui::icons::kMetricVoc24, &ui::icons::kMetricParticulate24,
               &ui::icons::kGroupComfort24, nullptr};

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
  if (object == nullptr) {
    return;
  }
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
  display_ = display;

  screen_ = create_root();
  if (screen_ == nullptr) {
    return false;
  }
  if (!create_main()) {
    return false;
  }
  create_position_cue();
  lv_screen_load(screen_);
  update(initial_view);
  return true;
}

bool DisplayUi::create_main() noexcept {
  overall_ = lv_label_create(screen_);
  factor_ = lv_label_create(screen_);
  action_ = lv_label_create(screen_);
  hardware_ = lv_label_create(screen_);
  if (overall_ == nullptr || factor_ == nullptr || action_ == nullptr || hardware_ == nullptr) {
    lv_obj_delete(screen_);
    screen_ = nullptr;
    return false;
  }
  configure_label(overall_, color(ui::tokens::kText), &lv_font_montserrat_24);
  lv_obj_set_pos(overall_, 9, 4);
  lv_obj_set_width(overall_, 302);

  configure_label(factor_, color(ui::tokens::kWarning), &lv_font_montserrat_14);
  lv_obj_set_pos(factor_, 9, 35);
  lv_obj_set_width(factor_, 302);
  lv_label_set_long_mode(factor_, LV_LABEL_LONG_CLIP);

  configure_label(action_, color(ui::tokens::kTextSecondary), &lv_font_montserrat_14);
  lv_obj_set_pos(action_, 9, 54);
  lv_obj_set_size(action_, 302, 34);
  lv_label_set_long_mode(action_, LV_LABEL_LONG_WRAP);

  configure_label(hardware_, color(ui::tokens::kFailure), &lv_font_montserrat_14);
  lv_obj_set_pos(hardware_, 9, 90);
  lv_obj_set_width(hardware_, 302);
  lv_label_set_long_mode(hardware_, LV_LABEL_LONG_CLIP);

  content_ = lv_obj_create(screen_);
  if (content_ == nullptr) {
    lv_obj_delete(screen_);
    screen_ = nullptr;
    return false;
  }
  make_plain(content_);
  lv_obj_set_pos(content_, 0, 110);
  lv_obj_set_size(content_, 320, 354);
  lv_obj_set_style_bg_opa(content_, LV_OPA_TRANSP, LV_PART_MAIN);
  lv_obj_set_style_pad_all(content_, 8, LV_PART_MAIN);
  lv_obj_set_style_pad_row(content_, 5, LV_PART_MAIN);
  lv_obj_set_flex_flow(content_, LV_FLEX_FLOW_COLUMN);
  lv_obj_set_scroll_dir(content_, LV_DIR_VER);
  lv_obj_set_scrollbar_mode(content_, LV_SCROLLBAR_MODE_AUTO);
  lv_obj_set_style_width(content_, 3, LV_PART_SCROLLBAR);
  lv_obj_set_style_bg_color(content_, color(ui::tokens::kMuted), LV_PART_SCROLLBAR);
  lv_obj_set_style_bg_opa(content_, LV_OPA_50, LV_PART_SCROLLBAR);

  for (std::size_t index = 0U; index < cards_.size(); ++index) {
    if (summary_group_capacity(static_cast<MetricGroup>(index)) > 0U &&
        !create_card(content_, index)) {
      lv_obj_delete(screen_);
      screen_ = nullptr;
      return false;
    }
  }

  return true;
}

lv_obj_t* DisplayUi::create_root() noexcept {
  lv_obj_t* root = lv_obj_create(nullptr);
  if (root == nullptr) {
    return nullptr;
  }
  make_plain(root);
  lv_obj_set_style_bg_color(root, color(ui::tokens::kCanvas), LV_PART_MAIN);
  lv_obj_set_style_bg_opa(root, LV_OPA_COVER, LV_PART_MAIN);
  lv_obj_remove_flag(root, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_add_event_cb(root, on_gesture, LV_EVENT_GESTURE, this);
  lv_obj_add_event_cb(root, on_loaded, LV_EVENT_SCREEN_LOADED, this);
  return root;
}

void DisplayUi::create_position_cue() noexcept {
  constexpr std::array<const char*, 4> positions{"*  .  .  .", ".  *  .  .", ".  .  *  .",
                                                 ".  .  .  *"};
  lv_obj_t* cue = lv_label_create(screen_);
  lv_label_set_text(cue, positions[static_cast<std::size_t>(page_)]);
  configure_label(cue, color(ui::tokens::kMuted), &lv_font_montserrat_14);
  lv_obj_align(cue, LV_ALIGN_BOTTOM_MID, 0, 0);
}

void DisplayUi::show_page(const DisplayPage page) noexcept {
  if (screen_ == nullptr || transitioning_) {
    return;
  }
  lv_obj_clean(screen_);
  populate_page(page);
}

void DisplayUi::populate_page(const DisplayPage page) noexcept {
  cards_.fill({});
  metric_objects_.fill({});
  if (page_ == DisplayPage::status) {
    diagnostics_view_ = nullptr;
  }
  page_ = page;
  if (page == DisplayPage::status) {
    if (!create_main()) {
      return;
    }
    update(view_);
  } else {
    diagnostics_.create(screen_, page, diagnostics_view_);
  }
  create_position_cue();
}

void DisplayUi::slide_to(const DisplayPage page, const bool forward) noexcept {
  if (transitioning_) {
    return;
  }
  lv_obj_t* next = create_root();
  if (next == nullptr) {
    return;
  }
  screen_ = next;
  populate_page(page);
  transitioning_ = true;
  lv_screen_load_anim(screen_,
                      forward ? LV_SCREEN_LOAD_ANIM_MOVE_LEFT : LV_SCREEN_LOAD_ANIM_MOVE_RIGHT,
                      250U, 0U, true);
}

void DisplayUi::on_loaded(lv_event_t* event) noexcept {
  static_cast<DisplayUi*>(lv_event_get_user_data(event))->transitioning_ = false;
}

void DisplayUi::on_gesture(lv_event_t* event) noexcept {
  auto& self = *static_cast<DisplayUi*>(lv_event_get_user_data(event));
  if (self.transitioning_ || (self.diagnostics_active() && self.diagnostics_.details_open())) {
    return;
  }
  lv_indev_t* input = lv_indev_active();
  if (input == nullptr) {
    return;
  }
  const auto direction = lv_indev_get_gesture_dir(input);
  if (direction != LV_DIR_LEFT && direction != LV_DIR_RIGHT) {
    return;
  }
  lv_indev_wait_release(input);
  const auto index = static_cast<unsigned>(self.page_);
  self.slide_to(static_cast<DisplayPage>((index + (direction == LV_DIR_LEFT ? 1U : 3U)) % 4U),
                direction == LV_DIR_LEFT);
}

void DisplayUi::update_diagnostics(const DisplayDiagnosticsView& view) noexcept {
  if (transitioning_) {
    return;
  }
  diagnostics_view_ = &view;
  if (diagnostics_active()) {
    diagnostics_.update(view);
  }
}

void DisplayUi::service() noexcept {
  if (!transitioning_ && diagnostics_active() &&
      lv_display_get_inactive_time(display_) >= 60'000U) {
    show_page(DisplayPage::status);
  }
}

bool DisplayUi::create_card(lv_obj_t* const screen, const std::size_t index) noexcept {
  CardObjects& objects = cards_[index];
  const auto group = static_cast<MetricGroup>(index);
  const auto lines = metric_objects(group);
  objects.panel = lv_obj_create(screen);
  if (objects.panel == nullptr) {
    return false;
  }
  make_plain(objects.panel);
  lv_obj_set_size(objects.panel, kCardWidth, kCardHeaderHeight + kMetricRowHeight);
  lv_obj_set_style_radius(objects.panel, 12, LV_PART_MAIN);
  lv_obj_set_style_bg_color(objects.panel, color(ui::tokens::kPanel), LV_PART_MAIN);
  lv_obj_set_style_bg_opa(objects.panel, LV_OPA_COVER, LV_PART_MAIN);
  lv_obj_set_style_border_width(objects.panel, 1, LV_PART_MAIN);
  lv_obj_set_style_border_color(objects.panel, color(ui::tokens::kChartGrid), LV_PART_MAIN);
  lv_obj_set_style_border_opa(objects.panel, LV_OPA_COVER, LV_PART_MAIN);
  lv_obj_remove_flag(objects.panel, LV_OBJ_FLAG_SCROLLABLE);

  if (group == MetricGroup::gases || group == MetricGroup::particles) {
    objects.chart = lv_chart_create(objects.panel);
    if (objects.chart == nullptr) {
      return false;
    }
    make_plain(objects.chart);
    lv_obj_set_pos(objects.chart, 8, 28);
    lv_obj_set_size(objects.chart, kCardWidth - 16, kMetricRowHeight - 8);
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
    for (std::size_t series = 0U; series < lines.size(); ++series) {
      lines[series].series = lv_chart_add_series(
          objects.chart, series == 0U ? color(ui::tokens::kAccent) : color(ui::tokens::kSecondary),
          LV_CHART_AXIS_PRIMARY_Y);
      if (lines[series].series == nullptr) {
        return false;
      }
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
  if (kCardIcons[index] != nullptr) {
    lv_image_set_src(objects.icon, kCardIcons[index]);
  } else {
    set_hidden(objects.icon, true);
  }
  lv_obj_set_style_image_recolor(objects.icon, color(ui::tokens::kTextSecondary), LV_PART_MAIN);
  lv_obj_set_style_image_recolor_opa(objects.icon, LV_OPA_COVER, LV_PART_MAIN);
  configure_label(objects.condition, color(ui::tokens::kMuted), &lv_font_montserrat_18);
  lv_obj_align(objects.condition, LV_ALIGN_TOP_RIGHT, -10, 5);

  for (std::size_t line = 0U; line < lines.size(); ++line) {
    lines[line].label = lv_label_create(objects.panel);
    lines[line].value = lv_label_create(objects.panel);
    lines[line].unit = lv_label_create(objects.panel);
    lines[line].state = lv_label_create(objects.panel);
    if (lines[line].label == nullptr || lines[line].value == nullptr ||
        lines[line].unit == nullptr || lines[line].state == nullptr) {
      return false;
    }
    configure_label(lines[line].label, color(ui::tokens::kTextSecondary), &lv_font_montserrat_14);
    configure_label(lines[line].value, color(ui::tokens::kText), &lv_font_montserrat_24);
    configure_label(lines[line].unit, color(ui::tokens::kMuted), &lv_font_montserrat_14);
    configure_label(lines[line].state, color(ui::tokens::kMuted), &lv_font_montserrat_14);
  }
  return true;
}

std::span<DisplayUi::MetricObjects> DisplayUi::metric_objects(const MetricGroup group) noexcept {
  return std::span{metric_objects_}.subspan(summary_group_offset(group),
                                            summary_group_capacity(group));
}

void DisplayUi::update(const DisplayMainView& view) noexcept {
  if (screen_ == nullptr || transitioning_) {
    return;
  }
  view_ = view;
  if (diagnostics_active()) {
    return;
  }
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
  if (objects.panel == nullptr) {
    return;
  }
  if (!card.visible) {
    set_hidden(objects.panel, true);
    return;
  }
  set_hidden(objects.panel, false);
  std::int32_t count{};
  for (const auto& metric : view_.metrics_for(card.group)) {
    count += metric.visible ? 1 : 0;
  }
  const auto height = kCardHeaderHeight + (((count + 1) / 2) * kMetricRowHeight);
  lv_obj_set_height(objects.panel, height);
  if (objects.chart != nullptr) {
    lv_obj_set_height(objects.chart, height - 34);
  }
  lv_label_set_text_static(objects.title, card.title.data());
  lv_label_set_text_static(objects.condition, card.condition.data());
  const lv_color_t card_color = tone_color(card.tone);
  lv_obj_set_style_text_color(objects.condition, card_color, LV_PART_MAIN);
  set_hidden(objects.condition,
             std::string_view{card.condition.data()} == "GOOD" || card.condition[0] == '\0');
  lv_obj_set_style_border_color(objects.panel, card_color, LV_PART_MAIN);
  lv_obj_set_style_border_width(objects.panel, card.attention ? 2 : 1, LV_PART_MAIN);
  update_card_trends(objects, metric_objects(card.group), view_.trends_for(card.group));
  update_card_metrics(metric_objects(card.group), view_.metrics_for(card.group));
}

void DisplayUi::update_card_trends(CardObjects& objects,
                                   const std::span<MetricObjects> metric_objects,
                                   const std::span<const DisplayTrendSeries> trends) noexcept {
  if (objects.chart == nullptr) {
    return;
  }
  bool has_trend{};
  for (std::size_t series = 0U; series < trends.size(); ++series) {
    if (metric_objects[series].series == nullptr) {
      continue;
    }
    const DisplayTrendSeries& trend = trends[series];
    has_trend = has_trend || (trend.visible && trend.point_count > 0U);
    lv_chart_hide_series(objects.chart, metric_objects[series].series, !trend.visible);
    lv_chart_set_series_color(objects.chart, metric_objects[series].series, tone_color(trend.tone));
    for (std::size_t point = 0U; point < DisplayTrendSeries::kPointCapacity; ++point) {
      const std::int32_t value = point < trend.point_count && trend.points[point] >= 0
                                     ? trend.points[point]
                                     : LV_CHART_POINT_NONE;
      lv_chart_set_series_value_by_id(objects.chart, metric_objects[series].series, point, value);
    }
  }
  set_hidden(objects.chart, !has_trend);
  if (has_trend) {
    lv_chart_refresh(objects.chart);
  }
}

void DisplayUi::update_card_metrics(const std::span<MetricObjects> metric_objects,
                                    const std::span<const DisplayMetricLine> metrics) noexcept {
  std::size_t visible_metric_count{};
  for (const DisplayMetricLine& metric : metrics) {
    visible_metric_count += metric.visible ? 1U : 0U;
  }
  std::size_t visible_metric_index{};
  for (std::size_t line = 0U; line < metrics.size(); ++line) {
    const DisplayMetricLine& metric = metrics[line];
    update_metric_line(
        metric_objects[line], metric,
        {.visible_count = visible_metric_count, .visible_index = visible_metric_index});
    if (metric.visible) {
      ++visible_metric_index;
    }
  }
}

void DisplayUi::update_metric_line(MetricObjects& objects, const DisplayMetricLine& metric,
                                   const MetricLayout layout) noexcept {
  const std::array<lv_obj_t*, 4> line_objects{objects.label, objects.value, objects.unit,
                                              objects.state};
  for (lv_obj_t* const object : line_objects) {
    set_hidden(object, !metric.visible);
  }
  if (!metric.visible) {
    return;
  }
  lv_label_set_text_static(objects.label, metric.label.data());
  lv_label_set_text_static(objects.value, metric.value.data());
  lv_label_set_text_static(objects.unit, metric.unit.data());
  lv_label_set_text_static(objects.state, metric.state.data());
  lv_obj_set_style_text_color(objects.state, tone_color(metric.tone), LV_PART_MAIN);

  const auto column_width = layout.visible_count == 1U ? 284 : 140;
  const auto column_x = layout.visible_count == 1U
                            ? 10
                            : 10 + (static_cast<std::int32_t>(layout.visible_index % 2U) * 149);
  const auto row_y = static_cast<std::int32_t>(layout.visible_index / 2U) * kMetricRowHeight;
  lv_obj_set_pos(objects.label, column_x, 28 + row_y);
  lv_obj_set_width(objects.label, column_width - 50);
  lv_label_set_long_mode(objects.label, LV_LABEL_LONG_CLIP);
  lv_obj_set_pos(objects.value, column_x, 44 + row_y);
  lv_obj_set_width(objects.value, column_width);
  lv_label_set_long_mode(objects.value, LV_LABEL_LONG_CLIP);
  lv_obj_set_pos(objects.unit, column_x + column_width - 50, 28 + row_y);
  lv_obj_set_width(objects.unit, 50);
  lv_label_set_long_mode(objects.unit, LV_LABEL_LONG_CLIP);
  lv_obj_set_style_text_align(objects.unit, LV_TEXT_ALIGN_RIGHT, LV_PART_MAIN);
  lv_obj_set_pos(objects.state, column_x, 70 + row_y);
  lv_obj_set_width(objects.state, column_width);
  lv_label_set_long_mode(objects.state, LV_LABEL_LONG_CLIP);
  set_hidden(objects.state, std::string_view{metric.state.data()} == "LIVE");
}

}  // namespace enenra::presentation
