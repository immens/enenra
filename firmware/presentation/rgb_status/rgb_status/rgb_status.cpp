#include "enenra/presentation/rgb_status.h"

#include <algorithm>
#include <array>
#include <limits>

#include "rgb_status_timing.h"

namespace enenra::presentation {
namespace {

using timing::kAnimationStepMs;
using timing::kBaseTransitionDurationMs;
using timing::kBaseTransitionProgress;
using timing::kBreathingBlueIntensity;
using timing::kFaultHoldMs;
using timing::kFaultInterPulseBaseMs;
using timing::kFaultPeriodMs;
using timing::kOverlayFadeMs;
using timing::kOverlayTransitionProgress;
using timing::kRecoveryHoldMs;
using timing::kRecoveryPeriodMs;
using timing::kStartupMinimumMs;

constexpr std::uint16_t kProgressMaximum = 255U;

constexpr std::array<std::array<RgbChannels, 7>, 3> kCalibratedPalettes{{
    // dim
    {{{.blue = 1U},
      {.green = 3U},
      {.red = 3U, .green = 2U},
      {.red = 4U, .green = 1U},
      {.red = 4U},
      {.green = 3U, .blue = 3U},
      {.red = 4U, .blue = 4U}}},
    // normal
    {{{.blue = 1U},
      {.green = 8U},
      {.red = 8U, .green = 6U},
      {.red = 10U, .green = 3U},
      {.red = 11U},
      {.green = 7U, .blue = 7U},
      {.red = 10U, .blue = 10U}}},
    // bright: physically identical to the accepted unscaled bench palette.
    {{{.blue = 2U},
      {.green = 14U},
      {.red = 14U, .green = 10U},
      {.red = 18U, .green = 4U},
      {.red = 20U},
      {.green = 12U, .blue = 12U},
      {.red = 18U, .blue = 18U}}},
}};

constexpr std::array<std::uint8_t, 49> kDimStartupIntensity{
    0U, 0U, 0U, 0U, 1U, 1U, 1U, 1U, 1U, 1U, 2U, 2U, 2U, 2U, 2U, 2U, 3U,
    3U, 3U, 3U, 3U, 3U, 4U, 4U, 4U, 4U, 4U, 4U, 5U, 5U, 5U, 5U, 5U, 5U,
    6U, 6U, 6U, 6U, 6U, 6U, 7U, 7U, 7U, 7U, 7U, 7U, 8U, 8U, 8U,
};
constexpr std::array<std::uint8_t, 49> kNormalStartupIntensity{
    0U,  1U,  1U,  2U,  2U,  3U,  3U,  4U,  4U,  5U,  5U,  6U,  6U,  7U,  7U,  8U,  8U,
    9U,  9U,  10U, 10U, 11U, 11U, 12U, 12U, 13U, 13U, 14U, 14U, 15U, 15U, 16U, 16U, 17U,
    17U, 18U, 18U, 19U, 19U, 20U, 20U, 21U, 21U, 22U, 22U, 23U, 23U, 24U, 24U,
};

struct OverlayFadePosition {
  core::MonotonicTimeMs now_ms;
  core::MonotonicTimeMs elapsed_ms;
  bool reverse;
};

[[nodiscard]] constexpr RgbChannels palette(const RgbStatusColor color,
                                            const IndicatorBrightnessLevel level) noexcept {
  if (level == IndicatorBrightnessLevel::off) {
    return {};
  }
  const std::size_t level_index = static_cast<std::size_t>(level) - 1U;
  const std::size_t color_index = static_cast<std::size_t>(color);
  return kCalibratedPalettes[level_index][color_index];
}

[[nodiscard]] constexpr std::uint8_t startup_intensity(
    const std::uint8_t bright_intensity, const IndicatorBrightnessLevel level) noexcept {
  if (level == IndicatorBrightnessLevel::off) {
    return 0U;
  }
  if (level == IndicatorBrightnessLevel::dim) {
    return kDimStartupIntensity[bright_intensity];
  }
  if (level == IndicatorBrightnessLevel::normal) {
    return kNormalStartupIntensity[bright_intensity];
  }
  return bright_intensity;
}

[[nodiscard]] constexpr std::uint8_t mix_channel(const std::uint8_t from, const std::uint8_t to,
                                                 const std::uint8_t progress) noexcept {
  const std::uint32_t inverse = kProgressMaximum - progress;
  const std::uint32_t weighted =
      (static_cast<std::uint32_t>(from) * inverse) + (static_cast<std::uint32_t>(to) * progress);
  return static_cast<std::uint8_t>((weighted + kProgressMaximum / 2U) / kProgressMaximum);
}

[[nodiscard]] constexpr RgbChannels mix(const RgbChannels from, const RgbChannels to,
                                        const std::uint8_t progress) noexcept {
  return {
      .red = mix_channel(from.red, to.red, progress),
      .green = mix_channel(from.green, to.green, progress),
      .blue = mix_channel(from.blue, to.blue, progress),
  };
}

template <std::size_t Size>
[[nodiscard]] constexpr std::uint8_t table_value(const std::array<std::uint8_t, Size>& table,
                                                 const core::MonotonicTimeMs elapsed_ms) noexcept {
  const std::size_t index = std::min<std::size_t>(
      static_cast<std::size_t>(elapsed_ms / kAnimationStepMs), table.size() - 1U);
  return table[index];
}

[[nodiscard]] constexpr core::MonotonicTimeMs next_frame_deadline(
    const core::MonotonicTimeMs now_ms, const core::MonotonicTimeMs elapsed_ms) noexcept {
  return core::monotonic_deadline_after(now_ms, kAnimationStepMs - (elapsed_ms % kAnimationStepMs));
}

[[nodiscard]] constexpr core::MonotonicTimeMs pattern_phase(
    const core::MonotonicTimeMs now_ms, const core::MonotonicTimeMs started_ms,
    const core::MonotonicTimeMs period_ms) noexcept {
  return now_ms < started_ms ? 0U : (now_ms - started_ms) % period_ms;
}

[[nodiscard]] constexpr core::MonotonicTimeMs next_boundary(
    const core::MonotonicTimeMs now_ms, const core::MonotonicTimeMs phase_ms,
    const core::MonotonicTimeMs boundary_ms) noexcept {
  return core::monotonic_deadline_after(now_ms, boundary_ms - phase_ms);
}

[[nodiscard]] RgbStatusFrame overlay_fade_frame(const RgbStatusFrame base,
                                                const RgbStatusColor overlay_color,
                                                const OverlayFadePosition position,
                                                const IndicatorBrightnessLevel level) noexcept {
  const std::uint8_t forward = table_value(kOverlayTransitionProgress, position.elapsed_ms);
  const std::uint8_t progress =
      position.reverse ? static_cast<std::uint8_t>(kProgressMaximum - forward) : forward;
  return {
      .color = overlay_color,
      .channels = mix(base.channels, palette(overlay_color, level), progress),
      .next_transition_ms = std::min(base.next_transition_ms,
                                     next_frame_deadline(position.now_ms, position.elapsed_ms)),
  };
}

}  // namespace

core::ConfigurationRegistryStatus register_rgb_configuration(
    core::ConfigurationRegistry& registry,
    const IndicatorBrightnessLevel product_default) noexcept {
  core::SettingDescriptor descriptor = kIndicatorBrightnessDescriptor;
  descriptor.default_value = kIndicatorBrightnessValues[static_cast<std::size_t>(product_default)];
  return registry.register_setting(descriptor);
}

void RgbStatusProjector::set_brightness_level(const IndicatorBrightnessLevel level,
                                              const core::MonotonicTimeMs now_ms) noexcept {
  if (level == brightness_level_) {
    return;
  }
  const RgbChannels current = frame(now_ms).channels;
  brightness_level_ = level;
  if (has_complete_model_) {
    transition_from_ = current;
    base_transition_started_ms_ = now_ms;
  }
}

void RgbStatusProjector::update(const core::StationSnapshot* const snapshot,
                                const RgbSystemFaults system_faults,
                                const core::MonotonicTimeMs now_ms) noexcept {
  if (!startup_started_) {
    startup_started_ms_ = now_ms;
    overlay_not_before_ms_ = core::monotonic_deadline_after(startup_started_ms_, kStartupMinimumMs);
    startup_started_ = true;
  }

  if (snapshot != nullptr && snapshot->attention.overall.has_level) {
    const RgbStatusColor next_base = environmental_base(snapshot);
    if (!has_complete_model_) {
      has_complete_model_ = true;
      target_base_ = next_base;
      const core::MonotonicTimeMs startup_deadline =
          core::monotonic_deadline_after(startup_started_ms_, kStartupMinimumMs);
      base_transition_started_ms_ = std::max(now_ms, startup_deadline);
      transition_from_ = startup_frame(base_transition_started_ms_).channels;
      overlay_not_before_ms_ =
          core::monotonic_deadline_after(base_transition_started_ms_, kBaseTransitionDurationMs);
    } else if (next_base != target_base_) {
      if (now_ms < base_transition_started_ms_) {
        target_base_ = next_base;
      } else {
        transition_from_ = base_frame(now_ms).channels;
        target_base_ = next_base;
        base_transition_started_ms_ = now_ms;
        if (now_ms < overlay_not_before_ms_) {
          overlay_not_before_ms_ = core::monotonic_deadline_after(base_transition_started_ms_,
                                                                  kBaseTransitionDurationMs);
        }
      }
    }
    device_overlay_ = device_overlay(*snapshot);
  }

  const Overlay next_overlay =
      system_faults.inventory || system_faults.storage ? Overlay::fault : device_overlay_;
  if (next_overlay != overlay_) {
    overlay_ = next_overlay;
    pattern_started_ms_ = now_ms;
  }
}

RgbStatusFrame RgbStatusProjector::frame(const core::MonotonicTimeMs now_ms) const noexcept {
  const RgbStatusFrame base = base_frame(now_ms);
  if (overlay_ == Overlay::none || now_ms < overlay_not_before_ms_) {
    return base;
  }

  const core::MonotonicTimeMs effective_pattern_started_ms =
      std::max(pattern_started_ms_, overlay_not_before_ms_);

  if (overlay_ == Overlay::recovery) {
    const core::MonotonicTimeMs phase =
        pattern_phase(now_ms, effective_pattern_started_ms, kRecoveryPeriodMs);
    if (phase < kOverlayFadeMs) {
      return overlay_fade_frame(base, RgbStatusColor::recovery_cyan,
                                {.now_ms = now_ms, .elapsed_ms = phase, .reverse = false},
                                brightness_level_);
    }
    const core::MonotonicTimeMs hold_end = kOverlayFadeMs + kRecoveryHoldMs;
    if (phase < hold_end) {
      return {.color = RgbStatusColor::recovery_cyan,
              .channels = palette(RgbStatusColor::recovery_cyan, brightness_level_),
              .next_transition_ms = next_boundary(now_ms, phase, hold_end)};
    }
    const core::MonotonicTimeMs fade_end = hold_end + kOverlayFadeMs;
    if (phase < fade_end) {
      return overlay_fade_frame(base, RgbStatusColor::recovery_cyan,
                                {.now_ms = now_ms, .elapsed_ms = phase - hold_end, .reverse = true},
                                brightness_level_);
    }
    return {.color = base.color,
            .channels = base.channels,
            .next_transition_ms =
                std::min(base.next_transition_ms, next_boundary(now_ms, phase, kRecoveryPeriodMs))};
  }

  const core::MonotonicTimeMs phase =
      pattern_phase(now_ms, effective_pattern_started_ms, kFaultPeriodMs);
  constexpr core::MonotonicTimeMs first_hold_end = kOverlayFadeMs + kFaultHoldMs;
  constexpr core::MonotonicTimeMs first_fade_end = first_hold_end + kOverlayFadeMs;
  constexpr core::MonotonicTimeMs second_fade_start = first_fade_end + kFaultInterPulseBaseMs;
  constexpr core::MonotonicTimeMs second_hold_end =
      second_fade_start + kOverlayFadeMs + kFaultHoldMs;
  constexpr core::MonotonicTimeMs second_fade_end = second_hold_end + kOverlayFadeMs;
  if (phase < kOverlayFadeMs) {
    return overlay_fade_frame(base, RgbStatusColor::fault_magenta,
                              {.now_ms = now_ms, .elapsed_ms = phase, .reverse = false},
                              brightness_level_);
  }
  if (phase < first_hold_end) {
    return {.color = RgbStatusColor::fault_magenta,
            .channels = palette(RgbStatusColor::fault_magenta, brightness_level_),
            .next_transition_ms = next_boundary(now_ms, phase, first_hold_end)};
  }
  if (phase < first_fade_end) {
    return overlay_fade_frame(
        base, RgbStatusColor::fault_magenta,
        {.now_ms = now_ms, .elapsed_ms = phase - first_hold_end, .reverse = true},
        brightness_level_);
  }
  if (phase < second_fade_start) {
    return {.color = base.color,
            .channels = base.channels,
            .next_transition_ms =
                std::min(base.next_transition_ms, next_boundary(now_ms, phase, second_fade_start))};
  }
  if (phase < second_fade_start + kOverlayFadeMs) {
    return overlay_fade_frame(
        base, RgbStatusColor::fault_magenta,
        {.now_ms = now_ms, .elapsed_ms = phase - second_fade_start, .reverse = false},
        brightness_level_);
  }
  if (phase < second_hold_end) {
    return {.color = RgbStatusColor::fault_magenta,
            .channels = palette(RgbStatusColor::fault_magenta, brightness_level_),
            .next_transition_ms = next_boundary(now_ms, phase, second_hold_end)};
  }
  if (phase < second_fade_end) {
    return overlay_fade_frame(
        base, RgbStatusColor::fault_magenta,
        {.now_ms = now_ms, .elapsed_ms = phase - second_hold_end, .reverse = true},
        brightness_level_);
  }
  return {.color = base.color,
          .channels = base.channels,
          .next_transition_ms =
              std::min(base.next_transition_ms, next_boundary(now_ms, phase, kFaultPeriodMs))};
}

RgbStatusFrame RgbStatusProjector::base_frame(const core::MonotonicTimeMs now_ms) const noexcept {
  constexpr core::MonotonicTimeMs maximum = std::numeric_limits<core::MonotonicTimeMs>::max();
  if (!has_complete_model_ || now_ms < base_transition_started_ms_) {
    RgbStatusFrame startup = startup_frame(now_ms);
    if (has_complete_model_) {
      startup.next_transition_ms =
          std::min(startup.next_transition_ms, base_transition_started_ms_);
    }
    return startup;
  }

  const core::MonotonicTimeMs elapsed = now_ms - base_transition_started_ms_;
  if (elapsed >= kBaseTransitionDurationMs) {
    return {.color = target_base_,
            .channels = palette(target_base_, brightness_level_),
            .next_transition_ms = maximum};
  }

  return {
      .color = target_base_,
      .channels = mix(transition_from_, palette(target_base_, brightness_level_),
                      table_value(kBaseTransitionProgress, elapsed)),
      .next_transition_ms = next_frame_deadline(now_ms, elapsed),
  };
}

RgbStatusFrame RgbStatusProjector::startup_frame(
    const core::MonotonicTimeMs now_ms) const noexcept {
  const core::MonotonicTimeMs elapsed =
      startup_started_ && now_ms >= startup_started_ms_ ? now_ms - startup_started_ms_ : 0U;
  const std::size_t index =
      static_cast<std::size_t>((elapsed / kAnimationStepMs) % kBreathingBlueIntensity.size());
  return {
      .color = RgbStatusColor::startup_blue,
      .channels = {.blue = startup_intensity(kBreathingBlueIntensity[index], brightness_level_)},
      .next_transition_ms = next_frame_deadline(now_ms, elapsed),
  };
}

RgbStatusColor RgbStatusProjector::environmental_base(
    const core::StationSnapshot* const snapshot) noexcept {
  if (snapshot == nullptr || !snapshot->attention.overall.has_level) {
    return RgbStatusColor::startup_blue;
  }
  switch (snapshot->attention.overall.level) {
    case core::ConditionLevel::good:
      return RgbStatusColor::good_green;
    case core::ConditionLevel::fair:
      return RgbStatusColor::fair_amber;
    case core::ConditionLevel::poor:
      return RgbStatusColor::poor_orange;
    case core::ConditionLevel::very_poor:
      return RgbStatusColor::very_poor_red;
  }
  return RgbStatusColor::startup_blue;
}

RgbStatusProjector::Overlay RgbStatusProjector::device_overlay(
    const core::StationSnapshot& snapshot) noexcept {
  bool recovery = false;
  for (const core::StationDeviceSnapshot& device : snapshot.devices.values()) {
    const core::DriverDiagnosticSnapshot& health = device.health;
    if (health.state == core::DriverState::failed ||
        health.state == core::DriverState::unavailable ||
        (health.device_status.available && health.device_status.fault_mask != 0U)) {
      return Overlay::fault;
    }
    recovery = recovery || health.state == core::DriverState::degraded;
  }
  return recovery ? Overlay::recovery : Overlay::none;
}

}  // namespace enenra::presentation
