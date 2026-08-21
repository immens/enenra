#include "aqi/presentation/rgb_status.h"

#include <algorithm>
#include <array>
#include <limits>

#include "rgb_status_timing.h"

namespace aqi::presentation {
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

struct OverlayFadePosition {
  core::MonotonicTimeMs now_ms;
  core::MonotonicTimeMs elapsed_ms;
  bool reverse;
};

[[nodiscard]] constexpr RgbChannels palette(const RgbStatusColor color) noexcept {
  switch (color) {
    case RgbStatusColor::startup_blue:
      return {.blue = 2U};
    case RgbStatusColor::good_green:
      return {.green = 14U};
    case RgbStatusColor::fair_amber:
      return {.red = 14U, .green = 10U};
    case RgbStatusColor::poor_orange:
      return {.red = 18U, .green = 4U};
    case RgbStatusColor::very_poor_red:
      return {.red = 20U};
    case RgbStatusColor::recovery_cyan:
      return {.green = 12U, .blue = 12U};
    case RgbStatusColor::fault_magenta:
      return {.red = 18U, .blue = 18U};
  }
  return {};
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
                                                const OverlayFadePosition position) noexcept {
  const std::uint8_t forward = table_value(kOverlayTransitionProgress, position.elapsed_ms);
  const std::uint8_t progress =
      position.reverse ? static_cast<std::uint8_t>(kProgressMaximum - forward) : forward;
  return {
      .color = overlay_color,
      .channels = mix(base.channels, palette(overlay_color), progress),
      .next_transition_ms = std::min(base.next_transition_ms,
                                     next_frame_deadline(position.now_ms, position.elapsed_ms)),
  };
}

}  // namespace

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
                                {.now_ms = now_ms, .elapsed_ms = phase, .reverse = false});
    }
    const core::MonotonicTimeMs hold_end = kOverlayFadeMs + kRecoveryHoldMs;
    if (phase < hold_end) {
      return {.color = RgbStatusColor::recovery_cyan,
              .channels = palette(RgbStatusColor::recovery_cyan),
              .next_transition_ms = next_boundary(now_ms, phase, hold_end)};
    }
    const core::MonotonicTimeMs fade_end = hold_end + kOverlayFadeMs;
    if (phase < fade_end) {
      return overlay_fade_frame(
          base, RgbStatusColor::recovery_cyan,
          {.now_ms = now_ms, .elapsed_ms = phase - hold_end, .reverse = true});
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
                              {.now_ms = now_ms, .elapsed_ms = phase, .reverse = false});
  }
  if (phase < first_hold_end) {
    return {.color = RgbStatusColor::fault_magenta,
            .channels = palette(RgbStatusColor::fault_magenta),
            .next_transition_ms = next_boundary(now_ms, phase, first_hold_end)};
  }
  if (phase < first_fade_end) {
    return overlay_fade_frame(
        base, RgbStatusColor::fault_magenta,
        {.now_ms = now_ms, .elapsed_ms = phase - first_hold_end, .reverse = true});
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
        {.now_ms = now_ms, .elapsed_ms = phase - second_fade_start, .reverse = false});
  }
  if (phase < second_hold_end) {
    return {.color = RgbStatusColor::fault_magenta,
            .channels = palette(RgbStatusColor::fault_magenta),
            .next_transition_ms = next_boundary(now_ms, phase, second_hold_end)};
  }
  if (phase < second_fade_end) {
    return overlay_fade_frame(
        base, RgbStatusColor::fault_magenta,
        {.now_ms = now_ms, .elapsed_ms = phase - second_hold_end, .reverse = true});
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
    return {
        .color = target_base_, .channels = palette(target_base_), .next_transition_ms = maximum};
  }

  return {
      .color = target_base_,
      .channels = mix(transition_from_, palette(target_base_),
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
      .channels = {.blue = kBreathingBlueIntensity[index]},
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

}  // namespace aqi::presentation
