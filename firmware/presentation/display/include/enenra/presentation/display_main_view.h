#pragma once

/// @file
/// @brief Fixed, LVGL-independent primary-display view value.

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

#include "enenra/presentation/metric_presentation.h"
#include "enenra/weather/weather_condition.h"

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

enum class DisplayQualityMark : std::uint8_t {
  none,
  limited,
  warming,
  stale,
  invalid,
  unavailable,
};

template <std::size_t Capacity>
using DisplayText = std::array<char, Capacity>;

struct DisplayMetricLine {
  DisplayText<16> label{};
  DisplayText<16> value{};
  DisplayText<8> unit{};
  DisplayText<16> state{};
  DisplayTone tone{DisplayTone::neutral};
  DisplayQualityMark quality_mark{DisplayQualityMark::none};
  bool visible{};
  DisplayTone emphasis{DisplayTone::neutral};

  [[nodiscard]] bool operator==(const DisplayMetricLine&) const noexcept = default;
};

/// A three-hour window with the newest bucket at the right. Values in [0, 1000] are normalized.
struct DisplayTrendSeries {
  static constexpr std::size_t kPointCapacity = 36U;
  static constexpr std::int16_t kGap = -1;

  std::array<std::int16_t, kPointCapacity> points{};
  core::CapabilityId capability{};
  DisplayTone tone{DisplayTone::neutral};
  bool visible{};
  bool accuracy_limited{};

  [[nodiscard]] bool operator==(const DisplayTrendSeries&) const noexcept = default;
};

struct DisplaySummaryCard {
  MetricGroup group{MetricGroup::auxiliary};
  DisplayText<16> title{};
  DisplayText<16> condition{};
  DisplayTone tone{DisplayTone::neutral};
  bool visible{};

  [[nodiscard]] bool operator==(const DisplaySummaryCard&) const noexcept = default;
};

enum class DisplayNetwork : std::uint8_t { none, connected, offline, setup };

/// Device attention, network state and fresh weather can appear together.
struct DisplayStatusBar {
  DisplayText<6> clock{"--:--"};
  DisplayText<8> temperature{};  // "-150°C" plus the terminator in UTF-8.
  weather::WeatherCondition condition{};
  DisplayNetwork network{};
  bool device_fault{};
  bool operator==(const DisplayStatusBar&) const noexcept = default;
};

/// Complete latest-only value copied across the station/GUI task boundary.
struct DisplayMainView {
  DisplayText<16> overall{};
  DisplayText<32> factor{};
  DisplayStatusBar bar{};
  std::array<DisplaySummaryCard, static_cast<std::size_t>(MetricGroup::count)> cards{};
  std::array<DisplayMetricLine, kSummaryMetricCapacity> metric_lines{};
  std::array<DisplayTrendSeries, kSummaryMetricCapacity> trend_series{};
  DisplayTone overall_tone{DisplayTone::neutral};
  bool has_model{};

  /// Group spans borrow this value's contiguous storage; no pointer survives a queue copy.
  [[nodiscard]] std::span<DisplayMetricLine> metrics_for(MetricGroup group) noexcept {
    return std::span{metric_lines}.subspan(summary_group_offset(group),
                                           summary_group_capacity(group));
  }
  [[nodiscard]] std::span<const DisplayMetricLine> metrics_for(MetricGroup group) const noexcept {
    return std::span{metric_lines}.subspan(summary_group_offset(group),
                                           summary_group_capacity(group));
  }
  [[nodiscard]] std::span<DisplayTrendSeries> trends_for(MetricGroup group) noexcept {
    return std::span{trend_series}.subspan(summary_group_offset(group),
                                           summary_group_capacity(group));
  }
  [[nodiscard]] std::span<const DisplayTrendSeries> trends_for(MetricGroup group) const noexcept {
    return std::span{trend_series}.subspan(summary_group_offset(group),
                                           summary_group_capacity(group));
  }

  [[nodiscard]] bool operator==(const DisplayMainView&) const noexcept = default;
};

}  // namespace enenra::presentation
