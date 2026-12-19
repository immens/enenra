#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdio>
#include <string_view>

#include "SDL2/SDL.h"
#include "diagnostics_fixture.h"
#include "enenra/presentation/display_ui.h"
#include "enenra/ui/design_tokens.h"
#include "lvgl.h"

namespace {

using enenra::presentation::DisplayMainView;
using enenra::presentation::DisplayMetricLine;
using enenra::presentation::DisplayQualityMark;
using enenra::presentation::DisplaySummaryCard;
using enenra::presentation::DisplayText;
using enenra::presentation::DisplayTone;
using enenra::presentation::DisplayTrendSeries;
using enenra::presentation::MetricGroup;

constexpr std::int32_t kWidth = 320;
constexpr std::int32_t kHeight = 480;
constexpr std::uint32_t kMinimumDelayMs = 1;
constexpr std::uint32_t kMaximumDelayMs = 16;

struct Arguments {
  std::string_view scenario{"valid"};
  std::string_view page{"status"};
  const char* screenshot{};
  bool smoke{};
  bool valid{true};
};

template <std::size_t Capacity>
void text(DisplayText<Capacity>& output, const char* const value) {
  static_cast<void>(std::snprintf(output.data(), output.size(), "%s", value));
}

void metric(DisplayMetricLine& output, const char* const label, const char* const value,
            const char* const unit, const char* const state,
            const DisplayTone tone = DisplayTone::good) {
  text(output.label, label);
  text(output.value, value);
  text(output.unit, unit);
  text(output.state, state);
  output.tone = tone;
  output.visible = true;
}

void trend(DisplayTrendSeries& output, const std::array<std::int16_t, 12>& pattern,
           const DisplayTone tone) {
  output.visible = true;
  output.tone = tone;
  for (std::size_t index = 0U; index < output.points.size(); ++index) {
    output.points[index] = pattern[index % pattern.size()];
  }
}

void card(DisplaySummaryCard& output, const MetricGroup group, const char* const title,
          const char* const condition, const DisplayTone tone) {
  output.group = group;
  text(output.title, title);
  text(output.condition, condition);
  output.tone = tone;
  output.visible = true;
}

[[nodiscard]] DisplayMainView valid_fixture() {
  DisplayMainView view{};
  view.has_model = true;
  view.overall_tone = DisplayTone::fair;
  text(view.overall, "Fair");
  text(view.factor, "High humidity");
  text(view.bar.clock, "18:42");
  view.bar.network = enenra::presentation::DisplayNetwork::connected;
  text(view.bar.temperature, "-4°C");
  view.bar.condition = enenra::weather::WeatherCondition::cloudy;

  card(view.cards[0], MetricGroup::gases, "Gases", "Good", DisplayTone::good);
  metric(view.metrics_for(static_cast<MetricGroup>(0))[0], "CO2", "642", "ppm", "LIVE");
  metric(view.metrics_for(static_cast<MetricGroup>(0))[1], "VOC", "93", "index", "LIVE");
  metric(view.metrics_for(static_cast<MetricGroup>(0))[2], "NOx", "11", "index", "LIVE");
  metric(view.metrics_for(static_cast<MetricGroup>(0))[3], "HCHO", "12.3", "ppb", "LIVE");
  trend(view.trends_for(static_cast<MetricGroup>(0))[0],
        {290, 310, 360, 410, 520, 590, 560, 510, 470, 430, 390, 360}, DisplayTone::good);
  trend(view.trends_for(static_cast<MetricGroup>(0))[1],
        {320, 350, 390, 440, 480, 510, 470, 430, 400, 370, 350, 340}, DisplayTone::good);
  view.trends_for(MetricGroup::gases)[1].points[11] = DisplayTrendSeries::kGap;
  view.trends_for(MetricGroup::gases)[1].accuracy_limited = true;
  trend(view.trends_for(MetricGroup::gases)[2],
        {240, 260, 250, 280, 290, 280, 275, 300, 290, 285, 290, 280}, DisplayTone::good);
  trend(view.trends_for(MetricGroup::gases)[3],
        {750, 690, 710, 650, 645, 600, 580, 540, 560, 515, 520, 510}, DisplayTone::good);
  card(view.cards[1], MetricGroup::particles, "Particles", "Good", DisplayTone::good);
  metric(view.metrics_for(static_cast<MetricGroup>(1))[0], "PM2.5", "8.4", "ug/m3", "LIVE");
  metric(view.metrics_for(static_cast<MetricGroup>(1))[1], "PM10", "11.2", "ug/m3", "LIVE");
  trend(view.trends_for(static_cast<MetricGroup>(1))[0],
        {180, 190, 210, 250, 390, 610, 420, 300, 260, 230, 210, 200}, DisplayTone::good);
  trend(view.trends_for(static_cast<MetricGroup>(1))[1],
        {230, 250, 280, 320, 450, 690, 500, 380, 330, 290, 270, 250}, DisplayTone::good);
  card(view.cards[2], MetricGroup::microclimate, "Microclimate", "Fair", DisplayTone::fair);
  metric(view.metrics_for(static_cast<MetricGroup>(2))[0], "TEMP", "24.6", "C", "LIVE");
  metric(view.metrics_for(static_cast<MetricGroup>(2))[1], "HUMIDITY", "63.4", "%", "LIVE",
         DisplayTone::fair);
  view.metrics_for(MetricGroup::microclimate)[1].emphasis = DisplayTone::fair;
  return view;
}

[[nodiscard]] lv_obj_t* first_gas_chart() {
  const auto* content = lv_obj_get_child_by_type(lv_screen_active(), 0, &lv_obj_class);
  const auto* gases = lv_obj_get_child_by_type(content, 0, &lv_obj_class);
  return lv_obj_get_child_by_type(gases, 0, &lv_chart_class);
}

[[nodiscard]] bool verify_stable_reading(enenra::presentation::DisplayUi& ui,
                                         DisplayMainView view) {
  const auto* content = lv_obj_get_child_by_type(lv_screen_active(), 0, &lv_obj_class);
  const auto* gases = lv_obj_get_child_by_type(content, 0, &lv_obj_class);
  const auto* quality = lv_obj_get_child_by_type(gases, 1, &lv_image_class);
  const auto* label = lv_obj_get_child_by_type(gases, 3, &lv_label_class);
  const auto* value = lv_obj_get_child_by_type(gases, 4, &lv_label_class);
  const auto* age = lv_obj_get_child_by_type(gases, 6, &lv_label_class);
  const auto has_color = [](const lv_obj_t* object, std::uint32_t color) {
    return lv_color_eq(lv_obj_get_style_text_color(object, LV_PART_MAIN), lv_color_hex(color));
  };
  namespace tokens = enenra::ui::tokens;
  auto& metric = view.metrics_for(MetricGroup::gases)[0];
  metric.quality_mark = DisplayQualityMark::limited;
  metric.emphasis = DisplayTone::fair;
  text(metric.value, "111");
  ui.update(view);
  lv_obj_update_layout(lv_screen_active());
  const auto mark_x = lv_obj_get_x(quality);
  const auto mark_y = lv_obj_get_y(quality);
  if (!has_color(label, tokens::kWarning) || !has_color(value, tokens::kText)) {
    return false;
  }
  const auto value_x = lv_obj_get_x(value);
  const auto* font = lv_obj_get_style_text_font(value, LV_PART_MAIN);
  lv_point_t first{};
  lv_text_get_size(&first, metric.value.data(), font, 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
  metric.emphasis = DisplayTone::neutral;
  metric.quality_mark = DisplayQualityMark::stale;
  text(metric.value, "--");
  lv_point_t placeholder{};
  lv_text_get_size(&placeholder, "--", font, 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
  for (const auto* elapsed : {"19s", "59m", "1h", "9999h+"}) {
    text(metric.state, elapsed);
    ui.update(view);
    lv_obj_update_layout(lv_screen_active());
    lv_point_t size{};
    lv_text_get_size(&size, lv_label_get_text(age), lv_obj_get_style_text_font(age, LV_PART_MAIN),
                     0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
    if (lv_obj_is_hidden(age) || lv_obj_is_hidden(quality) || mark_x != lv_obj_get_x(quality) ||
        mark_y != lv_obj_get_y(quality) || !has_color(label, tokens::kTextSecondary) ||
        lv_obj_get_x(age) + lv_obj_get_width(age) >= mark_x ||
        size.x + placeholder.x >= lv_obj_get_width(age)) {
      return false;
    }
  }
  metric.quality_mark = DisplayQualityMark::warming;
  text(metric.label, "eCO2");
  text(metric.value, "888");
  ui.update(view);
  lv_obj_update_layout(lv_screen_active());
  lv_point_t second{};
  lv_text_get_size(&second, metric.value.data(), font, 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
  return lv_obj_is_hidden(age) && !lv_obj_is_hidden(quality) && mark_x == lv_obj_get_x(quality) &&
         value_x == lv_obj_get_x(value) && first.x == second.x &&
         mark_x - value_x - lv_obj_get_width(value) >= 8;
}

[[nodiscard]] bool verify_trend_updates(enenra::presentation::DisplayUi& ui, DisplayMainView view) {
  const auto* chart = first_gas_chart();
  auto* points = lv_chart_get_series_y_array(chart, lv_chart_get_series_next(chart, nullptr));
  auto& metric = view.metrics_for(MetricGroup::gases).front();
  auto& trend = view.trends_for(MetricGroup::gases).front();
  constexpr auto last_point = DisplayTrendSeries::kPointCapacity - 1U;
  if (points[last_point] != trend.points.back()) {
    return false;
  }
  // A probe in the LVGL buffer detects point writes even when their values would be identical.
  points[last_point] = 123;
  text(metric.value, "643");
  ui.update(view);
  if (points[last_point] != 123) {
    return false;
  }
  trend.points.back() = 610;
  ui.update(view);
  if (points[last_point] != 610) {
    return false;
  }
  metric.visible = false;
  ui.update(view);
  if (!lv_obj_is_hidden(chart)) {
    return false;
  }
  trend.points.back() = 615;
  ui.update(view);
  metric.visible = true;
  ui.update(view);
  if (lv_obj_is_hidden(chart) || points[last_point] != 615) {
    return false;
  }
  ui.show_page(enenra::presentation::DisplayPage::system);
  trend.points.back() = 620;
  ui.update(view);
  ui.show_page(enenra::presentation::DisplayPage::status);
  chart = first_gas_chart();
  points = lv_chart_get_series_y_array(chart, lv_chart_get_series_next(chart, nullptr));
  return !lv_obj_is_hidden(chart) && points[last_point] == 620;
}

void apply_scenario(DisplayMainView& view, const std::string_view scenario) {
  if (scenario == "valid") {
    return;
  }
  if (scenario == "starting" || scenario == "storage-fault") {
    view = {};
    text(view.overall, "Starting");
    text(view.factor, "Waiting for data");
    view.overall_tone = DisplayTone::progress;
    return;
  }
  if (scenario == "sparse") {
    view.cards[1].visible = false;
    view.cards[2].visible = false;
    for (std::size_t index = 1; index < view.metrics_for(static_cast<MetricGroup>(0)).size();
         ++index) {
      view.metrics_for(static_cast<MetricGroup>(0))[index].visible = false;
      view.trends_for(static_cast<MetricGroup>(0))[index].visible = false;
    }
    return;
  }
  if (scenario == "warming") {
    text(view.overall, "Warming");
    text(view.factor, "VOC learning");
    text(view.bar.temperature, "-42°C");
    view.bar.condition = enenra::weather::WeatherCondition::snow;
    view.overall_tone = DisplayTone::progress;
    text(view.cards[0].condition, "WARMING");
    view.metrics_for(MetricGroup::microclimate)[1].emphasis = DisplayTone::neutral;
    view.trends_for(MetricGroup::gases)[1].tone = DisplayTone::neutral;
    view.cards[0].tone = DisplayTone::progress;
    text(view.metrics_for(static_cast<MetricGroup>(0))[1].state, "WARMING");
    view.metrics_for(MetricGroup::gases)[1].quality_mark = DisplayQualityMark::warming;
    view.metrics_for(static_cast<MetricGroup>(0))[1].tone = DisplayTone::progress;
    return;
  }
  if (scenario == "degraded") {
    text(view.factor, "High formaldehyde");
    text(view.bar.temperature, "35°C");
    view.bar.condition = enenra::weather::WeatherCondition::clear;
    text(view.metrics_for(MetricGroup::gases)[3].value, "46.8");
    text(view.overall, "Poor");
    view.overall_tone = DisplayTone::poor;
    text(view.cards[0].condition, "Poor");
    view.cards[0].tone = DisplayTone::poor;
    view.metrics_for(MetricGroup::gases)[3].emphasis = DisplayTone::poor;
    view.trends_for(MetricGroup::gases)[3].tone = DisplayTone::poor;
    view.metrics_for(MetricGroup::microclimate)[1].emphasis = DisplayTone::neutral;
    text(view.metrics_for(MetricGroup::microclimate)[1].value, "42.5");
    view.cards[2].tone = DisplayTone::good;
    text(view.metrics_for(static_cast<MetricGroup>(1))[0].state, "LIMITED");
    view.metrics_for(static_cast<MetricGroup>(1))[0].tone = DisplayTone::warning;
    view.metrics_for(MetricGroup::particles)[0].quality_mark = DisplayQualityMark::limited;
    view.trends_for(static_cast<MetricGroup>(1))[0].accuracy_limited = true;
    return;
  }
  if (scenario == "stale") {
    text(view.metrics_for(static_cast<MetricGroup>(0))[0].value, "--");
    text(view.metrics_for(MetricGroup::gases)[0].state, "19s");
    view.metrics_for(MetricGroup::gases)[0].quality_mark = DisplayQualityMark::stale;
    view.trends_for(MetricGroup::gases)[0].tone = DisplayTone::neutral;
    view.metrics_for(static_cast<MetricGroup>(0))[0].tone = DisplayTone::warning;
    view.trends_for(static_cast<MetricGroup>(0))[0].points.back() = DisplayTrendSeries::kGap;
    return;
  }
  if (scenario == "unavailable") {
    text(view.overall, "Unavailable");
    text(view.factor, "No CO2 source");
    view.bar = {};
    view.overall_tone = DisplayTone::warning;
    text(view.metrics_for(static_cast<MetricGroup>(0))[0].value, "--");
    text(view.metrics_for(static_cast<MetricGroup>(0))[0].state, "UNAVAILABLE");
    view.metrics_for(MetricGroup::gases)[0].quality_mark = DisplayQualityMark::unavailable;
    view.trends_for(MetricGroup::gases)[0].tone = DisplayTone::neutral;
    view.metrics_for(MetricGroup::microclimate)[1].emphasis = DisplayTone::neutral;
    view.metrics_for(static_cast<MetricGroup>(0))[0].tone = DisplayTone::failure;
    return;
  }
  if (scenario == "captive" || scenario == "unconfigured" || scenario == "handover") {
    view.bar.network = enenra::presentation::DisplayNetwork::setup;
    return;
  }
  if (scenario == "fallback") {
    text(view.metrics_for(static_cast<MetricGroup>(0))[0].label, "eCO2");
    text(view.metrics_for(static_cast<MetricGroup>(0))[0].value, "701");
    text(view.metrics_for(static_cast<MetricGroup>(0))[0].state, "PROXY");
    view.bar.device_fault = true;
    return;
  }
  if (scenario == "device-fault") {
    view.bar.device_fault = true;
    for (auto& metric : view.metrics_for(MetricGroup::particles)) {
      metric.quality_mark = DisplayQualityMark::unavailable;
      metric.tone = DisplayTone::failure;
      text(metric.value, "--");
    }
    for (auto& series : view.trends_for(MetricGroup::particles)) {
      series.tone = DisplayTone::neutral;
    }
    return;
  }
  view.bar.network = enenra::presentation::DisplayNetwork::offline;
}

[[nodiscard]] Arguments parse_arguments(const int count, char** const values) {
  Arguments result{};
  for (int index = 1; index < count; ++index) {
    const std::string_view argument{values[index]};
    if (argument == "--scenario" && index + 1 < count) {
      result.scenario = values[++index];
    } else if (argument == "--screenshot" && index + 1 < count) {
      result.screenshot = values[++index];
    } else if (argument == "--page" && index + 1 < count) {
      result.page = values[++index];
    } else if (argument == "--smoke") {
      result.smoke = true;
    } else {
      result.valid = false;
    }
  }
  constexpr std::array<std::string_view, 16> scenarios{"valid",
                                                       "reconnecting",
                                                       "unconfigured",
                                                       "captive",
                                                       "connecting",
                                                       "handover",
                                                       "authentication-failed",
                                                       "device-fault",
                                                       "storage-fault",
                                                       "starting",
                                                       "sparse",
                                                       "warming",
                                                       "degraded",
                                                       "stale",
                                                       "unavailable",
                                                       "fallback"};
  result.valid = result.valid &&
                 std::find(scenarios.begin(), scenarios.end(), result.scenario) != scenarios.end();
  return result;
}

}  // namespace

int main(const int argument_count, char** const arguments) {
  const Arguments options = parse_arguments(argument_count, arguments);
  if (!options.valid) {
    std::fputs(
        "Usage: enenra-display-simulator [--scenario NAME] [--page NAME] "
        "[--smoke] [--screenshot FILE.bmp]\n",
        stderr);
    return 2;
  }

  lv_init();
  lv_display_t* const display = lv_sdl_window_create(kWidth, kHeight);
  if (display == nullptr) {
    return 1;
  }
  lv_sdl_window_set_title(display, "Enenra | SYNTHETIC DATA | 320 x 480");
  lv_indev_t* const mouse = lv_sdl_mouse_create();
  if (mouse == nullptr) {
    return 1;
  }
  lv_indev_set_display(mouse, display);

  DisplayMainView view = valid_fixture();
  apply_scenario(view, options.scenario);
  lv_mem_monitor_t before_ui{};
  lv_mem_monitor(&before_ui);
  enenra::presentation::DisplayUi ui{};
  enenra::presentation::DisplayDiagnosticsView diagnostics{};
  if (!ui.create(display, view)) {
    return 1;
  }
  if (options.smoke && options.scenario == "valid") {
    if (!verify_stable_reading(ui, view)) {
      std::fputs("Reading digits or quality mark moved unexpectedly.\n", stderr);
      return 1;
    }
    ui.update(view);
    if (!verify_trend_updates(ui, view)) {
      std::fputs("Status chart update smoke failed.\n", stderr);
      return 1;
    }
    if (!enenra::simulator::verify_status_labels(ui, view, display)) {
      std::fputs("Status label update smoke failed.\n", stderr);
      return 1;
    }
    ui.update(view);
  }
  enenra::simulator::diagnostics_fixture(options.scenario, diagnostics);
  if (options.smoke && !enenra::simulator::verify_navigation(ui, diagnostics, display)) {
    return 1;
  }
  if (options.smoke && !enenra::simulator::verify_local_recovery(ui, diagnostics)) {
    std::fputs("Local setup or storage recovery smoke failed.\n", stderr);
    return 1;
  }
  ui.show_page(enenra::presentation::DisplayPage::status);
  ui.update(view);
  ui.update_diagnostics(diagnostics);
  if (!enenra::simulator::show_fixture_page(ui, diagnostics, options.page)) {
    std::fputs("Unknown display page.\n", stderr);
    return 2;
  }

  lv_mem_monitor_t after_ui{};
  lv_mem_monitor(&after_ui);
  std::printf("Display UI pool: incremental=%zu B, total-used=%zu B, view=%zu B\n",
              before_ui.free_size - after_ui.free_size, after_ui.total_size - after_ui.free_size,
              sizeof(view));
  if (options.screenshot != nullptr) {
    for (std::uint8_t frame = 0; frame < 8U; ++frame) {
      static_cast<void>(lv_timer_handler());
      SDL_Delay(kMaximumDelayMs);
    }
    // The SDL backbuffer is undefined after Present. Capture LVGL's configured single direct
    // buffer.
    const lv_draw_buf_t* const buffer = lv_display_get_buf_active(display);
    if (buffer == nullptr || buffer->header.cf != LV_COLOR_FORMAT_RGB565) {
      return 1;
    }
    SDL_Surface* const surface = SDL_CreateRGBSurfaceWithFormatFrom(
        buffer->data, kWidth, kHeight, 16, static_cast<int>(buffer->header.stride),
        SDL_PIXELFORMAT_RGB565);
    if (surface == nullptr || SDL_SaveBMP(surface, options.screenshot) != 0) {
      SDL_FreeSurface(surface);
      return 1;
    }
    SDL_FreeSurface(surface);
    return 0;
  }
  if (options.smoke) {
    return 0;
  }

  while (true) {
    ui.service();
    const std::uint32_t delay_ms = std::clamp(lv_timer_handler(), kMinimumDelayMs, kMaximumDelayMs);
    lv_delay_ms(delay_ms);
  }
}
