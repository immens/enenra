#pragma once

/// @file
/// @brief Allocation-free StationModel to RGB status projection.

#include <cstdint>

#include "aqi/core/station_model.h"

namespace aqi::presentation {

enum class RgbStatusColor : std::uint8_t {
  startup_blue,
  good_green,
  fair_amber,
  poor_orange,
  very_poor_red,
  recovery_cyan,
  fault_magenta,
};

struct RgbSystemFaults {
  bool inventory{};
  bool storage{};
};

struct RgbChannels {
  std::uint8_t red{};
  std::uint8_t green{};
  std::uint8_t blue{};

  [[nodiscard]] friend constexpr bool operator==(const RgbChannels&, const RgbChannels&) = default;
};

/// Applies a bounded physical master-brightness percentage to semantic RGB channels.
/// Percentages above 100 are clamped; zero is an explicit fully-off output.
[[nodiscard]] constexpr RgbChannels scale_brightness(const RgbChannels channels,
                                                     const std::uint8_t percent) noexcept {
  const std::uint16_t bounded_percent = percent > 100U ? 100U : percent;
  const auto scale = [bounded_percent](const std::uint8_t channel) constexpr {
    return static_cast<std::uint8_t>((static_cast<std::uint16_t>(channel) * bounded_percent + 50U) /
                                     100U);
  };
  return {.red = scale(channels.red), .green = scale(channels.green), .blue = scale(channels.blue)};
}

struct RgbStatusFrame {
  RgbStatusColor color{RgbStatusColor::startup_blue};
  RgbChannels channels{};
  core::MonotonicTimeMs next_transition_ms{};
};

/// Converts only complete station generations plus bounded startup/system fault state into the
/// accepted RGB semantics. It retains no pointer into StationModel and performs no device I/O.
class RgbStatusProjector final {
 public:
  void update(const core::StationSnapshot* snapshot, RgbSystemFaults system_faults,
              core::MonotonicTimeMs now_ms) noexcept;
  [[nodiscard]] RgbStatusFrame frame(core::MonotonicTimeMs now_ms) const noexcept;

 private:
  enum class Overlay : std::uint8_t {
    none,
    recovery,
    fault,
  };

  [[nodiscard]] static RgbStatusColor environmental_base(
      const core::StationSnapshot* snapshot) noexcept;
  [[nodiscard]] static Overlay device_overlay(const core::StationSnapshot& snapshot) noexcept;
  [[nodiscard]] RgbStatusFrame base_frame(core::MonotonicTimeMs now_ms) const noexcept;
  [[nodiscard]] RgbStatusFrame startup_frame(core::MonotonicTimeMs now_ms) const noexcept;

  RgbStatusColor target_base_{RgbStatusColor::startup_blue};
  Overlay overlay_{Overlay::none};
  Overlay device_overlay_{Overlay::none};
  RgbChannels transition_from_{};
  core::MonotonicTimeMs startup_started_ms_{};
  core::MonotonicTimeMs base_transition_started_ms_{};
  core::MonotonicTimeMs overlay_not_before_ms_{};
  core::MonotonicTimeMs pattern_started_ms_{};
  bool startup_started_{};
  bool has_complete_model_{};
};

}  // namespace aqi::presentation
