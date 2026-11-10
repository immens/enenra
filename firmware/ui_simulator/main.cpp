#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdio>
#include <string_view>

#include "SDL2/SDL.h"
#include "enenra/presentation/display_ui.h"
#include "lvgl.h"
#include "src/drivers/sdl/lv_sdl_mouse.h"
#include "src/drivers/sdl/lv_sdl_window.h"

namespace {

using enenra::presentation::DisplayCardId;
using enenra::presentation::DisplayMainView;
using enenra::presentation::DisplayMetricLine;
using enenra::presentation::DisplaySummaryCard;
using enenra::presentation::DisplayText;
using enenra::presentation::DisplayTone;
using enenra::presentation::DisplayTrendSeries;

constexpr std::int32_t kWidth = 320;
constexpr std::int32_t kHeight = 480;
constexpr std::uint32_t kMinimumDelayMs = 1;
constexpr std::uint32_t kMaximumDelayMs = 16;

struct Arguments {
  std::string_view scenario{"valid"};
  const char* screenshot{};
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
  output.point_count = output.points.size();
  output.tone = tone;
  for (std::size_t index = 0U; index < output.points.size(); ++index) {
    output.points[index] = pattern[index % pattern.size()];
  }
}

void card(DisplaySummaryCard& output, const DisplayCardId id, const char* const title,
          const char* const condition, const DisplayTone tone, const bool attention = false) {
  output.id = id;
  text(output.title, title);
  text(output.condition, condition);
  output.tone = tone;
  output.visible = true;
  output.attention = attention;
}

[[nodiscard]] DisplayMainView valid_fixture() {
  DisplayMainView view{};
  view.has_model = true;
  view.overall_tone = DisplayTone::fair;
  text(view.overall, "FAIR");
  text(view.factor, "HUMIDITY HIGH");
  text(view.action, "Reduce humidity and check moisture sources.");

  card(view.cards[0], DisplayCardId::co2, "CO2", "GOOD", DisplayTone::good);
  metric(view.cards[0].metrics[0], "CO2", "642", "ppm", "LIVE");
  trend(view.cards[0].trends[0], {290, 310, 360, 410, 520, 590, 560, 510, 470, 430, 390, 360},
        DisplayTone::good);

  card(view.cards[1], DisplayCardId::particulate, "PARTICLES", "GOOD", DisplayTone::good);
  metric(view.cards[1].metrics[0], "PM2.5", "8.4", "ug/m3", "LIVE");
  metric(view.cards[1].metrics[1], "PM10", "11.2", "ug/m3", "LIVE");
  trend(view.cards[1].trends[0], {180, 190, 210, 250, 390, 610, 420, 300, 260, 230, 210, 200},
        DisplayTone::good);
  trend(view.cards[1].trends[1], {230, 250, 280, 320, 450, 690, 500, 380, 330, 290, 270, 250},
        DisplayTone::progress);

  card(view.cards[2], DisplayCardId::gases, "GASES", "GOOD", DisplayTone::good);
  metric(view.cards[2].metrics[0], "VOC INDEX", "93", "index", "LIVE");
  metric(view.cards[2].metrics[1], "NOx INDEX", "12", "index", "LIVE");
  trend(view.cards[2].trends[0], {320, 350, 390, 440, 480, 510, 470, 430, 400, 370, 350, 340},
        DisplayTone::good);
  trend(view.cards[2].trends[1], {90, 100, 110, 140, 170, 200, 180, 150, 130, 120, 100, 90},
        DisplayTone::progress);

  card(view.cards[3], DisplayCardId::comfort, "COMFORT", "FAIR", DisplayTone::fair, true);
  metric(view.cards[3].metrics[0], "TEMP", "24.6", "C", "LIVE");
  metric(view.cards[3].metrics[1], "HUMIDITY", "63.4", "%", "LIVE", DisplayTone::fair);
  return view;
}

void apply_scenario(DisplayMainView& view, const std::string_view scenario) {
  if (scenario == "valid") {
    return;
  }
  if (scenario == "warming") {
    text(view.overall, "WARMING");
    text(view.factor, "VOC SENSOR LEARNING");
    text(view.action, "Current values remain visible with limited accuracy.");
    view.overall_tone = DisplayTone::progress;
    text(view.cards[2].condition, "WARMING");
    view.cards[2].tone = DisplayTone::progress;
    text(view.cards[2].metrics[0].state, "WARMING");
    view.cards[2].metrics[0].tone = DisplayTone::progress;
    return;
  }
  if (scenario == "degraded") {
    text(view.factor, "PM ACCURACY LIMITED");
    text(view.action, "Particle trend is available outside the guaranteed accuracy range.");
    text(view.cards[1].metrics[0].state, "LIMITED");
    view.cards[1].metrics[0].tone = DisplayTone::warning;
    view.cards[1].trends[0].accuracy_limited = true;
    return;
  }
  if (scenario == "stale") {
    text(view.cards[0].metrics[0].value, "--");
    text(view.cards[0].metrics[0].state, "STALE");
    view.cards[0].metrics[0].tone = DisplayTone::warning;
    view.cards[0].trends[0].points.back() = DisplayTrendSeries::kGap;
    return;
  }
  if (scenario == "unavailable") {
    text(view.overall, "UNAVAILABLE");
    text(view.factor, "NO CURRENT CO2 SOURCE");
    text(view.action, "Other room measurements remain available.");
    view.overall_tone = DisplayTone::warning;
    text(view.cards[0].metrics[0].value, "--");
    text(view.cards[0].metrics[0].state, "UNAVAILABLE");
    view.cards[0].metrics[0].tone = DisplayTone::failure;
    return;
  }
  if (scenario == "fallback") {
    text(view.cards[0].metrics[0].label, "eCO2");
    text(view.cards[0].metrics[0].value, "701");
    text(view.cards[0].metrics[0].state, "PROXY");
    view.cards[0].metrics[0].fallback = true;
    view.has_hardware_alert = true;
    text(view.hardware, "! SCD4x unavailable; showing eCO2");
    return;
  }
  if (scenario == "device-fault") {
    view.has_hardware_alert = true;
    text(view.hardware, "! SPS30 hardware fault");
    return;
  }
}

[[nodiscard]] Arguments parse_arguments(const int count, char** const values) {
  Arguments result{};
  for (int index = 1; index < count; ++index) {
    const std::string_view argument{values[index]};
    if (argument == "--scenario" && index + 1 < count) {
      result.scenario = values[++index];
    } else if (argument == "--screenshot" && index + 1 < count) {
      result.screenshot = values[++index];
    } else {
      result.valid = false;
    }
  }
  return result;
}

}  // namespace

int main(const int argument_count, char** const arguments) {
  const Arguments options = parse_arguments(argument_count, arguments);
  if (!options.valid) {
    return 2;
  }

  lv_init();
  lv_display_t* const display = lv_sdl_window_create(kWidth, kHeight);
  if (display == nullptr) {
    return 1;
  }
  lv_sdl_window_set_title(display, "Enenra display workbench | 320 x 480 portrait");
  lv_indev_t* const mouse = lv_sdl_mouse_create();
  if (mouse == nullptr) {
    return 1;
  }
  lv_indev_set_display(mouse, display);

  DisplayMainView view = valid_fixture();
  apply_scenario(view, options.scenario);
  enenra::presentation::DisplayUi ui{};
  if (!ui.create(display, view)) {
    return 1;
  }

  if (options.screenshot != nullptr) {
    for (std::uint8_t frame = 0; frame < 8U; ++frame) {
      static_cast<void>(lv_timer_handler());
      SDL_Delay(kMaximumDelayMs);
    }
    // The SDL backbuffer is undefined after Present. Capture LVGL's configured single direct buffer.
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

  while (true) {
    const std::uint32_t delay_ms = std::clamp(lv_timer_handler(), kMinimumDelayMs, kMaximumDelayMs);
    lv_delay_ms(delay_ms);
  }
}
