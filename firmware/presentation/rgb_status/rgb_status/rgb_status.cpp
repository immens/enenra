#include "enenra/presentation/rgb_status.h"

#include <algorithm>
#include <array>
#include <limits>

#include "rgb_status_timing.h"

namespace enenra::presentation {
namespace {

using timing::kAnimationStepMs;
using timing::kBasePauseMs;
using timing::kBreathingBlueIntensity;
using timing::kBrightnessFadeMs;
using timing::kFaultHoldMs;
using timing::kFaultPeriodMs;
using timing::kFirstBaseFadeMs;
using timing::kOverlayFadeMs;
using timing::kRecoveryHoldMs;
using timing::kRecoveryPeriodMs;
using timing::kStartupMinimumMs;

static_assert(kFirstBaseFadeMs / kAnimationStepMs <= 120U && kOverlayFadeMs <= kFirstBaseFadeMs &&
              kBrightnessFadeMs <= kFirstBaseFadeMs);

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

// RGB calibration is local to this output. Keep steady colors on whole LED codes.
constexpr std::uint8_t interpolate(const unsigned low, const unsigned high,
                                   const unsigned blend) noexcept {
  return static_cast<std::uint8_t>((low * (1000U - blend) + high * blend + 500U) / 1000U);
}

constexpr RgbChannels palette(const RgbStatusColor color, const unsigned level) noexcept {
  const unsigned lower = level < 1000U ? 0U : 1U;
  const auto index = static_cast<std::size_t>(color);
  const auto a = kCalibratedPalettes[lower][index];
  const auto b = kCalibratedPalettes[lower + 1U][index];
  const auto channel = [blend = level - (1000U * lower)](std::uint8_t low, std::uint8_t high) {
    return static_cast<std::uint8_t>(4U * interpolate(low, high, blend));
  };
  return {channel(a.red, b.red), channel(a.green, b.green), channel(a.blue, b.blue)};
}

constexpr std::uint8_t startup_intensity(const std::uint8_t intensity,
                                         const unsigned level) noexcept {
  const auto normal = kNormalStartupIntensity[intensity];
  return level < 1000U ? interpolate(kDimStartupIntensity[intensity], normal, level)
                       : interpolate(normal, intensity, level - 1000U);
}

[[nodiscard]] constexpr unsigned distance(const std::uint8_t a, const std::uint8_t b) noexcept {
  return a < b ? b - a : a - b;
}

[[nodiscard]] constexpr unsigned distance(const RgbChannels a, const RgbChannels b) noexcept {
  return distance(a.red, b.red) + distance(a.green, b.green) + distance(a.blue, b.blue);
}

[[nodiscard]] constexpr core::MonotonicTimeMs base_duration(const RgbChannels from,
                                                            const RgbChannels to) noexcept {
  const auto steps = distance(from, to);
  if (steps == 0U) {
    return 0U;
  }
  // Give even a short hue change time to settle, especially the last green levels near red.
  const core::MonotonicTimeMs duration_ms = 500U + (5U * steps);
  const auto ticks = (duration_ms + kAnimationStepMs / 2U) / kAnimationStepMs;
  return std::min(ticks * kAnimationStepMs, kFirstBaseFadeMs);
}

// Split one shared step count across the channels. At a tie, light the rising channel first.
[[nodiscard]] constexpr std::uint8_t advance(const std::uint8_t from, const std::uint8_t to,
                                             unsigned& steps, unsigned& remaining) noexcept {
  const unsigned span = distance(from, to);
  if (span == 0U) {
    return from;
  }
  const unsigned rounding = (remaining - (from > to ? 1U : 0U)) / 2U;
  const unsigned count = (steps * span + rounding) / remaining;
  steps -= count;
  remaining -= span;
  return static_cast<std::uint8_t>(from < to ? from + count : from - count);
}

[[nodiscard]] constexpr RgbChannels fade(const RgbChannels from, const RgbChannels to,
                                         const core::MonotonicTimeMs elapsed_ms,
                                         const core::MonotonicTimeMs duration_ms) noexcept {
  if (elapsed_ms >= duration_ms) {
    return to;
  }
  // Half linear, half smoothstep. Keep motion at both ends even with very few codes.
  // At most 120 ticks and 765 steps, so the scaled numerator fits in 32 bits.
  // Long ambient fades (2 or 4 s) use 40 ms ticks to stay within that bound.
  const auto tick = duration_ms > kFirstBaseFadeMs ? 40U : kAnimationStepMs;
  const unsigned n = static_cast<unsigned>(duration_ms / tick);
  const unsigned t = static_cast<unsigned>(elapsed_ms / tick);
  const unsigned weight = t * (n * n + t * (3U * n - 2U * t));
  const unsigned scale = 2U * n * n * n;
  unsigned remaining = distance(from, to);
  unsigned steps = (remaining * weight + scale / 2U) / scale;
  return {
      .red = advance(from.red, to.red, steps, remaining),
      .green = advance(from.green, to.green, steps, remaining),
      .blue = advance(from.blue, to.blue, steps, remaining),
  };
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

[[nodiscard]] RgbStatusFrame fading(RgbStatusFrame target, const RgbChannels from,
                                    const core::MonotonicTimeMs now_ms,
                                    const core::MonotonicTimeMs elapsed_ms,
                                    const core::MonotonicTimeMs duration_ms) noexcept {
  target.quarters = fade(from, target.quarters, elapsed_ms, duration_ms);
  target.next_transition_ms =
      std::min(target.next_transition_ms, next_frame_deadline(now_ms, elapsed_ms));
  return target;
}

}  // namespace

struct RgbStatusProjector::Pattern::Timing {
  core::MonotonicTimeMs period;
  core::MonotonicTimeMs enter;
  core::MonotonicTimeMs hold;
  core::MonotonicTimeMs leave;
  bool twice;

  [[nodiscard]] constexpr auto hold_end() const noexcept { return enter + hold; }
  [[nodiscard]] constexpr auto pulse_end() const noexcept { return hold_end() + leave; }
  [[nodiscard]] constexpr auto second_start() const noexcept { return pulse_end() + kBasePauseMs; }
  [[nodiscard]] constexpr auto end() const noexcept {
    // Hold the room color three times as long between signals as within a pair.
    return (twice ? second_start() : 0U) + pulse_end() + (3U * kBasePauseMs);
  }
};

RgbStatusProjector::Pattern::Timing RgbStatusProjector::Pattern::timing() const noexcept {
  if (overlay == Overlay::connection) {
    return {timing::kConnectionPeriodMs, 600U, 400U, 800U, false};
  }
  const bool fault = overlay == Overlay::fault;
  return {fault ? kFaultPeriodMs : kRecoveryPeriodMs, kOverlayFadeMs,
          fault ? kFaultHoldMs : kRecoveryHoldMs, kOverlayFadeMs, fault};
}

RgbChannels RgbStatusFrame::sample(const std::size_t phase) const noexcept {
  constexpr std::array<unsigned, 4> thresholds{0U, 2U, 3U, 1U};
  const auto threshold = thresholds[phase % thresholds.size()];
  const auto physical = [threshold](const unsigned code) {
    return static_cast<std::uint8_t>((code / 4U) + (code % 4U > threshold ? 1U : 0U));
  };
  return {physical(quarters.red), physical(quarters.green), physical(quarters.blue)};
}

bool RgbStatusFrame::fractional() const noexcept {
  return ((quarters.red | quarters.green | quarters.blue) & 3U) != 0U;
}

RgbChannels RgbStatusProjector::color_at(const RgbStatusColor color,
                                         const core::MonotonicTimeMs now_ms) const noexcept {
  const auto target = palette(color, brightness_level_);
  return fade(brightness_from_[static_cast<std::size_t>(color)], target,
              core::monotonic_elapsed(now_ms, brightness_ms_), brightness_fade_ms_);
}

void RgbStatusProjector::set_brightness_level(const BrightnessTarget target,
                                              const core::MonotonicTimeMs now_ms) noexcept {
  const auto level = target.position.map({0, 500, 1000, 2000});
  if (level == brightness_level_) {
    return;
  }
  if (startup_started_) {
    // Capture each unmodulated color, never a partially faded or blinking frame.
    for (std::size_t i = 0; i < brightness_from_.size(); ++i) {
      brightness_from_[i] = color_at(static_cast<RgbStatusColor>(i), now_ms);
    }
    startup_from_ = brightness_level_;
    brightness_fade_ms_ = target.fade_ms == 0U ? kBrightnessFadeMs : target.fade_ms;
    brightness_ms_ = now_ms;
  }
  brightness_level_ = level;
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
    update_base(environmental_base(snapshot->attention.overall.level), now_ms);
    device_overlay_ = device_overlay(*snapshot);
  }

  Overlay next_overlay =
      system_faults.inventory || system_faults.storage ? Overlay::fault : device_overlay_;
  if (next_overlay == Overlay::none && system_faults.connection && room_ready(now_ms) &&
      now_ms >= connection_not_before_ms_) {
    next_overlay = Overlay::connection;
  }
  if (next_overlay != requested_.overlay) {
    const auto current = pattern_at(now_ms);
    const auto finish = finish_at(now_ms);
    // Keep a single repeat limit across recovery, maintenance and changes of cause.
    if (current.overlay == Overlay::connection && now_ms > current.started_ms) {
      const auto phase = pattern_phase(now_ms, current.started_ms, timing::kConnectionPeriodMs);
      connection_not_before_ms_ = next_boundary(now_ms, phase, timing::kConnectionPeriodMs);
    }
    finishing_ = current;
    // Returning to the same signal before it ends preserves its original repeat clock.
    requested_ = finish > now_ms && next_overlay == current.overlay ? current
                                                                    : Pattern{next_overlay, finish};
  }
}

void RgbStatusProjector::update_base(const RgbStatusColor next_base,
                                     const core::MonotonicTimeMs now_ms) noexcept {
  if (!has_complete_model_) {
    // A late first model can arrive during an already visible system fault.
    base_transition_started_ms_ = std::max(finish_at(now_ms), overlay_not_before_ms_);
    transition_from_ = startup_frame(base_transition_started_ms_).quarters;
    has_complete_model_ = true;
    target_base_ = next_base;
    base_duration_ms_ = kFirstBaseFadeMs;
    overlay_not_before_ms_ =
        core::monotonic_deadline_after(base_transition_started_ms_, kFirstBaseFadeMs);
  } else if (next_base != target_base_) {
    if (now_ms < base_transition_started_ms_) {
      target_base_ = next_base;
    } else {
      // A settled source follows the same brightness curve as the destination.
      // An interrupted fade starts at its exact visible quarter codes.
      const auto visible = base_frame(now_ms).quarters;
      source_base_ = now_ms - base_transition_started_ms_ >= base_duration_ms_
                         ? target_base_
                         : RgbStatusColor::startup_blue;
      transition_from_ = visible;
      target_base_ = next_base;
      base_transition_started_ms_ = now_ms;
      base_duration_ms_ = base_duration(transition_from_, color_at(target_base_, now_ms));
      if (now_ms < overlay_not_before_ms_) {
        overlay_not_before_ms_ = core::monotonic_deadline_after(now_ms, base_duration_ms_);
      }
    }
  }
}

RgbStatusProjector::Pattern RgbStatusProjector::pattern_at(
    const core::MonotonicTimeMs now_ms) const noexcept {
  auto pattern = now_ms < requested_.started_ms ? finishing_ : requested_;
  // Before a deferred first base, let an already visible no-model signal finish.
  const auto ready = has_complete_model_ && now_ms < base_transition_started_ms_
                         ? core::monotonic_deadline_after(startup_started_ms_, kStartupMinimumMs)
                         : overlay_not_before_ms_;
  pattern.started_ms = std::max(pattern.started_ms, ready);
  return pattern;
}

core::MonotonicTimeMs RgbStatusProjector::finish_at(
    const core::MonotonicTimeMs now_ms) const noexcept {
  const auto pattern = pattern_at(now_ms);
  if (pattern.overlay == Overlay::none || now_ms <= pattern.started_ms) {
    return now_ms;
  }
  const auto timing = pattern.timing();
  const auto phase = pattern_phase(now_ms, pattern.started_ms, timing.period);
  return phase > 0U && phase < timing.end() ? next_boundary(now_ms, phase, timing.end()) : now_ms;
}

RgbStatusFrame RgbStatusProjector::frame(const core::MonotonicTimeMs now_ms) const noexcept {
  RgbStatusFrame target = pattern_frame(now_ms);
  if (requested_.overlay == Overlay::none && now_ms < connection_not_before_ms_) {
    target.next_transition_ms = std::min(target.next_transition_ms, connection_not_before_ms_);
  }
  const auto elapsed = core::monotonic_elapsed(now_ms, brightness_ms_);
  // The pattern owns its deadlines. Do not wake solely to redraw an unchanged
  // whole code or a deliberate blackout when the ambient sample changes.
  if (elapsed < brightness_fade_ms_ && target.quarters != RgbChannels{} &&
      target.quarters != palette(target.color, brightness_level_)) {
    target.next_transition_ms =
        std::min(target.next_transition_ms, next_frame_deadline(now_ms, elapsed));
  }
  return target;
}

RgbStatusFrame RgbStatusProjector::pattern_frame(
    const core::MonotonicTimeMs now_ms) const noexcept {
  RgbStatusFrame base = base_frame(now_ms);
  const auto pattern = pattern_at(now_ms);
  if (pattern.overlay == Overlay::none || now_ms < pattern.started_ms) {
    return base;
  }

  const auto timing = pattern.timing();
  const auto phase = pattern_phase(now_ms, pattern.started_ms, timing.period);
  const bool second_pending = timing.twice && phase < timing.second_start();
  const auto pulse = timing.twice && !second_pending ? phase - timing.second_start() : phase;
  if (pulse >= timing.pulse_end()) {
    auto next =
        next_boundary(now_ms, phase, second_pending ? timing.second_start() : timing.period);
    if (now_ms < requested_.started_ms) {
      next = std::min(next, requested_.started_ms);
    }
    base.next_transition_ms = std::min(base.next_transition_ms, next);
    return base;
  }

  RgbChannels peak{};
  if (pattern.overlay != Overlay::connection) {
    base.color = pattern.overlay == Overlay::fault ? RgbStatusColor::fault_magenta
                                                   : RgbStatusColor::recovery_cyan;
    peak = color_at(base.color, now_ms);
  }
  if (pulse < timing.hold_end()) {
    const RgbStatusFrame lit{.color = base.color,
                             .quarters = peak,
                             .next_transition_ms = next_boundary(now_ms, pulse, timing.hold_end())};
    return pulse < timing.enter ? fading(lit, base.quarters, now_ms, pulse, timing.enter) : lit;
  }
  return fading(base, peak, now_ms, pulse - timing.hold_end(), timing.leave);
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
  if (elapsed >= base_duration_ms_) {
    return {.color = target_base_,
            .quarters = color_at(target_base_, now_ms),
            .next_transition_ms = maximum};
  }

  const auto from = source_base_ == RgbStatusColor::startup_blue ? transition_from_
                                                                 : color_at(source_base_, now_ms);
  return {
      .color = target_base_,
      .quarters = fade(from, color_at(target_base_, now_ms), elapsed, base_duration_ms_),
      .next_transition_ms = next_frame_deadline(now_ms, elapsed),
  };
}

RgbStatusFrame RgbStatusProjector::startup_frame(
    const core::MonotonicTimeMs now_ms) const noexcept {
  const core::MonotonicTimeMs elapsed =
      startup_started_ && now_ms >= startup_started_ms_ ? now_ms - startup_started_ms_ : 0U;
  const std::size_t index =
      static_cast<std::size_t>((elapsed / kAnimationStepMs) % kBreathingBlueIntensity.size());
  const auto intensity = kBreathingBlueIntensity[index];
  // Evaluate both curves at this breath's phase. Startup always uses whole codes.
  const auto age = core::monotonic_elapsed(now_ms, brightness_ms_);
  const auto blue =
      fade({.blue = startup_intensity(intensity, startup_from_)},
           {.blue = startup_intensity(intensity, brightness_level_)}, age, brightness_fade_ms_)
          .blue;
  return {
      .color = RgbStatusColor::startup_blue,
      .quarters = {.blue = static_cast<std::uint8_t>(4U * blue)},
      .next_transition_ms = next_frame_deadline(now_ms, elapsed),
  };
}

RgbStatusColor RgbStatusProjector::environmental_base(const core::ConditionLevel level) noexcept {
  switch (level) {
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
