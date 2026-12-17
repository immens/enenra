#include "enenra/presentation/brightness.h"

#include <algorithm>
#include <cmath>

namespace enenra::presentation {
namespace {

bool night_active(const BrightnessSettings& settings,
                  const std::optional<std::uint16_t> minute) noexcept {
  if (!minute || *minute >= 1'440U) {
    return false;
  }
  const bool after_start = *minute >= settings.night_start;
  const bool before_end = *minute < settings.night_end;
  return settings.night_start > settings.night_end ? after_start || before_end
                                                   : after_start && before_end;
}

}  // namespace

std::uint16_t BrightnessPolicy::update_ambient(const core::AmbientLightSnapshot& light,
                                               const core::MonotonicTimeMs now_ms) noexcept {
  if (!core::ambient_light_current(light, now_ms) || !std::isfinite(light.illuminance_lux) ||
      light.illuminance_lux < 0.0F) {
    pending_ = Change::none;
    return 0U;
  }

  // Count observation time only. Polling the same reading cannot confirm a change.
  const auto gap = core::monotonic_elapsed(light.sampled_ms, last_sample_ms_);
  if (initialized_ && gap == 0U) {
    return 0U;
  }
  last_sample_ms_ = light.sampled_ms;
  constexpr float kBrightRoomLux = 200.0F;
  const float fraction = light.saturated || light.illuminance_lux >= kBrightRoomLux
                             ? 1.0F
                             : std::log1p(light.illuminance_lux) / std::log1p(kBrightRoomLux);
  const auto next = static_cast<std::uint16_t>(std::lround(fraction * 1000.0F));
  if (!initialized_) {
    initialized_ = true;
    ambient_ = next;
    return 0U;
  }

  // Allow both extremes to settle exactly, but still reject passing shadows and flashes.
  constexpr int kDeadband = 30;
  if (next == ambient_ || (next != 0U && next != 1000U && std::abs(next - ambient_) < kDeadband)) {
    pending_ = Change::none;
    return 0U;
  }
  const auto change = next > ambient_ ? Change::brighter : Change::darker;
  if (pending_ != change || gap > core::kAmbientLightMaximumAgeMs) {
    pending_ = change;
    pending_since_ms_ = light.sampled_ms;
    return 0U;
  }
  const bool brighter = change == Change::brighter;
  if (core::monotonic_elapsed(light.sampled_ms, pending_since_ms_) < (brighter ? 2'000U : 5'000U)) {
    return 0U;
  }
  ambient_ = next;
  pending_ = Change::none;
  return brighter ? 2'000U : 4'000U;
}

BrightnessTarget BrightnessPolicy::target(
    const BrightnessSettings& settings, const core::AmbientLightSnapshot& light,
    const core::MonotonicTimeMs now_ms, const std::optional<std::uint16_t> local_minute) noexcept {
  if (settings.mode != BrightnessMode::automatic) {
    pending_ = Change::none;
    auto level = settings.fixed;
    if (settings.mode == BrightnessMode::scheduled) {
      level = night_active(settings, local_minute) ? settings.night : settings.day;
    }
    return {.position = level};
  }

  const auto fade_ms = update_ambient(light, now_ms);
  const auto night = static_cast<unsigned>(settings.night);
  const auto day = std::max(night, static_cast<unsigned>(settings.day));
  return {.position = BrightnessPosition((night * 1000U) + ((day - night) * ambient_)),
          .fade_ms = fade_ms};
}

}  // namespace enenra::presentation
