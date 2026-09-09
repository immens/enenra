#pragma once

/// @file
/// @brief Fixed, LVGL-independent primary-display view value.

#include <array>
#include <cstddef>
#include <cstdint>

namespace enenra::presentation {

enum class DisplayTone : std::uint8_t {
  neutral,
  good,
  fair,
  poor,
  very_poor,
  progress,
  warning,
  failure,
};

enum class DisplayCardId : std::uint8_t {
  co2,
  particulate,
  gases,
  comfort,
  count,
};

template <std::size_t Capacity>
using DisplayText = std::array<char, Capacity>;

struct DisplayMetricLine {
  DisplayText<16> label{};
  DisplayText<16> value{};
  DisplayText<8> unit{};
  DisplayText<16> state{};
  DisplayTone tone{DisplayTone::neutral};
  bool visible{};
  bool fallback{};

  [[nodiscard]] bool operator==(const DisplayMetricLine&) const noexcept = default;
};

/// One normalized sparkline. Values are in [0, 1000]; -1 is an explicit history gap.
struct DisplayTrendSeries {
  static constexpr std::size_t kPointCapacity = 36U;
  static constexpr std::int16_t kGap = -1;

  std::array<std::int16_t, kPointCapacity> points{};
  std::size_t point_count{};
  DisplayTone tone{DisplayTone::neutral};
  bool visible{};
  bool accuracy_limited{};

  [[nodiscard]] bool operator==(const DisplayTrendSeries&) const noexcept = default;
};

struct DisplaySummaryCard {
  static constexpr std::size_t kMetricCapacity = 3U;
  static constexpr std::size_t kTrendCapacity = 2U;

  DisplayCardId id{DisplayCardId::co2};
  DisplayText<16> title{};
  DisplayText<16> condition{};
  std::array<DisplayMetricLine, kMetricCapacity> metrics{};
  std::array<DisplayTrendSeries, kTrendCapacity> trends{};
  DisplayTone tone{DisplayTone::neutral};
  bool visible{};
  bool attention{};

  [[nodiscard]] bool operator==(const DisplaySummaryCard&) const noexcept = default;
};

/// Complete latest-only value copied across the station/GUI task boundary.
struct DisplayMainView {
  DisplayText<16> overall{};
  DisplayText<32> factor{};
  DisplayText<96> action{};
  DisplayText<64> hardware{};
  std::array<DisplaySummaryCard, static_cast<std::size_t>(DisplayCardId::count)> cards{};
  DisplayTone overall_tone{DisplayTone::neutral};
  bool has_model{};
  bool has_hardware_alert{};

  [[nodiscard]] bool operator==(const DisplayMainView&) const noexcept = default;
};

}  // namespace enenra::presentation
