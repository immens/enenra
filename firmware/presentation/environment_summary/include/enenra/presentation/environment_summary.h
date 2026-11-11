#pragma once

/// @file
/// @brief Shared semantic metric selection for human-facing primary summaries.

#include <array>
#include <cstddef>
#include <span>

#include "enenra/core/station_model.h"

namespace enenra::presentation {

/// One selected canonical capability from an ordered semantic alternative chain.
///
/// The metric pointer borrows from the supplied StationSnapshot and remains valid only while that
/// snapshot remains valid. `fallback` means that a lower-ranked but still honestly labelled
/// capability was selected; it never authorizes relabelling eCO2 as measured CO2 or tVOC as a VOC
/// Index.
struct SummaryMetricChoice {
  core::CapabilityId capability{core::CapabilityId::count};
  const core::Metric* metric{};
  bool expected{};
  bool fallback{};

  [[nodiscard]] constexpr bool selected() const noexcept {
    return capability != core::CapabilityId::count;
  }
};

/// Stable four-group selection used by primary Web and local-display summaries.
///
/// CO2 and VOC are alternative chains. PM, NOx, temperature, and humidity are independent values:
/// selecting one does not suppress another. Future independent pollutants extend their semantic
/// group explicitly instead of being inserted into an unrelated alternative chain.
struct EnvironmentSummarySelection {
  SummaryMetricChoice co2{};
  SummaryMetricChoice voc{};
  SummaryMetricChoice pm2_5{};
  SummaryMetricChoice pm10{};
  SummaryMetricChoice nox{};
  SummaryMetricChoice formaldehyde{};
  SummaryMetricChoice temperature{};
  SummaryMetricChoice relative_humidity{};
};

class EnvironmentSummarySelector final {
 public:
  [[nodiscard]] static EnvironmentSummarySelection select(
      const core::StationSnapshot& snapshot) noexcept;

 private:
  [[nodiscard]] static SummaryMetricChoice choose_alternative(
      const core::StationSnapshot& snapshot,
      std::span<const core::CapabilityId> capabilities) noexcept;
  [[nodiscard]] static SummaryMetricChoice choose_independent(
      const core::StationSnapshot& snapshot, core::CapabilityId capability) noexcept;
};

inline constexpr std::array<core::CapabilityId, 2> kCo2SummaryPriority{
    core::CapabilityId::carbon_dioxide,
    core::CapabilityId::equivalent_carbon_dioxide,
};

inline constexpr std::array<core::CapabilityId, 2> kVocSummaryPriority{
    core::CapabilityId::voc_index,
    core::CapabilityId::total_volatile_organic_compounds,
};

}  // namespace enenra::presentation
