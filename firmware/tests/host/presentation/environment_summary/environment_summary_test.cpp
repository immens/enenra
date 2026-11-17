#include "enenra/presentation/environment_summary.h"

#include <doctest/doctest.h>

namespace {
using namespace enenra;
using core::CapabilityId;
using core::MetricQuality;
using presentation::EnvironmentSummarySelector;

[[nodiscard]] core::Metric metric(const CapabilityId capability, const float value,
                                  const MetricQuality quality = MetricQuality::valid) {
  return {.capability = capability,
          .value = core::MetricValue::from_float(value),
          .timestamp_ms = 1'000U,
          .quality = quality,
          .kind = core::MetricKind::canonical,
          .has_value = true};
}
void expect(core::StationSnapshot& snapshot, const CapabilityId capability) {
  snapshot.expected_capabilities |= core::capability_bit(capability);
}
}  // namespace

TEST_CASE("UI-040 unknown capability IDs cannot become primary-summary readings") {
  for (const auto unknown : {CapabilityId::count, static_cast<CapabilityId>(255U)}) {
    const auto& descriptor = presentation::metric_presentation_descriptor(unknown);
    CHECK_FALSE(descriptor.show_in_summary);
    CHECK_EQ(descriptor.group, presentation::MetricGroup::auxiliary);
  }
}

TEST_CASE("UI-040 hidden readings stay in the complete model without joining a summary") {
  core::StationSnapshot snapshot{};
  for (const auto capability :
       {CapabilityId::atmospheric_pressure, CapabilityId::pm_mass_concentration_1_0,
        CapabilityId::absolute_humidity}) {
    expect(snapshot, capability);
    CHECK(snapshot.canonical_metrics.push_back(metric(capability, 10.0F)));
  }
  CHECK(EnvironmentSummarySelector::select(snapshot).readings.empty());
  CHECK_EQ(snapshot.canonical_metrics.size(), 3U);
}

TEST_CASE("primary summary prefers measured CO2 without emitting its alternative twice") {
  core::StationSnapshot snapshot{};
  CHECK(snapshot.canonical_metrics.push_back(
      metric(CapabilityId::equivalent_carbon_dioxide, 610.0F)));
  CHECK(snapshot.canonical_metrics.push_back(metric(CapabilityId::carbon_dioxide, 480.0F)));
  const auto selection = EnvironmentSummarySelector::select(snapshot);
  CHECK(selection.find(CapabilityId::carbon_dioxide) != nullptr);
  if (selection.find(CapabilityId::carbon_dioxide) == nullptr) return;
  CHECK_FALSE(selection.find(CapabilityId::carbon_dioxide)->fallback);
  CHECK(selection.find(CapabilityId::equivalent_carbon_dioxide) == nullptr);
  CHECK_EQ(selection.readings.size(), 1U);
}

TEST_CASE(
    "primary summary uses an honestly identified current fallback over stale preferred data") {
  core::StationSnapshot snapshot{};
  CHECK(snapshot.canonical_metrics.push_back(
      metric(CapabilityId::carbon_dioxide, 480.0F, MetricQuality::stale)));
  CHECK(snapshot.canonical_metrics.push_back(
      metric(CapabilityId::equivalent_carbon_dioxide, 610.0F)));
  const auto selection = EnvironmentSummarySelector::select(snapshot);
  CHECK(selection.find(CapabilityId::equivalent_carbon_dioxide) != nullptr);
  if (selection.find(CapabilityId::equivalent_carbon_dioxide) == nullptr) return;
  CHECK(selection.find(CapabilityId::equivalent_carbon_dioxide)->fallback);
  CHECK(selection.find(CapabilityId::carbon_dioxide) == nullptr);
}

TEST_CASE("WEB-012 preferred VOC preserves independent NOx and expected unavailable formaldehyde") {
  core::StationSnapshot snapshot{};
  expect(snapshot, CapabilityId::formaldehyde);
  CHECK(snapshot.canonical_metrics.push_back(
      metric(CapabilityId::total_volatile_organic_compounds, 35.0F)));
  CHECK(snapshot.canonical_metrics.push_back(metric(CapabilityId::voc_index, 94.0F)));
  CHECK(snapshot.canonical_metrics.push_back(metric(CapabilityId::nox_index, 12.0F)));
  const auto selection = EnvironmentSummarySelector::select(snapshot);
  CHECK(selection.find(CapabilityId::voc_index) != nullptr);
  if (selection.find(CapabilityId::voc_index) == nullptr) return;
  CHECK_FALSE(selection.find(CapabilityId::voc_index)->fallback);
  CHECK(selection.find(CapabilityId::total_volatile_organic_compounds) == nullptr);
  CHECK(selection.find(CapabilityId::nox_index) != nullptr);
  CHECK(selection.find(CapabilityId::formaldehyde) != nullptr);
  if (selection.find(CapabilityId::formaldehyde) == nullptr) return;
  CHECK(selection.find(CapabilityId::formaldehyde)->metric == nullptr);
  CHECK_EQ(selection.readings.size(), 3U);
}

TEST_CASE("summary preserves observed state ahead of expected-only fallback candidates") {
  core::StationSnapshot snapshot{};
  expect(snapshot, CapabilityId::carbon_dioxide);
  CHECK(snapshot.canonical_metrics.push_back(
      metric(CapabilityId::equivalent_carbon_dioxide, 610.0F, MetricQuality::stale)));
  const auto fallback = EnvironmentSummarySelector::select(snapshot);
  CHECK(fallback.find(CapabilityId::equivalent_carbon_dioxide) != nullptr);
  CHECK(fallback.find(CapabilityId::carbon_dioxide) == nullptr);

  CHECK(snapshot.canonical_metrics.push_back(
      metric(CapabilityId::carbon_dioxide, 480.0F, MetricQuality::stale)));
  const auto preferred = EnvironmentSummarySelector::select(snapshot);
  CHECK(preferred.find(CapabilityId::carbon_dioxide) != nullptr);
  CHECK(preferred.find(CapabilityId::equivalent_carbon_dioxide) == nullptr);
}

TEST_CASE("catalogue summary retains independent expected readings in catalogue order") {
  core::StationSnapshot snapshot{};
  for (const auto capability :
       {CapabilityId::pm_mass_concentration_10, CapabilityId::relative_humidity,
        CapabilityId::temperature, CapabilityId::pm_mass_concentration_2_5})
    expect(snapshot, capability);
  const auto selection = EnvironmentSummarySelector::select(snapshot);
  CHECK_EQ(selection.readings.size(), 4U);
  if (selection.readings.size() != 4U) return;
  CHECK_EQ(selection.readings[0].capability, CapabilityId::temperature);
  CHECK_EQ(selection.readings[1].capability, CapabilityId::relative_humidity);
  CHECK_EQ(selection.readings[2].capability, CapabilityId::pm_mass_concentration_2_5);
  CHECK_EQ(selection.readings[3].capability, CapabilityId::pm_mass_concentration_10);
  for (const auto& choice : selection.readings.values()) {
    CHECK(choice.metric == nullptr);
  }
}
