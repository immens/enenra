#pragma once

/// @file
/// @brief Allocation-free StationModel to RGB status projection.

#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>

#include "enenra/core/configuration.h"
#include "enenra/core/station_model.h"

namespace enenra::presentation {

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
  /// At least one configured service needs a connection reminder.
  bool connection{};
};

struct RgbChannels {
  std::uint8_t red{};
  std::uint8_t green{};
  std::uint8_t blue{};

  [[nodiscard]] friend constexpr bool operator==(const RgbChannels&, const RgbChannels&) = default;
};

enum class IndicatorBrightnessLevel : std::uint8_t {
  off,
  dim,
  normal,
  bright,
};

inline constexpr std::array<core::SettingOption, 4> kIndicatorBrightnessOptions{{
    {.value = static_cast<std::uint8_t>(IndicatorBrightnessLevel::off), .token = "off"},
    {.value = static_cast<std::uint8_t>(IndicatorBrightnessLevel::dim), .token = "dim"},
    {.value = static_cast<std::uint8_t>(IndicatorBrightnessLevel::normal), .token = "normal"},
    {.value = static_cast<std::uint8_t>(IndicatorBrightnessLevel::bright), .token = "bright"},
}};

inline constexpr std::array<std::array<std::uint8_t, 1>, 4> kIndicatorBrightnessValues{{
    {{static_cast<std::uint8_t>(IndicatorBrightnessLevel::off)}},
    {{static_cast<std::uint8_t>(IndicatorBrightnessLevel::dim)}},
    {{static_cast<std::uint8_t>(IndicatorBrightnessLevel::normal)}},
    {{static_cast<std::uint8_t>(IndicatorBrightnessLevel::bright)}},
}};

inline constexpr core::SettingDescriptor kIndicatorBrightnessDescriptor{
    .id = core::SettingId::indicator_brightness_level,
    .key = "indicator.brightness_level",
    .type = core::SettingValueType::enumerated_u8,
    .default_value =
        kIndicatorBrightnessValues[static_cast<std::size_t>(IndicatorBrightnessLevel::bright)],
    .minimum_size = 1,
    .maximum_size = 1,
    .allowed_values = kIndicatorBrightnessOptions,
    .mutability = core::SettingMutability::live,
    .sensitivity = core::SettingSensitivity::non_secret,
    .disclosure = core::SettingDisclosure::ordinary,
};

[[nodiscard]] core::ConfigurationRegistryStatus register_rgb_configuration(
    core::ConfigurationRegistry& registry,
    IndicatorBrightnessLevel product_default = IndicatorBrightnessLevel::bright) noexcept;

struct RgbStatusFrame {
  RgbStatusColor color{RgbStatusColor::startup_blue};
  // Quarter codes cover the calibrated range (peak physical code 48).
  RgbChannels quarters{};
  core::MonotonicTimeMs next_transition_ms{};

  /// Four successive samples average to the requested level. The last is the nearest
  /// physical code, also used by transports that send only one sample.
  [[nodiscard]] RgbChannels sample(std::size_t phase = 3U) const noexcept;
  [[nodiscard]] bool fractional() const noexcept;
};

/// Converts only complete station generations plus bounded startup/system fault state into the
/// accepted RGB semantics. It retains no pointer into StationModel and performs no device I/O.
class RgbStatusProjector final {
 public:
  void set_brightness_level(IndicatorBrightnessLevel level, core::MonotonicTimeMs now_ms) noexcept;
  void update(const core::StationSnapshot* snapshot, RgbSystemFaults system_faults,
              core::MonotonicTimeMs now_ms) noexcept;
  [[nodiscard]] bool room_ready(core::MonotonicTimeMs now_ms) const noexcept {
    return has_complete_model_ && now_ms >= overlay_not_before_ms_;
  }
  [[nodiscard]] RgbStatusFrame frame(core::MonotonicTimeMs now_ms) const noexcept;

 private:
  enum class Overlay : std::uint8_t {
    none,
    connection,
    recovery,
    fault,
  };

  struct Pattern {
    struct Timing;
    Overlay overlay{Overlay::none};
    core::MonotonicTimeMs started_ms{};
    [[nodiscard]] Timing timing() const noexcept;
  };

  void update_base(RgbStatusColor next_base, core::MonotonicTimeMs now_ms) noexcept;
  [[nodiscard]] Pattern pattern_at(core::MonotonicTimeMs now_ms) const noexcept;
  [[nodiscard]] core::MonotonicTimeMs finish_at(core::MonotonicTimeMs now_ms) const noexcept;
  [[nodiscard]] static RgbStatusColor environmental_base(core::ConditionLevel level) noexcept;
  [[nodiscard]] static Overlay device_overlay(const core::StationSnapshot& snapshot) noexcept;
  [[nodiscard]] RgbStatusFrame pattern_frame(core::MonotonicTimeMs now_ms) const noexcept;
  [[nodiscard]] RgbStatusFrame base_frame(core::MonotonicTimeMs now_ms) const noexcept;
  [[nodiscard]] RgbStatusFrame startup_frame(core::MonotonicTimeMs now_ms) const noexcept;

  RgbStatusColor target_base_{RgbStatusColor::startup_blue};
  Pattern finishing_{};
  Pattern requested_{};
  Overlay device_overlay_{Overlay::none};
  core::MonotonicTimeMs connection_not_before_ms_{};
  RgbChannels transition_from_{};
  RgbChannels brightness_from_{};
  core::MonotonicTimeMs brightness_ms_{std::numeric_limits<core::MonotonicTimeMs>::max()};
  core::MonotonicTimeMs startup_started_ms_{};
  core::MonotonicTimeMs base_transition_started_ms_{};
  core::MonotonicTimeMs base_duration_ms_{};
  core::MonotonicTimeMs overlay_not_before_ms_{};
  bool startup_started_{};
  bool has_complete_model_{};
  IndicatorBrightnessLevel brightness_level_{IndicatorBrightnessLevel::bright};
};

}  // namespace enenra::presentation
