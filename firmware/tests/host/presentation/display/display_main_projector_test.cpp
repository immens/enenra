#include "enenra/presentation/display_main_projector.h"

#include <doctest/doctest.h>

#include <string_view>

#include "enenra/presentation/display_diagnostics_projector.h"

namespace {
struct DiagnosticsFixture {
  enenra::core::SystemHealthSnapshot system{};
  enenra::network::NetworkDiagnosticsSnapshot network{};
  enenra::time::WallClockSnapshot time{};
  enenra::weather::WeatherSnapshot weather{};
  enenra::mqtt::PublisherDiagnostics mqtt{};
  enenra::core::PlatformDiagnosticsSnapshot platform{};
  enenra::presentation::DisplayDiagnosticsView output{};

  void project(const enenra::core::StationSnapshot* model = nullptr) {
    enenra::presentation::DisplayDiagnosticsProjector::project(
        model, 2'000U, {system, network, time, weather, mqtt, platform, true}, output);
  }
};
}  // namespace

TEST_CASE("display diagnostics remain usable during blocked startup without current readings") {
  DiagnosticsFixture fixture{};
  fixture.system.project_storage.status = enenra::core::SystemSubsystemStatus::failed;
  fixture.network.station_configured = true;
  fixture.network.runtime.station_state = enenra::network::NetworkStationState::connected;
  fixture.network.station_ipv4 = {enenra::network::Ipv4Address::from_octets(192, 0, 2, 24), true};
  CHECK(fixture.network.accepted_ssid.assign("Example Wi-Fi"));
  CHECK(fixture.network.device_names.mdns_name.assign("enenra-123456.local"));
  fixture.project();
  CHECK_EQ(std::string_view{fixture.output.network_status.data()}, "Connected");
  CHECK_EQ(std::string_view{fixture.output.address.data()}, "192.0.2.24");
  CHECK_EQ(std::string_view{fixture.output.clock.data()}, "Not synchronized");
  CHECK(std::string_view{fixture.output.description.data()}.find("storage") !=
        std::string_view::npos);
  CHECK_EQ(fixture.output.device_count, 0U);
}

TEST_CASE(
    "display network projection withdraws an old IP and separates provisioning from a trial") {
  DiagnosticsFixture fixture{};
  fixture.network.station_configured = true;
  fixture.network.runtime.station_state = enenra::network::NetworkStationState::reconnect_wait;
  fixture.network.runtime.last_failure =
      enenra::network::NetworkPlatformFailure::authentication_rejected;
  fixture.network.station_ipv4 = {enenra::network::Ipv4Address::from_octets(192, 0, 2, 24), true};
  fixture.project();
  CHECK_EQ(std::string_view{fixture.output.network_status.data()}, "Reconnecting");
  CHECK_EQ(std::string_view{fixture.output.address.data()}, "Not available");
  fixture.network.candidate_active = true;
  fixture.project();
  CHECK_EQ(std::string_view{fixture.output.network_status.data()}, "Testing connection");
  fixture.network = {};
  fixture.network.captive_access_active = true;
  fixture.project();
  CHECK_EQ(std::string_view{fixture.output.network_status.data()}, "Local access");
}

TEST_CASE(
    "display diagnostic readings retain units and limited accuracy without showing stale numbers") {
  DiagnosticsFixture fixture{};
  enenra::core::StationSnapshot model{};
  enenra::core::StationDeviceSnapshot device{};
  device.identity.model = "SPS30";
  device.identity.instance_id = 1U;
  device.health.state = enenra::core::DriverState::operational;
  CHECK(model.devices.push_back(device));
  enenra::core::Metric metric{};
  metric.capability = enenra::core::CapabilityId::pm_mass_concentration_2_5;
  metric.value = enenra::core::MetricValue::from_float(1200.0F);
  metric.provenance.source_instance_id = 1U;
  metric.has_value = true;
  metric.quality = enenra::core::MetricQuality::degraded;
  metric.reason = enenra::core::QualityReason::accuracy_not_guaranteed;
  CHECK(model.canonical_metrics.push_back(metric));
  fixture.project(&model);
  const std::string_view readings{fixture.output.devices[0].readings.data()};
  CHECK(readings.find("PM2.5: 1200.0 ug/m3") != std::string_view::npos);
  CHECK(readings.find("Accuracy not guaranteed") != std::string_view::npos);
  model.canonical_metrics.clear();
  metric.quality = enenra::core::MetricQuality::stale;
  metric.reason = enenra::core::QualityReason::none;
  CHECK(model.canonical_metrics.push_back(metric));
  fixture.project(&model);
  CHECK(std::string_view{fixture.output.devices[0].readings.data()}.find("1200") ==
        std::string_view::npos);
  CHECK(std::string_view{fixture.output.devices[0].readings.data()}.find("unavailable") !=
        std::string_view::npos);
  fixture.project();
  CHECK_EQ(fixture.output.device_count, 0U);
  CHECK_EQ(fixture.output.devices[0].model[0], '\0');
}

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
using enenra::presentation::MetricGroup;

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

TEST_CASE(
    "display projection groups selected metrics from the catalogue without fixed per-metric "
    "slots") {
  const StationSnapshot model = snapshot();
  DisplayMainView view{};
  DisplayMainProjector::project(&model, 2'000U, nullptr, view);

  CHECK_EQ(std::string_view{view.overall.data()}, "FAIR");
  CHECK_EQ(std::string_view{view.factor.data()}, "HUMIDITY HIGH");
  CHECK_EQ(std::string_view{view.metrics_for(static_cast<MetricGroup>(0))[0].label.data()}, "CO2");
  CHECK_EQ(std::string_view{view.metrics_for(static_cast<MetricGroup>(1))[0].label.data()},
           "PM2.5");
  CHECK_EQ(std::string_view{view.metrics_for(static_cast<MetricGroup>(1))[1].label.data()}, "PM10");
  CHECK_EQ(std::string_view{view.metrics_for(static_cast<MetricGroup>(0))[1].label.data()},
           "VOC INDEX");
  CHECK_EQ(std::string_view{view.metrics_for(static_cast<MetricGroup>(0))[2].label.data()},
           "NOx INDEX");
  CHECK_EQ(std::string_view{view.metrics_for(static_cast<MetricGroup>(2))[0].label.data()}, "TEMP");
  CHECK_EQ(std::string_view{view.metrics_for(static_cast<MetricGroup>(2))[1].label.data()},
           "HUMIDITY");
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

  CHECK_EQ(std::string_view{view.cards[0].title.data()}, "GASES");
  CHECK_EQ(std::string_view{view.metrics_for(static_cast<MetricGroup>(0))[0].label.data()}, "eCO2");
  CHECK_EQ(std::string_view{view.metrics_for(static_cast<MetricGroup>(0))[0].state.data()},
           "PROXY");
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

  CHECK_EQ(std::string_view{view.metrics_for(static_cast<MetricGroup>(0))[1].value.data()}, "93");
  CHECK_EQ(std::string_view{view.metrics_for(static_cast<MetricGroup>(0))[1].state.data()},
           "WARMING");
  CHECK_EQ(view.metrics_for(static_cast<MetricGroup>(0))[1].tone, DisplayTone::progress);
}

TEST_CASE("display projection withdraws stale numeric value") {
  StationSnapshot model = snapshot();
  model.canonical_metrics[0].quality = MetricQuality::stale;

  DisplayMainView view{};
  DisplayMainProjector::project(&model, 20'000U, nullptr, view);

  CHECK_EQ(std::string_view{view.metrics_for(static_cast<MetricGroup>(0))[0].value.data()}, "--");
  CHECK_EQ(std::string_view{view.metrics_for(static_cast<MetricGroup>(0))[0].state.data()},
           "STALE 19s");
}

TEST_CASE("UI-040 display includes independent formaldehyde and keeps copied group spans local") {
  StationSnapshot model = snapshot();
  CHECK(model.canonical_metrics.push_back(float_metric(CapabilityId::formaldehyde, 12.3F)));
  expect(model, CapabilityId::formaldehyde);
  model.attention.formaldehyde = condition(ConditionLevel::poor, FactorId::formaldehyde);
  model.attention.formaldehyde.contributor_mask =
      enenra::core::capability_bit(CapabilityId::formaldehyde);
  model.attention.dominant_factor = FactorId::formaldehyde;
  DisplayMainView view{};
  DisplayMainProjector::project(&model, 2'000U, nullptr, view);
  const auto gas = view.metrics_for(MetricGroup::gases);
  CHECK_EQ(std::string_view{gas[3].label.data()}, "HCHO");
  CHECK_EQ(std::string_view{gas[3].value.data()}, "12.3");
  CHECK_EQ(std::string_view{view.cards[0].condition.data()}, "POOR");
  CHECK(view.cards[0].attention);
  DisplayMainView copy = view;
  copy.metrics_for(MetricGroup::gases)[3].value[0] = '9';
  CHECK_EQ(std::string_view{view.metrics_for(MetricGroup::gases)[3].value.data()}, "12.3");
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

  const enenra::presentation::DisplayTrendSeries& trend =
      view.trends_for(static_cast<MetricGroup>(0))[0];
  CHECK(trend.visible);
  CHECK_EQ(trend.point_count, 2U);
  CHECK_NE(trend.points[0], enenra::presentation::DisplayTrendSeries::kGap);
  CHECK_GT(trend.points[1], trend.points[0]);
}

TEST_CASE("display projects independent trend gaps and limited quality from common buckets") {
  enenra::history::TrendHistoryStorage storage{};
  enenra::history::TrendHistoryService history{storage};
  StationSnapshot model{};
  for (std::size_t index = 0U; index < 3U; ++index) {
    model = {};
    model.created_at_ms = (index * enenra::history::kTrendBucketDurationMs) + 1'000U;
    auto co2 =
        float_metric(CapabilityId::carbon_dioxide, 600.0F + (50.0F * static_cast<float>(index)));
    co2.timestamp_ms = model.created_at_ms;
    CHECK(model.canonical_metrics.push_back(co2));
    if (index != 1U) {
      auto pm = float_metric(CapabilityId::pm_mass_concentration_2_5, 20.0F,
                             MetricQuality::degraded, QualityReason::accuracy_not_guaranteed);
      pm.timestamp_ms = model.created_at_ms;
      CHECK(model.canonical_metrics.push_back(pm));
    }
    auto hcho = float_metric(CapabilityId::formaldehyde, 12.3F);
    hcho.timestamp_ms = model.created_at_ms;
    CHECK(model.canonical_metrics.push_back(hcho));
    CHECK_EQ(history.ingest(model), enenra::history::TrendHistoryStatus::ok);
  }
  DisplayMainView view{};
  DisplayMainProjector::project(&model, model.created_at_ms, &history, view);
  const auto gases = view.trends_for(MetricGroup::gases);
  const auto particles = view.trends_for(MetricGroup::particles);
  CHECK_EQ(gases[0].point_count, 3U);
  CHECK(gases[0].visible);
  CHECK_FALSE(gases[0].accuracy_limited);
  CHECK(gases[1].visible);
  CHECK_EQ(gases[1].point_count, 3U);
  CHECK(particles[0].visible);
  CHECK(particles[0].accuracy_limited);
  CHECK_EQ(particles[0].points[1], enenra::presentation::DisplayTrendSeries::kGap);
  CHECK_EQ(particles[0].tone, DisplayTone::warning);
}
