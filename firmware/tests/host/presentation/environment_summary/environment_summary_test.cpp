#include "enenra/presentation/environment_summary.h"

#include <doctest/doctest.h>

namespace {

using enenra::core::CapabilityId;
using enenra::core::Metric;
using enenra::core::MetricKind;
using enenra::core::MetricQuality;
using enenra::core::MetricValue;
using enenra::core::QualityReason;
using enenra::core::StationSnapshot;
using enenra::presentation::EnvironmentSummarySelector;

[[nodiscard]] Metric metric(const CapabilityId capability, const float value,
                            const MetricQuality quality = MetricQuality::valid) {
  return {
      .capability = capability,
      .value = MetricValue::from_float(value),
      .timestamp_ms = 1'000U,
      .quality = quality,
      .reason = quality == MetricQuality::valid ? QualityReason::none
                                                : QualityReason::accuracy_not_guaranteed,
      .kind = MetricKind::canonical,
      .has_value = true,
  };
}

void expect(StationSnapshot& snapshot, const CapabilityId capability) {
  snapshot.expected_capabilities |= enenra::core::capability_bit(capability);
}

}  // namespace

TEST_CASE("primary summary prefers measured CO2 over eCO2") {
  StationSnapshot snapshot{};
  expect(snapshot, CapabilityId::carbon_dioxide);
  expect(snapshot, CapabilityId::equivalent_carbon_dioxide);
  CHECK(snapshot.canonical_metrics.push_back(
      metric(CapabilityId::equivalent_carbon_dioxide, 610.0F)));
  CHECK(snapshot.canonical_metrics.push_back(metric(CapabilityId::carbon_dioxide, 480.0F)));

  const auto selection = EnvironmentSummarySelector::select(snapshot);
  CHECK(selection.co2.metric != nullptr);
  if (selection.co2.metric == nullptr) {
    return;
  }
  CHECK_EQ(selection.co2.capability, CapabilityId::carbon_dioxide);
  CHECK_FALSE(selection.co2.fallback);
}

TEST_CASE("WEB-012 formaldehyde stays independent of preferred VOC and NOx") {
  StationSnapshot snapshot{};
  expect(snapshot, CapabilityId::formaldehyde);
  CHECK(snapshot.canonical_metrics.push_back(metric(CapabilityId::voc_index, 120.0F)));
  CHECK(snapshot.canonical_metrics.push_back(metric(CapabilityId::nox_index, 10.0F)));
  const auto selection = EnvironmentSummarySelector::select(snapshot);
  CHECK_EQ(selection.voc.capability, CapabilityId::voc_index);
  CHECK_EQ(selection.nox.capability, CapabilityId::nox_index);
  CHECK_EQ(selection.formaldehyde.capability, CapabilityId::formaldehyde);
  CHECK(selection.formaldehyde.expected);
  CHECK(selection.formaldehyde.metric == nullptr);
  CHECK_FALSE(selection.formaldehyde.fallback);
}

TEST_CASE("primary summary uses honestly identified current fallback") {
  StationSnapshot snapshot{};
  expect(snapshot, CapabilityId::carbon_dioxide);
  expect(snapshot, CapabilityId::equivalent_carbon_dioxide);
  CHECK(snapshot.canonical_metrics.push_back(
      metric(CapabilityId::carbon_dioxide, 480.0F, MetricQuality::stale)));
  CHECK(snapshot.canonical_metrics.push_back(
      metric(CapabilityId::equivalent_carbon_dioxide, 610.0F)));

  const auto selection = EnvironmentSummarySelector::select(snapshot);
  CHECK(selection.co2.metric != nullptr);
  if (selection.co2.metric == nullptr) {
    return;
  }
  CHECK_EQ(selection.co2.capability, CapabilityId::equivalent_carbon_dioxide);
  CHECK(selection.co2.fallback);
}

TEST_CASE("primary summary prefers VOC Index without suppressing independent NOx") {
  StationSnapshot snapshot{};
  expect(snapshot, CapabilityId::voc_index);
  expect(snapshot, CapabilityId::total_volatile_organic_compounds);
  expect(snapshot, CapabilityId::nox_index);
  CHECK(snapshot.canonical_metrics.push_back(
      metric(CapabilityId::total_volatile_organic_compounds, 35.0F)));
  CHECK(snapshot.canonical_metrics.push_back(metric(CapabilityId::voc_index, 94.0F)));
  CHECK(snapshot.canonical_metrics.push_back(metric(CapabilityId::nox_index, 12.0F)));

  const auto selection = EnvironmentSummarySelector::select(snapshot);
  CHECK(selection.voc.metric != nullptr);
  if (selection.voc.metric == nullptr) {
    return;
  }
  CHECK_EQ(selection.voc.capability, CapabilityId::voc_index);
  CHECK_FALSE(selection.voc.fallback);
  CHECK(selection.nox.metric != nullptr);
  if (selection.nox.metric == nullptr) {
    return;
  }
  CHECK_EQ(selection.nox.capability, CapabilityId::nox_index);
}

TEST_CASE("independent paired metrics remain independently representable") {
  StationSnapshot snapshot{};
  expect(snapshot, CapabilityId::pm_mass_concentration_2_5);
  expect(snapshot, CapabilityId::pm_mass_concentration_10);
  expect(snapshot, CapabilityId::temperature);
  expect(snapshot, CapabilityId::relative_humidity);

  const auto selection = EnvironmentSummarySelector::select(snapshot);
  CHECK(selection.pm2_5.selected());
  CHECK(selection.pm10.selected());
  CHECK(selection.temperature.selected());
  CHECK(selection.relative_humidity.selected());
  CHECK(selection.pm2_5.metric == nullptr);
  CHECK(selection.pm10.metric == nullptr);
}
