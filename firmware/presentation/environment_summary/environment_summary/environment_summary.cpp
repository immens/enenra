#include "enenra/presentation/environment_summary.h"

namespace enenra::presentation {
namespace {

[[nodiscard]] constexpr bool expected(const core::CapabilityMask mask,
                                      const core::CapabilityId capability) noexcept {
  return (mask & core::capability_bit(capability)) != 0U;
}

[[nodiscard]] bool usable(const core::Metric* const metric) noexcept {
  return metric != nullptr && metric->has_value && core::is_current(metric->quality);
}

}  // namespace

SummaryMetricChoice EnvironmentSummarySelector::choose_alternative(
    const core::StationSnapshot& snapshot,
    const std::span<const core::CapabilityId> capabilities) noexcept {
  for (std::size_t index = 0U; index < capabilities.size(); ++index) {
    const core::CapabilityId capability = capabilities[index];
    const core::Metric* const metric = snapshot.find_canonical(capability);
    if (usable(metric)) {
      return {
          .capability = capability,
          .metric = metric,
          .expected = expected(snapshot.expected_capabilities, capability),
          .fallback = index != 0U,
      };
    }
  }

  // Preserve the preferred observed state (for example stale/warming without a numeric value)
  // only when no alternative has a current usable observation.
  for (std::size_t index = 0U; index < capabilities.size(); ++index) {
    const core::CapabilityId capability = capabilities[index];
    const core::Metric* const metric = snapshot.find_canonical(capability);
    if (metric != nullptr) {
      return {
          .capability = capability,
          .metric = metric,
          .expected = expected(snapshot.expected_capabilities, capability),
          .fallback = index != 0U,
      };
    }
  }

  for (std::size_t index = 0U; index < capabilities.size(); ++index) {
    const core::CapabilityId capability = capabilities[index];
    if (expected(snapshot.expected_capabilities, capability)) {
      return {.capability = capability, .expected = true, .fallback = index != 0U};
    }
  }
  return {};
}

SummaryMetricChoice EnvironmentSummarySelector::choose_independent(
    const core::StationSnapshot& snapshot, const core::CapabilityId capability) noexcept {
  const core::Metric* const metric = snapshot.find_canonical(capability);
  const bool capability_expected = expected(snapshot.expected_capabilities, capability);
  if (metric == nullptr && !capability_expected) {
    return {};
  }
  return {
      .capability = capability,
      .metric = metric,
      .expected = capability_expected,
      .fallback = false,
  };
}

EnvironmentSummarySelection EnvironmentSummarySelector::select(
    const core::StationSnapshot& snapshot) noexcept {
  return {
      .co2 = choose_alternative(snapshot, kCo2SummaryPriority),
      .voc = choose_alternative(snapshot, kVocSummaryPriority),
      .pm2_5 = choose_independent(snapshot, core::CapabilityId::pm_mass_concentration_2_5),
      .pm10 = choose_independent(snapshot, core::CapabilityId::pm_mass_concentration_10),
      .nox = choose_independent(snapshot, core::CapabilityId::nox_index),
      .formaldehyde = choose_independent(snapshot, core::CapabilityId::formaldehyde),
      .temperature = choose_independent(snapshot, core::CapabilityId::temperature),
      .relative_humidity = choose_independent(snapshot, core::CapabilityId::relative_humidity),
  };
}

}  // namespace enenra::presentation
