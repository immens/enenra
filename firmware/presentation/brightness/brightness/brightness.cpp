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

BrightnessPosition BrightnessPolicy::target(
    const BrightnessSettings& settings, const core::AmbientLightSnapshot& light,
    const core::MonotonicTimeMs now_ms, const std::optional<std::uint16_t> local_minute) noexcept {
  if (settings.mode != BrightnessMode::automatic) {
    auto level = settings.fixed;
    if (settings.mode == BrightnessMode::scheduled) {
      level = night_active(settings, local_minute) ? settings.night : settings.day;
    }
    return level;
  }

  if (core::ambient_light_current(light, now_ms) && std::isfinite(light.illuminance_lux) &&
      light.illuminance_lux >= 0.0F) {
    constexpr float kBrightRoomLux = 1'000.0F;
    constexpr int kDeadband = 10;
    const float fraction = light.saturated || light.illuminance_lux >= kBrightRoomLux
                               ? 1.0F
                               : std::log1p(light.illuminance_lux) / std::log1p(kBrightRoomLux);
    const auto next = static_cast<std::uint16_t>(std::lround(fraction * 1000.0F));
    if (next == 0U || next == 1000U || std::abs(next - ambient_) >= kDeadband) {
      ambient_ = next;
    }
  }
  const auto night = static_cast<unsigned>(settings.night);
  const auto day = std::max(night, static_cast<unsigned>(settings.day));
  return BrightnessPosition((night * 1000U) + ((day - night) * ambient_));
}

}  // namespace enenra::presentation
