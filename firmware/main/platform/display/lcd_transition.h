#pragma once

/// @file
/// @brief Perceptual LCD samples between confirmed brightness targets.

#include <algorithm>
#include <cstdint>

namespace enenra::station {

/// One GUI writer. Advance only after the previous LEDC segment has completed.
class LcdTransition final {
 public:
  struct Range {
    std::uint16_t from;
    std::uint16_t to;
    std::uint32_t duration_ms;
  };

  [[nodiscard]] bool active() const noexcept { return range_.to != 0U; }

  /// Sample one interval ahead. A replacement starts at the last completed level.
  /// Tick is the wrapping millisecond GUI clock. Duration and interval are positive.
  std::uint16_t next(const Range request, const std::uint32_t interval,
                     const std::uint32_t tick) noexcept {
    if (request.to != range_.to) {
      range_ = request;
      elapsed_ = interval;
    } else {
      // Absorb normal jitter without catching up a long stall in one visible jump.
      elapsed_ += std::min(tick - last_tick_, 2U * interval);
    }
    last_tick_ = tick;
    if (elapsed_ >= range_.duration_ms) {
      return range_.to;
    }
    // As with RGB, blend linear motion and smoothstep equally. Thousandths
    // keep the cubic and the weighted level within unsigned 32-bit arithmetic.
    const auto t = elapsed_ * 1000U / range_.duration_ms;
    const auto weight = (t * (1'000'000U + t * (3000U - 2U * t)) + 1'000'000U) / 2'000'000U;
    return static_cast<std::uint16_t>((range_.from * (1000U - weight) + range_.to * weight + 500U) /
                                      1000U);
  }

 private:
  Range range_{};
  std::uint32_t elapsed_{};
  std::uint32_t last_tick_{};
};

}  // namespace enenra::station
