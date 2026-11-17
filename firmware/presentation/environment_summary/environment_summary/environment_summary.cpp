#include "enenra/presentation/environment_summary.h"

#include "enenra/presentation/metric_presentation.h"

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
  SummaryMetricChoice observed{};
  SummaryMetricChoice expected_choice{};
  for (std::size_t index = 0U; index < capabilities.size(); ++index) {
    const auto capability = capabilities[index];
    if (!metric_presentation_descriptor(capability).show_in_summary) {
      continue;
    }
    const auto* metric = snapshot.find_canonical(capability);
    const SummaryMetricChoice choice{
        .capability = capability, .metric = metric, .fallback = index != 0U};
    if (usable(metric)) {
      return choice;
    }
    // A preferred observed state outranks an expected-only placeholder when no value is current.
    if (metric != nullptr) {
      if (!observed.selected()) {
        observed = choice;
      }
    } else if (!expected_choice.selected() &&
               expected(snapshot.expected_capabilities, capability)) {
      expected_choice = choice;
    }
  }
  return observed.selected() ? observed : expected_choice;
}

SummaryMetricChoice EnvironmentSummarySelector::choose_independent(
    const core::StationSnapshot& snapshot, const core::CapabilityId capability) noexcept {
  if (!metric_presentation_descriptor(capability).show_in_summary) {
    return {};
  }
  const core::Metric* const metric = snapshot.find_canonical(capability);
  const bool capability_expected = expected(snapshot.expected_capabilities, capability);
  if (metric == nullptr && !capability_expected) {
    return {};
  }
  return {
      .capability = capability,
      .metric = metric,
      .fallback = false,
  };
}

const SummaryMetricChoice* EnvironmentSummarySelection::find(
    const core::CapabilityId capability) const noexcept {
  for (const auto& choice : readings.values()) {
    if (choice.capability == capability) {
      return &choice;
    }
  }
  return nullptr;
}

[[nodiscard]] const core::ConditionResult* reading_assessment(
    const core::AttentionSnapshot& snapshot, const core::CapabilityId capability) noexcept {
  const core::ConditionResult* result{};
  switch (capability) {
    case core::CapabilityId::carbon_dioxide:
      result = &snapshot.co2;
      break;
    case core::CapabilityId::pm_mass_concentration_2_5:
      result = &snapshot.pm2_5;
      break;
    case core::CapabilityId::pm_mass_concentration_10:
      result = &snapshot.pm10;
      break;
    case core::CapabilityId::voc_index:
    case core::CapabilityId::total_volatile_organic_compounds:
      result = &snapshot.voc;
      break;
    case core::CapabilityId::nox_index:
      result = &snapshot.nox;
      break;
    case core::CapabilityId::formaldehyde:
      result = &snapshot.formaldehyde;
      break;
    case core::CapabilityId::temperature:
      result = &snapshot.temperature;
      break;
    case core::CapabilityId::relative_humidity:
      result = &snapshot.relative_humidity;
      break;
    default:
      break;
  }
  return result != nullptr && (result->contributor_mask & core::capability_bit(capability)) != 0U
             ? result
             : nullptr;
}

EnvironmentSummarySelection EnvironmentSummarySelector::select(
    const core::StationSnapshot& snapshot) noexcept {
  EnvironmentSummarySelection result{};
  for (const auto& descriptor : kMetricPresentationCatalog) {
    if (!descriptor.show_in_summary) {
      continue;
    }
    SummaryMetricChoice choice{};
    const auto capability = descriptor.capability;
    if (capability == core::CapabilityId::carbon_dioxide ||
        capability == core::CapabilityId::equivalent_carbon_dioxide) {
      choice = choose_alternative(snapshot, kCo2SummaryPriority);
    } else if (capability == core::CapabilityId::voc_index ||
               capability == core::CapabilityId::total_volatile_organic_compounds) {
      choice = choose_alternative(snapshot, kVocSummaryPriority);
    } else {
      choice = choose_independent(snapshot, capability);
    }
    if (choice.selected() && result.find(choice.capability) == nullptr) {
      // At most one result per eligible catalogue entry: fixed capacity follows that same table.
      static_cast<void>(result.readings.push_back(choice));
    }
  }
  return result;
}

}  // namespace enenra::presentation
