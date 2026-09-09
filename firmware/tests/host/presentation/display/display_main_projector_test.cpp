#include "enenra/presentation/display_main_projector.h"

#include <doctest/doctest.h>

#include <string_view>

namespace {

using enenra::core::ActionId;
using enenra::core::CapabilityId;
using enenra::core::ConditionLevel;
using enenra::core::ConditionResult;
using enenra::core::DriverState;
using enenra::core::FactorId;
using enenra::core::Metric;
using enenra::core::MetricKind;
using enenra::core::MetricQuality;
using enenra::core::MetricValue;
using enenra::core::QualityReason;
using enenra::core::StationDeviceSnapshot;
using enenra::core::StationSnapshot;
using enenra::presentation::DisplayMainProjector;
using enenra::presentation::DisplayMainView;
using enenra::presentation::DisplayTone;

[[nodiscard]] Metric float_metric(const CapabilityId capability, const float value,
                                  const MetricQuality quality = MetricQuality::valid,
                                  const QualityReason reason = QualityReason::none) {
  return {
      .capability = capability,
      .value = MetricValue::from_float(value),
      .timestamp_ms = 1'000U,
      .quality = quality,
      .reason = reason,
      .kind = MetricKind::canonical,
      .provenance = {.producer_id = "test", .source_instance_id = 1U},
      .has_value = true,
  };
}

[[nodiscard]] Metric uint_metric(const CapabilityId capability, const std::uint32_t value,
                                 const MetricQuality quality = MetricQuality::valid,
                                 const QualityReason reason = QualityReason::none) {
  return {
      .capability = capability,
      .value = MetricValue::from_uint32(value),
      .timestamp_ms = 1'000U,
      .quality = quality,
      .reason = reason,
      .kind = MetricKind::canonical,
      .provenance = {.producer_id = "test", .source_instance_id = 1U},
      .has_value = true,
  };
}

[[nodiscard]] ConditionResult condition(const ConditionLevel level, const FactorId factor,
                                        const MetricQuality quality = MetricQuality::valid,
                                        const QualityReason reason = QualityReason::none) {
  return {
      .level = level,
      .factor = factor,
      .quality = quality,
      .reason = reason,
      .has_level = true,
  };
}

void expect(StationSnapshot& snapshot, const CapabilityId capability) {
  snapshot.expected_capabilities |= enenra::core::capability_bit(capability);
}

[[nodiscard]] StationSnapshot snapshot() {
  StationSnapshot result{};
  result.attention.co2 = condition(ConditionLevel::good, FactorId::carbon_dioxide);
  result.attention.particulate = condition(ConditionLevel::good, FactorId::pm2_5);
  result.attention.voc = condition(ConditionLevel::good, FactorId::voc_index);
  result.attention.nox = condition(ConditionLevel::good, FactorId::nox_index);
  result.attention.comfort = condition(ConditionLevel::fair, FactorId::humidity_high);
  result.attention.overall = condition(ConditionLevel::fair, FactorId::humidity_high);
  result.attention.dominant_factor = FactorId::humidity_high;
  result.attention.primary_action = ActionId::reduce_humidity;

  CHECK(result.canonical_metrics.push_back(float_metric(CapabilityId::carbon_dioxide, 642.0F)));
  CHECK(result.canonical_metrics.push_back(
      float_metric(CapabilityId::pm_mass_concentration_2_5, 8.4F)));
  CHECK(result.canonical_metrics.push_back(
      float_metric(CapabilityId::pm_mass_concentration_10, 11.2F)));
  CHECK(result.canonical_metrics.push_back(uint_metric(CapabilityId::voc_index, 93U)));
  CHECK(result.canonical_metrics.push_back(uint_metric(CapabilityId::nox_index, 12U)));
  CHECK(result.canonical_metrics.push_back(float_metric(CapabilityId::temperature, 24.6F)));
  CHECK(result.canonical_metrics.push_back(float_metric(CapabilityId::relative_humidity, 63.4F)));

  expect(result, CapabilityId::carbon_dioxide);
  expect(result, CapabilityId::pm_mass_concentration_2_5);
  expect(result, CapabilityId::pm_mass_concentration_10);
  expect(result, CapabilityId::voc_index);
  expect(result, CapabilityId::nox_index);
  expect(result, CapabilityId::temperature);
  expect(result, CapabilityId::relative_humidity);
  return result;
}

}  // namespace

TEST_CASE("display projection supplies a useful startup state without StationModel") {
  DisplayMainView view{};
  DisplayMainProjector::project(nullptr, 0U, nullptr, view);

  CHECK_EQ(std::string_view{view.overall.data()}, "STARTING");
  CHECK_EQ(std::string_view{view.factor.data()}, "WAITING FOR SENSOR DATA");
  CHECK_EQ(view.overall_tone, DisplayTone::progress);
  CHECK_FALSE(view.has_model);
}

TEST_CASE("display projection creates four semantic cards rather than every metric") {
  const StationSnapshot model = snapshot();
  DisplayMainView view{};
  DisplayMainProjector::project(&model, 2'000U, nullptr, view);

  CHECK_EQ(std::string_view{view.overall.data()}, "FAIR");
  CHECK_EQ(std::string_view{view.factor.data()}, "HUMIDITY HIGH");
  CHECK_EQ(std::string_view{view.cards[0].metrics[0].label.data()}, "CO2");
  CHECK_EQ(std::string_view{view.cards[1].metrics[0].label.data()}, "PM2.5");
  CHECK_EQ(std::string_view{view.cards[1].metrics[1].label.data()}, "PM10");
  CHECK_EQ(std::string_view{view.cards[2].metrics[0].label.data()}, "VOC INDEX");
  CHECK_EQ(std::string_view{view.cards[2].metrics[1].label.data()}, "NOx INDEX");
  CHECK_EQ(std::string_view{view.cards[3].metrics[0].label.data()}, "TEMP");
  CHECK_EQ(std::string_view{view.cards[3].metrics[1].label.data()}, "HUMIDITY");
}

TEST_CASE("display projection labels eCO2 fallback honestly and keeps device fault visible") {
  StationSnapshot model = snapshot();
  model.canonical_metrics[0].quality = MetricQuality::stale;
  CHECK(model.canonical_metrics.push_back(
      uint_metric(CapabilityId::equivalent_carbon_dioxide, 701U)));
  expect(model, CapabilityId::equivalent_carbon_dioxide);
  StationDeviceSnapshot device{};
  device.identity.model = "SCD4x";
  device.health.state = DriverState::unavailable;
  CHECK(model.devices.push_back(device));

  DisplayMainView view{};
  DisplayMainProjector::project(&model, 2'000U, nullptr, view);

  CHECK_EQ(std::string_view{view.cards[0].title.data()}, "eCO2");
  CHECK_EQ(std::string_view{view.cards[0].metrics[0].label.data()}, "eCO2");
  CHECK(view.cards[0].metrics[0].fallback);
  CHECK_EQ(std::string_view{view.cards[0].metrics[0].state.data()}, "PROXY");
  CHECK(view.has_hardware_alert);
  CHECK_EQ(std::string_view{view.hardware.data()}, "! SCD4x unavailable");
}

TEST_CASE("display projection retains warm-up numeric value with explicit state") {
  StationSnapshot model = snapshot();
  model.canonical_metrics[3].quality = MetricQuality::degraded;
  model.canonical_metrics[3].reason = QualityReason::warming_up;
  model.attention.voc = condition(ConditionLevel::good, FactorId::voc_index,
                                  MetricQuality::degraded, QualityReason::warming_up);

  DisplayMainView view{};
  DisplayMainProjector::project(&model, 2'000U, nullptr, view);

  CHECK_EQ(std::string_view{view.cards[2].metrics[0].value.data()}, "93");
  CHECK_EQ(std::string_view{view.cards[2].metrics[0].state.data()}, "WARMING");
  CHECK_EQ(view.cards[2].metrics[0].tone, DisplayTone::progress);
}

TEST_CASE("display projection withdraws stale numeric value") {
  StationSnapshot model = snapshot();
  model.canonical_metrics[0].quality = MetricQuality::stale;

  DisplayMainView view{};
  DisplayMainProjector::project(&model, 20'000U, nullptr, view);

  CHECK_EQ(std::string_view{view.cards[0].metrics[0].value.data()}, "--");
  CHECK_EQ(std::string_view{view.cards[0].metrics[0].state.data()}, "STALE 19s");
}

TEST_CASE("display projection uses the bounded three-hour history suffix") {
  enenra::history::TrendHistoryStorage storage{};
  enenra::history::TrendHistoryService history{storage};
  StationSnapshot first{};
  first.created_at_ms = 1'000U;
  CHECK(first.canonical_metrics.push_back(float_metric(CapabilityId::carbon_dioxide, 600.0F)));
  first.canonical_metrics[0].timestamp_ms = first.created_at_ms;
  expect(first, CapabilityId::carbon_dioxide);
  CHECK_EQ(history.ingest(first), enenra::history::TrendHistoryStatus::ok);

  StationSnapshot second{};
  second.created_at_ms = enenra::history::kTrendBucketDurationMs + 1'000U;
  CHECK(second.canonical_metrics.push_back(float_metric(CapabilityId::carbon_dioxide, 800.0F)));
  second.canonical_metrics[0].timestamp_ms = second.created_at_ms;
  expect(second, CapabilityId::carbon_dioxide);
  CHECK_EQ(history.ingest(second), enenra::history::TrendHistoryStatus::ok);

  DisplayMainView view{};
  DisplayMainProjector::project(&second, second.created_at_ms, &history, view);

  const enenra::presentation::DisplayTrendSeries& trend = view.cards[0].trends[0];
  CHECK(trend.visible);
  CHECK_EQ(trend.point_count, 2U);
  CHECK_NE(trend.points[0], enenra::presentation::DisplayTrendSeries::kGap);
  CHECK_GT(trend.points[1], trend.points[0]);
}
