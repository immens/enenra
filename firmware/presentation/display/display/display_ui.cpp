#include "enenra/presentation/display_ui.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <string_view>

#include "enenra/ui/design_tokens.h"
#include "enenra/ui/icons.h"

namespace enenra::presentation {
namespace {

constexpr std::int32_t kCardWidth = 304;
constexpr std::int32_t kMetricRowHeight = 61;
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

template <std::size_t Capacity>
void update_label(lv_obj_t* const label, DisplayText<Capacity>& current,
                  const DisplayText<Capacity>& next) noexcept {
  // LVGL borrows the GUI-owned buffer and must be notified when its bytes change in place.
  if (current != next || lv_label_get_text(label) != current.data()) {
    current = next;
    lv_label_set_text_static(label, current.data());
  }
}

void update_text_color(lv_obj_t* const label, const lv_color_t text_color) noexcept {
  if (!lv_color_eq(lv_obj_get_style_text_color(label, LV_PART_MAIN), text_color)) {
    lv_obj_set_style_text_color(label, text_color, LV_PART_MAIN);
  }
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
  lv_obj_remove_flag(content_, LV_OBJ_FLAG_SCROLLABLE);

  for (std::size_t index = 0U; index < cards_.size(); ++index) {
    if (summary_group_capacity(static_cast<MetricGroup>(index)) > 0U &&
        !create_card(content_, index)) {
      lv_obj_delete(screen_);
      screen_ = nullptr;
      return false;
    }
  }

  recovery_ = lv_button_create(screen_);
  make_plain(recovery_);
  lv_obj_set_style_bg_color(recovery_, color(ui::tokens::kRaised), LV_PART_MAIN);
  lv_obj_set_style_bg_opa(recovery_, LV_OPA_COVER, LV_PART_MAIN);
  lv_obj_set_style_radius(recovery_, 10, LV_PART_MAIN);
  lv_obj_set_size(recovery_, 300, 62);
  lv_obj_set_pos(recovery_, 10, 116);
  auto* recovery_label = lv_label_create(recovery_);
  configure_label(recovery_label, color(ui::tokens::kText), &lv_font_montserrat_18);
  lv_label_set_text_static(recovery_label, "Storage recovery");
  lv_obj_align(recovery_label, LV_ALIGN_LEFT_MID, 12, 0);
  lv_obj_add_event_cb(recovery_, open_recovery, LV_EVENT_CLICKED, this);
  set_hidden(recovery_, true);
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
  return root;
}

void DisplayUi::create_position_cue() noexcept {
  constexpr std::array<std::int32_t, 4> offsets{-16, -5, 6, 17};
  for (std::size_t index = 0; index < offsets.size(); ++index) {
    const bool active = index == static_cast<std::size_t>(page_);
    const std::int32_t diameter = active ? 7 : 4;
    auto* dot = lv_obj_create(screen_);
    make_plain(dot);
    lv_obj_remove_flag(dot, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_remove_flag(dot, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_size(dot, diameter, diameter);
    lv_obj_set_style_radius(dot, LV_RADIUS_CIRCLE, LV_PART_MAIN);
    lv_obj_set_style_bg_color(dot, color(active ? ui::tokens::kAccent : ui::tokens::kMuted),
                              LV_PART_MAIN);
    lv_obj_set_style_bg_opa(dot, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_align(dot, LV_ALIGN_BOTTOM_MID, offsets[index], active ? -4 : -6);
  }
}

void DisplayUi::show_page(const DisplayPage page) noexcept {
  if (screen_ == nullptr) {
    return;
  }
  lv_obj_clean(screen_);
  populate_page(page);
}

void DisplayUi::populate_page(const DisplayPage page) noexcept {
  cards_.fill({});
  metric_objects_.fill({});
  if (page_ == DisplayPage::status && view_.has_model) {
    diagnostics_view_ = nullptr;
  }
  page_ = page;
  if (page == DisplayPage::status) {
    if (!create_main()) {
      return;
    }
    update(view_);
  } else {
    diagnostics_.create(screen_, page, diagnostics_view_, bootstrap_);
  }
  create_position_cue();
}

void DisplayUi::on_gesture(lv_event_t* event) noexcept {
  auto& self = *static_cast<DisplayUi*>(lv_event_get_user_data(event));
  lv_indev_t* input = lv_indev_active();
  if (input == nullptr) {
    return;
  }
  const auto direction = lv_indev_get_gesture_dir(input);
  if (direction != LV_DIR_LEFT && direction != LV_DIR_RIGHT) {
    return;
  }
  lv_indev_wait_release(input);
  if (self.diagnostics_active() && self.diagnostics_.details_open()) {
    return;
  }
  const auto index = static_cast<unsigned>(self.page_);
  self.show_page(static_cast<DisplayPage>((index + (direction == LV_DIR_LEFT ? 1U : 3U)) % 4U));
}

void DisplayUi::update_diagnostics(const DisplayDiagnosticsView& view) noexcept {
  diagnostics_view_ = &view;
  if (diagnostics_active()) {
    diagnostics_.update(view);
  } else if (!view_.has_model) {
    update(view_);
  }
}

void DisplayUi::update_bootstrap(const DisplayBootstrapView& view) noexcept {
  if (bootstrap_ == view) {
    return;
  }
  bootstrap_ = view;
  if (page_ == DisplayPage::network) {
    diagnostics_.refresh_bootstrap();
  }
}

void DisplayUi::service() noexcept {
  if (!diagnostics_active()) {
    return;
  }
  if (diagnostics_.idle_return_blocked()) {
    lv_display_trigger_activity(display_);
    return;
  }
  for (auto* input = lv_indev_get_next(nullptr); input != nullptr;
       input = lv_indev_get_next(input)) {
    if (lv_indev_get_display(input) == display_ &&
        lv_indev_get_type(input) == LV_INDEV_TYPE_POINTER &&
        lv_indev_get_state(input) == LV_INDEV_STATE_PRESSED) {
      lv_display_trigger_activity(display_);
      return;
    }
  }
  if (lv_display_get_inactive_time(display_) >= 60'000U) {
    show_page(DisplayPage::status);
  }
}

void DisplayUi::open_recovery(lv_event_t* const event) noexcept {
  auto& self = *static_cast<DisplayUi*>(lv_event_get_user_data(event));
  self.show_page(DisplayPage::system);
  self.diagnostics_.open_storage_recovery();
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
  lv_obj_remove_flag(objects.panel, LV_OBJ_FLAG_CLICKABLE);

  if (group == MetricGroup::gases) {
    objects.trend_period = lv_label_create(objects.panel);
    configure_label(objects.trend_period, color(ui::tokens::kMuted), &lv_font_montserrat_14);
    lv_label_set_text_static(objects.trend_period, "Last 3 h");
    lv_obj_set_pos(objects.trend_period, 110, 8);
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
    if (group == MetricGroup::gases || group == MetricGroup::particles) {
      auto* chart = lv_chart_create(objects.panel);
      if (chart == nullptr) {
        return false;
      }
      lines[line].chart = chart;
      make_plain(chart);
      set_hidden(chart, true);
      lv_obj_remove_flag(chart, LV_OBJ_FLAG_CLICKABLE);
      lv_obj_remove_flag(chart, LV_OBJ_FLAG_SCROLLABLE);
      lv_obj_set_style_bg_opa(chart, LV_OPA_TRANSP, LV_PART_MAIN);
      lv_obj_set_style_line_width(chart, 2, LV_PART_ITEMS);
      lv_obj_set_style_line_opa(chart, LV_OPA_40, LV_PART_ITEMS);
      lv_obj_set_style_width(chart, 0, LV_PART_INDICATOR);
      lv_obj_set_style_height(chart, 0, LV_PART_INDICATOR);
      lv_chart_set_point_count(chart, DisplayTrendSeries::kPointCapacity);
      lv_chart_set_axis_range(chart, LV_CHART_AXIS_PRIMARY_Y, 0, 1000);
      lv_chart_set_div_line_count(chart, 0, 0);
      lines[line].series =
          lv_chart_add_series(chart, color(ui::tokens::kAccent), LV_CHART_AXIS_PRIMARY_Y);
      if (lines[line].series == nullptr) {
        return false;
      }
    }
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
    lv_label_set_long_mode(lines[line].label, LV_LABEL_LONG_CLIP);
    lv_label_set_long_mode(lines[line].value, LV_LABEL_LONG_CLIP);
    lv_label_set_long_mode(lines[line].unit, LV_LABEL_LONG_CLIP);
    lv_label_set_long_mode(lines[line].state, LV_LABEL_LONG_CLIP);
    lv_obj_set_style_text_align(lines[line].unit, LV_TEXT_ALIGN_RIGHT, LV_PART_MAIN);
  }
  return true;
}

std::span<DisplayUi::MetricObjects> DisplayUi::metric_objects(const MetricGroup group) noexcept {
  return std::span{metric_objects_}.subspan(summary_group_offset(group),
                                            summary_group_capacity(group));
}

void DisplayUi::update(const DisplayMainView& view) noexcept {
  if (screen_ == nullptr) {
    return;
  }
  if (diagnostics_active()) {
    view_ = view;
    return;
  }
  for (std::size_t index = 0U; index < metric_objects_.size(); ++index) {
    auto& objects = metric_objects_[index];
    if (objects.label == nullptr) {
      continue;
    }
    const auto& metric = view.metric_lines[index];
    auto& previous = view_.metric_lines[index];
    update_label(objects.label, previous.label, metric.label);
    update_label(objects.value, previous.value, metric.value);
    update_label(objects.unit, previous.unit, metric.unit);
    update_label(objects.state, previous.state, metric.state);
    if (objects.chart == nullptr) {
      continue;
    }
    const auto& trend = view.trend_series[index];
    if (!metric.visible || !trend.visible) {
      set_hidden(objects.chart, true);
    } else if (lv_obj_has_flag(objects.chart, LV_OBJ_FLAG_HIDDEN) ||
               trend != view_.trend_series[index]) {
      update_trend(objects, trend);
    }
  }
  const bool storage_blocked = !view.has_model && diagnostics_view_ != nullptr &&
                               diagnostics_view_->storage_blocker[0] != '\0';
  set_hidden(recovery_, !storage_blocked);
  if (storage_blocked) {
    static constexpr char kStorageUnavailable[] = "Storage unavailable";
    static constexpr char kMeasurementsUnavailable[] = "MEASUREMENTS UNAVAILABLE";
    if (lv_label_get_text(overall_) != kStorageUnavailable) {
      lv_label_set_text_static(overall_, kStorageUnavailable);
    }
    if (lv_label_get_text(factor_) != kMeasurementsUnavailable) {
      lv_label_set_text_static(factor_, kMeasurementsUnavailable);
    }
    update_text_color(overall_, color(ui::tokens::kWarning));
    if (std::string_view{lv_label_get_text(action_)} != diagnostics_view_->storage_blocker.data()) {
      lv_label_set_text(action_, diagnostics_view_->storage_blocker.data());
    }
  } else {
    update_label(overall_, view_.overall, view.overall);
    update_label(factor_, view_.factor, view.factor);
    update_label(action_, view_.action, view.action);
    update_text_color(overall_, tone_color(view.overall_tone));
  }
  update_label(hardware_, view_.hardware, view.hardware);
  set_hidden(hardware_, !view.has_hardware_alert);
  for (std::size_t index = 0U; index < cards_.size(); ++index) {
    update_card(index, view);
  }
  view_ = view;
}

void DisplayUi::update_card(const std::size_t index, const DisplayMainView& view) noexcept {
  CardObjects& objects = cards_[index];
  if (objects.panel == nullptr) {
    return;
  }
  const auto& card = view.cards[index];
  auto& previous = view_.cards[index];
  update_label(objects.title, previous.title, card.title);
  update_label(objects.condition, previous.condition, card.condition);
  if (!card.visible) {
    set_hidden(objects.panel, true);
    return;
  }
  set_hidden(objects.panel, false);
  std::int32_t count{};
  for (const auto& metric : view.metrics_for(card.group)) {
    count += metric.visible ? 1 : 0;
  }
  const auto height = kCardHeaderHeight + (((count + 1) / 2) * kMetricRowHeight);
  lv_obj_set_height(objects.panel, height);
  const lv_color_t card_color = tone_color(card.tone);
  update_text_color(objects.condition, card_color);
  set_hidden(objects.condition,
             std::string_view{card.condition.data()} == "GOOD" || card.condition[0] == '\0');
  if (!lv_color_eq(lv_obj_get_style_border_color(objects.panel, LV_PART_MAIN), card_color)) {
    lv_obj_set_style_border_color(objects.panel, card_color, LV_PART_MAIN);
  }
  const std::int32_t border_width = card.attention ? 2 : 1;
  if (lv_obj_get_style_border_width(objects.panel, LV_PART_MAIN) != border_width) {
    lv_obj_set_style_border_width(objects.panel, border_width, LV_PART_MAIN);
  }
  const auto trends = view.trends_for(card.group);
  update_card_metrics(metric_objects(card.group), view.metrics_for(card.group));
  set_hidden(objects.trend_period, std::none_of(trends.begin(), trends.end(),
                                                [](const auto& trend) { return trend.visible; }));
}

void DisplayUi::update_trend(MetricObjects& objects, const DisplayTrendSeries& trend) noexcept {
  set_hidden(objects.chart, false);
  lv_chart_set_series_color(objects.chart, objects.series, tone_color(trend.tone));
  lv_obj_set_style_line_dash_width(objects.chart, trend.accuracy_limited ? 3 : 0, LV_PART_ITEMS);
  lv_obj_set_style_line_dash_gap(objects.chart, trend.accuracy_limited ? 3 : 0, LV_PART_ITEMS);
  for (std::size_t point = 0U; point < DisplayTrendSeries::kPointCapacity; ++point) {
    const std::int32_t value = trend.points[point] >= 0 ? trend.points[point] : LV_CHART_POINT_NONE;
    lv_chart_set_series_value_by_id(objects.chart, objects.series, point, value);
  }
  lv_chart_refresh(objects.chart);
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
  const std::array<lv_obj_t*, 3> line_objects{objects.label, objects.value, objects.unit};
  for (lv_obj_t* const object : line_objects) {
    set_hidden(object, !metric.visible);
  }
  set_hidden(objects.state, !metric.visible || std::string_view{metric.state.data()} == "LIVE");
  if (!metric.visible) {
    return;
  }
  update_text_color(objects.state, tone_color(metric.tone));

  const auto column_width = layout.visible_count == 1U ? 284 : 140;
  const auto column_x = layout.visible_count == 1U
                            ? 10
                            : 10 + (static_cast<std::int32_t>(layout.visible_index % 2U) * 149);
  const auto row_y = static_cast<std::int32_t>(layout.visible_index / 2U) * kMetricRowHeight;
  if (objects.chart != nullptr) {
    lv_obj_set_pos(objects.chart, column_x, 53 + row_y);
    lv_obj_set_size(objects.chart, column_width, 28);
  }
  lv_obj_set_pos(objects.label, column_x, 28 + row_y);
  lv_obj_set_width(objects.label, column_width - 50);
  lv_obj_set_pos(objects.value, column_x, 44 + row_y);
  lv_obj_set_width(objects.value, column_width);
  lv_obj_set_pos(objects.unit, column_x + column_width - 50, 28 + row_y);
  lv_obj_set_width(objects.unit, 50);
  lv_obj_set_pos(objects.state, column_x, 69 + row_y);
  lv_obj_set_width(objects.state, column_width);
}

}  // namespace enenra::presentation
