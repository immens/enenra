#pragma once

/// @file
/// @brief Station-owned brightness preferences and shared ambient response for LCD and RGB.

#include <cstdint>
#include <optional>

#include "enenra/core/ambient_light.h"
#include "enenra/core/configuration.h"
#include "enenra/presentation/brightness_position.h"

namespace enenra::presentation {

enum class BrightnessMode : std::uint8_t { fixed, scheduled, automatic };

/// Local minutes since midnight in [0, 1440). Night starts inclusively and ends exclusively.
struct BrightnessSettings {
  BrightnessMode mode{BrightnessMode::fixed};
  BrightnessLevel fixed{BrightnessLevel::high};
  BrightnessLevel day{BrightnessLevel::high};
  BrightnessLevel night{BrightnessLevel::night};
  std::uint16_t night_start{23U * 60U};
  std::uint16_t night_end{7U * 60U};
};

/// Automatic mode is offered only on builds with a light driver.
[[nodiscard]] core::ConfigurationRegistryStatus register_brightness_configuration(
    core::ConfigurationRegistry& registry, bool ambient_supported) noexcept;
[[nodiscard]] bool read_brightness_configuration(const core::ConfigurationSnapshot& snapshot,
                                                 BrightnessSettings& result) noexcept;

/// Retains the ambient fraction across outages and changes to the shared limits.
class BrightnessPolicy final {
 public:
  /// Pass nullopt without valid local time. Each output owns its physical response.
  [[nodiscard]] BrightnessTarget target(const BrightnessSettings& settings,
                                        const core::AmbientLightSnapshot& light,
                                        core::MonotonicTimeMs now_ms,
                                        std::optional<std::uint16_t> local_minute) noexcept;

 private:
  enum class Change : std::uint8_t { none, brighter, darker };
  std::uint16_t update_ambient(const core::AmbientLightSnapshot& light,
                               core::MonotonicTimeMs now_ms) noexcept;

  core::MonotonicTimeMs last_sample_ms_{};
  core::MonotonicTimeMs pending_since_ms_{};
  std::uint16_t ambient_{500U};
  Change pending_{Change::none};
  bool initialized_{};
};

}  // namespace enenra::presentation
