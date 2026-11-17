#pragma once

/// @file
/// @brief Static capability classification and eligibility for primary human-facing summaries.

#include <array>
#include <cstddef>
#include <cstdint>
#include <string_view>

#include "enenra/core/metric.h"

namespace enenra::presentation {

/// Broad classification; it does not prescribe visual card composition or fallback equivalence.
enum class MetricGroup : std::uint8_t {
  gases,
  particles,
  microclimate,
  auxiliary,
  count,
};

struct MetricPresentationDescriptor {
  core::CapabilityId capability;
  MetricGroup group;
  bool show_in_summary;
};

// UI-040: keep every capability explicit and in CapabilityId order. Visibility grants eligibility
// in the shared selected collection; it does not make unrelated metrics equivalent.
inline constexpr auto kMetricPresentationCatalog = std::to_array<MetricPresentationDescriptor>({
    {core::CapabilityId::carbon_dioxide, MetricGroup::gases, true},
    {core::CapabilityId::temperature, MetricGroup::microclimate, true},
    {core::CapabilityId::relative_humidity, MetricGroup::microclimate, true},
    {core::CapabilityId::atmospheric_pressure, MetricGroup::microclimate, false},
    {core::CapabilityId::pm_mass_concentration_1_0, MetricGroup::particles, false},
    {core::CapabilityId::pm_mass_concentration_2_5, MetricGroup::particles, true},
    {core::CapabilityId::pm_mass_concentration_4_0, MetricGroup::particles, false},
    {core::CapabilityId::pm_mass_concentration_10, MetricGroup::particles, true},
    {core::CapabilityId::pm_number_concentration_0_5, MetricGroup::particles, false},
    {core::CapabilityId::pm_number_concentration_1_0, MetricGroup::particles, false},
    {core::CapabilityId::pm_number_concentration_2_5, MetricGroup::particles, false},
    {core::CapabilityId::pm_number_concentration_4_0, MetricGroup::particles, false},
    {core::CapabilityId::pm_number_concentration_10, MetricGroup::particles, false},
    {core::CapabilityId::typical_particle_size, MetricGroup::particles, false},
    {core::CapabilityId::total_volatile_organic_compounds, MetricGroup::gases, true},
    {core::CapabilityId::equivalent_carbon_dioxide, MetricGroup::gases, true},
    {core::CapabilityId::absolute_humidity, MetricGroup::microclimate, false},
    {core::CapabilityId::co2_condition, MetricGroup::auxiliary, false},
    {core::CapabilityId::particulate_condition, MetricGroup::auxiliary, false},
    {core::CapabilityId::voc_condition, MetricGroup::auxiliary, false},
    {core::CapabilityId::comfort_condition, MetricGroup::auxiliary, false},
    {core::CapabilityId::overall_attention, MetricGroup::auxiliary, false},
    {core::CapabilityId::dominant_factor, MetricGroup::auxiliary, false},
    {core::CapabilityId::primary_action, MetricGroup::auxiliary, false},
    {core::CapabilityId::voc_index, MetricGroup::gases, true},
    {core::CapabilityId::nox_index, MetricGroup::gases, true},
    {core::CapabilityId::nox_condition, MetricGroup::auxiliary, false},
    {core::CapabilityId::formaldehyde, MetricGroup::gases, true},
    {core::CapabilityId::formaldehyde_condition, MetricGroup::auxiliary, false},
});

static_assert(
    [] {
      if (kMetricPresentationCatalog.size() !=
          static_cast<std::size_t>(core::CapabilityId::count)) {
        return false;
      }
      for (std::size_t index = 0U; index < kMetricPresentationCatalog.size(); ++index) {
        if (static_cast<std::size_t>(kMetricPresentationCatalog[index].capability) != index ||
            kMetricPresentationCatalog[index].group >= MetricGroup::count) {
          return false;
        }
      }
      return true;
    }(),
    "Every capability must have exactly one ordered presentation descriptor");

/// Compile-time capacities follow the same eligibility table without a separate maintained limit.
inline constexpr auto kSummaryGroupCapacities = [] {
  std::array<std::size_t, static_cast<std::size_t>(MetricGroup::count)> capacities{};
  for (const auto& descriptor : kMetricPresentationCatalog) {
    if (descriptor.show_in_summary) {
      ++capacities[static_cast<std::size_t>(descriptor.group)];
    }
  }
  return capacities;
}();

[[nodiscard]] constexpr std::size_t summary_group_capacity(const MetricGroup group) noexcept {
  const auto index = static_cast<std::size_t>(group);
  return index < kSummaryGroupCapacities.size() ? kSummaryGroupCapacities[index] : 0U;
}

inline constexpr std::size_t kSummaryMetricCapacity = [] {
  std::size_t count{};
  for (const auto capacity : kSummaryGroupCapacities) {
    count += capacity;
  }
  return count;
}();

inline constexpr auto kSummaryGroupOffsets = [] {
  std::array<std::size_t, kSummaryGroupCapacities.size()> offsets{};
  std::size_t next{};
  for (std::size_t index = 0U; index < offsets.size(); ++index) {
    offsets[index] = next;
    next += kSummaryGroupCapacities[index];
  }
  return offsets;
}();

/// Start of a group's segment in any flat catalogue-sized projection; unknown groups yield the end.
[[nodiscard]] constexpr std::size_t summary_group_offset(const MetricGroup group) noexcept {
  const auto index = static_cast<std::size_t>(group);
  return index < kSummaryGroupOffsets.size() ? kSummaryGroupOffsets[index] : kSummaryMetricCapacity;
}

/// Returns static, immutable metadata. Unknown IDs return an ineligible auxiliary descriptor.
/// Eligibility affects only Web Status and primary-display selection, never stored measurements,
/// assessment, diagnostics, history or MQTT. Presence/freshness and alternative selection remain
/// responsibilities of EnvironmentSummarySelector (UI-040).
[[nodiscard]] const MetricPresentationDescriptor& metric_presentation_descriptor(
    core::CapabilityId capability) noexcept;

[[nodiscard]] std::string_view to_string(MetricGroup group) noexcept;

}  // namespace enenra::presentation
