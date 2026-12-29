#include "platform/display/lcd_backlight.h"

#include <algorithm>

#include "driver/gpio.h"
#include "driver/ledc.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "platform/board_profile.h"

namespace enenra::station {
namespace {

constexpr ledc_timer_bit_t kPwmResolution = LEDC_TIMER_12_BIT;
constexpr std::uint32_t kPwmHz = 5'000U;
constexpr std::uint32_t kMaxSteps = 1023U;

// Interpolate in perceptual space. A quadratic curve keeps low brightness steps small.
constexpr std::uint32_t backlight_duty(const std::uint32_t value) noexcept {
  constexpr std::uint32_t kPeriod = 1U << kPwmResolution;
  if (value == 0U) {
    return 0U;
  }
  return std::max<std::uint32_t>(1U, (value * value * kPeriod + 500'000U) / 1'000'000U);
}
static_assert(backlight_duty(0U) == 0U);
static_assert(backlight_duty(100U) == 41U && backlight_duty(1000U) == 4096U);

// Leave one millisecond for latching and timer jitter. Both step count and
// cycles per step fit in the S3's 10-bit fields.
constexpr auto kSegmentCycles = (LcdBacklight::kSegmentMs - 1U) * (kPwmHz / 1000U);
static_assert(kSegmentCycles > 0U && kSegmentCycles <= kMaxSteps);

// Integer periods can leave half the interval idle. Try up to three coarser
// scales, accepting at most two counts of initial correction for an alternative.
std::uint32_t segment_scale(const std::uint32_t distance) noexcept {
  const auto minimum = (distance + kSegmentCycles - 1U) / kSegmentCycles;
  auto best = minimum;
  std::uint32_t longest = 0U;
  for (auto scale = minimum; scale <= minimum + 3U && scale <= distance; ++scale) {
    const auto steps = distance / scale;
    const auto span = steps * (kSegmentCycles / steps);
    if (span > longest && (scale == minimum || distance % scale <= 2U)) {
      best = scale;
      longest = span;
    }
    if (longest >= kSegmentCycles * 9U / 10U) {
      break;
    }
  }
  return best;
}

// Return the time until the endpoint is safe to replace, or zero on rejection.
std::uint32_t run_gradient(const std::uint32_t from, const std::uint32_t to,
                           const std::uint32_t steps, const std::uint32_t period,
                           const std::uint32_t scale) noexcept {
  const bool up = to > from;
  // Put the division remainder at the start so the endpoint is exact.
  const auto initial = up ? to - (steps * scale) : to + (steps * scale);
  const auto direction = up ? LEDC_DUTY_DIR_INCREASE : LEDC_DUTY_DIR_DECREASE;
  if (ledc_set_fade(board::kPwmMode, board::kPwmChannel, initial, direction, steps, period,
                    scale) != ESP_OK ||
      ledc_update_duty(board::kPwmMode, board::kPwmChannel) != ESP_OK) {
    return 0U;
  }
  // Allow one PWM period for the update to latch.
  return (steps * period + 1U) * (1'000'000U / kPwmHz);
}

void gpio_fallback(const esp_err_t error, const bool lit) noexcept {
  static_cast<void>(gpio_reset_pin(board::kLcdBacklight));
  static_cast<void>(gpio_set_level(board::kLcdBacklight, lit ? 1U : 0U));
  static_cast<void>(gpio_set_direction(board::kLcdBacklight, GPIO_MODE_OUTPUT));
  ESP_LOGE("display", "event=display.pwm_failed error=%s", esp_err_to_name(error));
}

}  // namespace

void LcdBacklight::initialize() noexcept {
  ledc_timer_config_t timer{};
  timer.speed_mode = board::kPwmMode;
  timer.timer_num = board::kPwmTimer;
  timer.duty_resolution = kPwmResolution;
  timer.freq_hz = kPwmHz;
  timer.clk_cfg = LEDC_AUTO_CLK;
  esp_err_t result = ledc_timer_config(&timer);
  if (result == ESP_OK) {
    ledc_channel_config_t channel{};
    channel.speed_mode = board::kPwmMode;
    channel.channel = board::kPwmChannel;
    channel.timer_sel = timer.timer_num;
    channel.gpio_num = board::kLcdBacklight;
    // LEDC owns the pin from startup. Keep it dark until the first frame is ready.
    channel.duty = 0U;
    result = ledc_channel_config(&channel);
  }
  pwm_ready_ = result == ESP_OK;
  if (!pwm_ready_) {
    gpio_fallback(result, level_ != 0U);
  }
}

void LcdBacklight::first_frame_ready() const noexcept {
  if (!pwm_ready_) {
    static_cast<void>(gpio_set_level(board::kLcdBacklight, 1));
  }
}

bool LcdBacklight::can_update() const noexcept {
  return pwm_ready_ && esp_timer_get_time() >= busy_until_us_;
}

bool LcdBacklight::start_ramp(const std::uint16_t target) noexcept {
  if (!pwm_ready_ || level_ != 0U || target < 100U || target > 1000U) {
    return false;
  }
  // Fit the entire gradient in the S3's 10-bit step counter. Starting at the
  // division remainder (at most four PWM counts) gives the exact endpoint.
  constexpr auto cycles = kPwmHz * kDefaultFadeMs / 1000U;
  const auto duty = backlight_duty(target);
  const auto scale = (duty + kMaxSteps - 1U) / kMaxSteps;
  const auto steps = duty / scale;
  const auto period = (cycles + steps / 2U) / steps;
  const auto duration_us = run_gradient(0U, duty, steps, period, scale);
  if (duration_us == 0U) {
    return false;
  }
  busy_until_us_ = esp_timer_get_time() + duration_us;
  level_ = target;
  return true;
}

bool LcdBacklight::fade_to(const std::uint16_t level) noexcept {
  if (level > 1000U || !can_update()) {
    return false;
  }
  auto from = backlight_duty(level_);
  const auto to = backlight_duty(level);
  level_ = level;
  // Match the IDF fade driver's workaround for decrementing from full duty.
  if (from == backlight_duty(1000U) && to < from) {
    --from;
  }
  const auto distance = from < to ? to - from : from - to;
  if (distance == 0U) {
    return true;
  }
  const auto scale = segment_scale(distance);
  const auto steps = distance / scale;
  const auto duration_us = run_gradient(from, to, steps, kSegmentCycles / steps, scale);
  if (duration_us != 0U) {
    busy_until_us_ = esp_timer_get_time() + duration_us;
    return true;
  }
  // A rejected segment still gets its sample. Fall back to GPIO only if PWM fails too.
  auto result = ledc_set_duty(board::kPwmMode, board::kPwmChannel, to);
  if (result == ESP_OK) {
    result = ledc_update_duty(board::kPwmMode, board::kPwmChannel);
  }
  if (result != ESP_OK) {
    pwm_ready_ = false;
    gpio_fallback(result, level_ != 0U);
  }
  return pwm_ready_;
}

}  // namespace enenra::station
