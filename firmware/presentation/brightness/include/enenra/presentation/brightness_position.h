#pragma once

/// @file
/// @brief Shared brightness scale. Each output supplies its own four calibration points.

#include <algorithm>
#include <array>
#include <cstdint>

namespace enenra::presentation {

enum class BrightnessLevel : std::uint8_t { night, low, medium, high };

/// One thousand steps per interval. Position zero means Night, never power off.
class BrightnessPosition final {
 public:
  constexpr BrightnessPosition(BrightnessLevel level) noexcept
      : BrightnessPosition(static_cast<unsigned>(level) * 1000U) {}
  constexpr explicit BrightnessPosition(unsigned position) noexcept
      : position_(static_cast<std::uint16_t>(std::min(position, 3000U))) {}

  [[nodiscard]] constexpr std::uint16_t map(
      const std::array<std::uint16_t, 4>& points) const noexcept {
    const unsigned i = std::min(position_ / 1000U, 2U);
    const unsigned fraction = position_ - (i * 1000U);
    return static_cast<std::uint16_t>(
        (points[i] * (1000U - fraction) + points[i + 1U] * fraction + 500U) / 1000U);
  }

  friend constexpr bool operator==(BrightnessPosition, BrightnessPosition) = default;

 private:
  std::uint16_t position_;
};

/// Zero uses the output's usual startup, manual or scheduled transition.
struct BrightnessTarget {
  BrightnessPosition position;
  std::uint16_t fade_ms{};
};

}  // namespace enenra::presentation
