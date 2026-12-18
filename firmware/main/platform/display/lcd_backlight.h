#pragma once

/// @file
/// @brief Active-high LCD backlight on the station's dedicated LEDC channel.

#include <cstdint>

namespace enenra::station {

/// The station initializes the output before display setup. A single owner drives
/// it thereafter. Levels are perceptual thousandths, with zero reserved for boot.
class LcdBacklight final {
 public:
  static constexpr std::uint32_t kDefaultFadeMs = 800U;
  static constexpr std::uint32_t kSegmentMs = 40U;

  /// Claim the pin at zero duty before loading settings.
  void initialize() noexcept;
  /// Enable the GPIO fallback only once the first frame is visible.
  void first_frame_ready() const noexcept;

  /// PWM is available and the previous gradient has finished.
  [[nodiscard]] bool can_update() const noexcept;
  /// Start once from dark, for a calibrated target in [100, 1000]. On failure
  /// the caller can still issue individual levels for a software transition.
  [[nodiscard]] bool start_ramp(std::uint16_t target) noexcept;
  /// Last commanded level, including the endpoint of a running hardware ramp.
  [[nodiscard]] std::uint16_t level() const noexcept { return level_; }
  /// Interpolate to the next sample in [0, 1000] within one GUI interval.
  [[nodiscard]] bool fade_to(std::uint16_t level) noexcept;

 private:
  std::int64_t busy_until_us_{};
  std::uint16_t level_{};
  bool pwm_ready_{};
};

}  // namespace enenra::station
