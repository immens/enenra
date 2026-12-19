#include "enenra/presentation/display_main_projector.h"

#include <doctest/doctest.h>

#include <array>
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
  bool web_running{true};

  void project(const enenra::core::StationSnapshot* model = nullptr) {
    enenra::presentation::DisplayDiagnosticsProjector::project(
        model, 2'000U, {system, network, time, weather, mqtt, platform, web_running}, output);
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
  CHECK_EQ(std::string_view{fixture.output.storage_blocker.data()},
           "Project storage is unreadable.");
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
  CHECK(std::string_view{fixture.output.network_description.data()}.find("Web is unreachable") !=
        std::string_view::npos);
  fixture.network.candidate_active = true;
  fixture.project();
  CHECK_EQ(std::string_view{fixture.output.network_status.data()}, "Testing connection");
  fixture.network = {};
  fixture.network.captive_access_active = true;
  fixture.project();
  CHECK_EQ(std::string_view{fixture.output.network_status.data()}, "Local access");
  fixture.network.runtime.station_state = enenra::network::NetworkStationState::connected;
  fixture.web_running = false;
  fixture.project();
  CHECK(std::string_view{fixture.output.network_description.data()}.find("Web is unavailable") !=
        std::string_view::npos);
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
  metric.timestamp_ms = 1'000U;
  CHECK(model.canonical_metrics.push_back(metric));
  fixture.project(&model);
  CHECK_EQ(fixture.output.devices[0].reading_count, 1U);
  const auto& reading = fixture.output.readings[0];
  CHECK_EQ(std::string_view{reading.measurement.data()}, "PM2.5: 1200.0 ug/m3");
  CHECK_EQ(std::string_view{reading.detail.data()}, "Accuracy limited / 1 s ago");
  CHECK_EQ(reading.tone, enenra::presentation::DisplayTone::warning);
  using enenra::core::MetricQuality;
  using enenra::core::QualityReason;
  using enenra::presentation::DisplayTone;
  const auto check_tone = [&](MetricQuality quality, QualityReason reason, DisplayTone expected) {
    model.canonical_metrics.clear();
    metric.quality = quality;
    metric.reason = reason;
    CHECK(model.canonical_metrics.push_back(metric));
    fixture.project(&model);
    CHECK_EQ(reading.tone, expected);
  };
  check_tone(MetricQuality::stale, QualityReason::none, DisplayTone::warning);
  CHECK_EQ(std::string_view{reading.measurement.data()}, "PM2.5: --");
  CHECK_EQ(std::string_view{reading.detail.data()}, "Stale / 1 s ago");
  check_tone(MetricQuality::invalid, QualityReason::none, DisplayTone::failure);
  check_tone(MetricQuality::unavailable, QualityReason::none, DisplayTone::failure);
  check_tone(MetricQuality::degraded, QualityReason::warming_up, DisplayTone::progress);
  check_tone(MetricQuality::degraded, QualityReason::warming_window, DisplayTone::progress);
  check_tone(MetricQuality::valid, QualityReason::none, DisplayTone::neutral);
  CHECK_EQ(std::string_view{reading.detail.data()}, "Valid / 1 s ago");
  fixture.project();
  CHECK_EQ(fixture.output.device_count, 0U);
  CHECK_EQ(fixture.output.devices[0].model[0], '\0');
}

TEST_CASE("display device paging can reach every canonical reading from an SPS30") {
  using enenra::core::CapabilityId;
  DiagnosticsFixture fixture{};
  enenra::core::StationSnapshot model{};
  enenra::core::StationDeviceSnapshot device{};
  device.identity.model = "SHT45";
  device.identity.instance_id = 1U;
  CHECK(model.devices.push_back(device));
  device.identity.model = "SPS30";
  device.identity.instance_id = 2U;
  device.health.state = enenra::core::DriverState::operational;
  device.health.device_status.available = true;
  device.health.device_status.fault_mask = 1U;
  CHECK(model.devices.push_back(device));

  enenra::core::Metric metric{};
  metric.capability = CapabilityId::temperature;
  metric.value = enenra::core::MetricValue::from_float(22.5F);
  metric.provenance.source_instance_id = 1U;
  metric.has_value = true;
  metric.quality = enenra::core::MetricQuality::valid;
  CHECK(model.canonical_metrics.push_back(metric));
  metric.provenance.source_instance_id = 2U;
  constexpr std::array capabilities{
      CapabilityId::pm_mass_concentration_1_0,   CapabilityId::pm_mass_concentration_2_5,
      CapabilityId::pm_mass_concentration_4_0,   CapabilityId::pm_mass_concentration_10,
      CapabilityId::pm_number_concentration_0_5, CapabilityId::pm_number_concentration_1_0,
      CapabilityId::pm_number_concentration_2_5, CapabilityId::pm_number_concentration_4_0,
      CapabilityId::pm_number_concentration_10,  CapabilityId::typical_particle_size,
  };
  for (const auto capability : capabilities) {
    metric.capability = capability;
    CHECK(model.canonical_metrics.push_back(metric));
  }
  fixture.project(&model);
  const auto& sps30 = fixture.output.devices[1];
  CHECK_EQ(sps30.first_reading, 1U);
  CHECK_EQ(sps30.reading_count, capabilities.size());
  CHECK(sps30.fault);
  const std::string_view last{fixture.output.readings[10].measurement.data()};
  CHECK(last.starts_with("PARTICLE SIZE: "));
}

TEST_CASE("display device readings include the integer gas indices") {
  using enenra::core::CapabilityId;
  using enenra::core::MetricQuality;
  DiagnosticsFixture fixture{};
  enenra::core::StationSnapshot model{};
  enenra::core::StationDeviceSnapshot device{};
  device.identity.model = "SGP41";
  device.identity.instance_id = 1U;
  CHECK(model.devices.push_back(device));

  enenra::core::Metric metric{};
  metric.capability = CapabilityId::voc_index;
  metric.value = enenra::core::MetricValue::from_uint32(93U);
  metric.provenance.source_instance_id = 1U;
  metric.timestamp_ms = 1'000U;
  metric.has_value = true;
  metric.quality = MetricQuality::valid;
  metric.reason = enenra::core::QualityReason::none;
  CHECK(model.canonical_metrics.push_back(metric));
  metric.capability = CapabilityId::nox_index;
  metric.value = enenra::core::MetricValue::from_uint32(12U);
  metric.quality = MetricQuality::stale;
  CHECK(model.canonical_metrics.push_back(metric));

  fixture.project(&model);
  CHECK_EQ(fixture.output.devices[0].reading_count, 2U);
  const auto& readings = fixture.output.readings;
  CHECK_EQ(std::string_view{readings[0].measurement.data()}, "VOC INDEX: 93 index");
  CHECK_EQ(std::string_view{readings[0].detail.data()}, "Valid / 1 s ago");
  CHECK_EQ(readings[0].tone, enenra::presentation::DisplayTone::neutral);
  CHECK_EQ(std::string_view{readings[1].measurement.data()}, "NOx INDEX: --");
  CHECK_EQ(std::string_view{readings[1].detail.data()}, "Stale / 1 s ago");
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

TEST_CASE("Status separates the clock, setup and connection from fresh outdoor data") {
  using namespace enenra::weather;
  WeatherSnapshot weather{};
  const auto initial = DisplayMainProjector::status_bar(std::nullopt, true, false, weather);
  CHECK_EQ(std::string_view{initial.clock.data()}, "--:--");
  CHECK_EQ(initial.temperature.front(), '\0');
  WeatherProfile profile{};
  profile.name = "WeatherAPI.com";
  weather.profile = &profile;
  weather.state = WeatherServiceState::ready;
  weather.current_freshness = WeatherFreshness::fresh;
  auto& current = weather.data.current;
  current.air_temperature_c = -4.4F;
  current.condition = WeatherCondition::snow;
  const auto bar = [&] { return DisplayMainProjector::status_bar(65U, true, false, weather); };
  CHECK_EQ(bar().temperature.front(), '\0');
  current.fields = field_bit(WeatherField::air_temperature);
  CHECK_EQ(bar().condition, WeatherCondition::unknown);
  current.fields |= field_bit(WeatherField::condition);
  const auto fresh = bar();
  CHECK_EQ(std::string_view{fresh.clock.data()}, "01:05");
  CHECK_EQ(std::string_view{fresh.temperature.data()}, "-4°C");
  CHECK_EQ(fresh.condition, WeatherCondition::snow);
  const auto offline = DisplayMainProjector::status_bar(0U, false, false, weather);
  CHECK_EQ(std::string_view{offline.clock.data()}, "00:00");
  CHECK_EQ(offline.network, enenra::presentation::DisplayNetwork::offline);
  CHECK_EQ(offline.temperature, fresh.temperature);
  CHECK_EQ(offline.condition, fresh.condition);
  for (const bool connected : {true, false}) {
    const auto setup = DisplayMainProjector::status_bar(0U, connected, true, weather);
    CHECK_EQ(setup.temperature, fresh.temperature);
    CHECK_EQ(setup.condition, fresh.condition);
    CHECK_EQ(setup.network, enenra::presentation::DisplayNetwork::setup);
  }
  weather.state = WeatherServiceState::provider_failed;
  CHECK_EQ(bar().temperature.front(), '\0');
  weather.state = WeatherServiceState::ready;
  for (const auto age : {WeatherFreshness::stale, WeatherFreshness::expired}) {
    weather.current_freshness = age;
    CHECK_EQ(bar().temperature.front(), '\0');
    CHECK_EQ(bar().condition, WeatherCondition::unknown);
  }
}

TEST_CASE("display projection supplies a useful startup state without StationModel") {
  DisplayMainView view{};
  DisplayMainProjector::project(nullptr, 0U, nullptr, view);

  CHECK_EQ(std::string_view{view.overall.data()}, "Starting");
  CHECK_EQ(std::string_view{view.factor.data()}, "Waiting for data");
  CHECK_EQ(view.overall_tone, DisplayTone::progress);
  CHECK_FALSE(view.has_model);
}

TEST_CASE(
    "display projection groups selected metrics from the catalogue without fixed per-metric "
    "slots") {
  const StationSnapshot model = snapshot();
  DisplayMainView view{};
  DisplayMainProjector::project(&model, 2'000U, nullptr, view);

  CHECK_EQ(std::string_view{view.overall.data()}, "Fair");
  CHECK_EQ(std::string_view{view.factor.data()}, "High humidity");
  CHECK_EQ(std::string_view{view.metrics_for(static_cast<MetricGroup>(0))[0].label.data()}, "CO2");
  CHECK_EQ(std::string_view{view.metrics_for(static_cast<MetricGroup>(1))[0].label.data()},
           "PM2.5");
  CHECK_EQ(std::string_view{view.metrics_for(static_cast<MetricGroup>(1))[1].label.data()}, "PM10");
  CHECK_EQ(std::string_view{view.metrics_for(static_cast<MetricGroup>(0))[1].label.data()}, "VOC");
  CHECK_EQ(std::string_view{view.metrics_for(static_cast<MetricGroup>(0))[2].label.data()}, "NOx");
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
  enenra::presentation::DisplayStatusBar bar{};
  bar.clock = {"12:34"};
  bar.network = enenra::presentation::DisplayNetwork::setup;
  bar.temperature = {"-4°C"};
  bar.condition = enenra::weather::WeatherCondition::rain;
  DisplayMainProjector::project(&model, 2'000U, nullptr, view, nullptr, bar);

  CHECK_EQ(std::string_view{view.cards[0].title.data()}, "Gases");
  CHECK_EQ(std::string_view{view.metrics_for(static_cast<MetricGroup>(0))[0].label.data()}, "eCO2");
  CHECK_EQ(std::string_view{view.metrics_for(static_cast<MetricGroup>(0))[0].state.data()},
           "PROXY");
  CHECK(view.bar.device_fault);
  CHECK_EQ(view.bar.network, bar.network);
  CHECK_EQ(view.bar.clock, bar.clock);
  CHECK_EQ(view.bar.condition, bar.condition);
  CHECK_EQ(view.bar.temperature, bar.temperature);
  model.devices[0].health.state = DriverState::operational;
  DisplayMainProjector::project(&model, 3'000U, nullptr, view, nullptr, bar);
  CHECK_FALSE(view.bar.device_fault);
  model.devices[0].health.device_status.available = true;
  model.devices[0].health.device_status.fault_mask = 1U;
  DisplayMainProjector::project(&model, 4'000U, nullptr, view, nullptr, bar);
  CHECK(view.bar.device_fault);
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
  CHECK_EQ(view.metrics_for(MetricGroup::gases)[1].quality_mark,
           enenra::presentation::DisplayQualityMark::warming);
}

TEST_CASE("display projection withdraws stale numeric value") {
  StationSnapshot model = snapshot();
  model.canonical_metrics[0].quality = MetricQuality::stale;

  DisplayMainView view{};
  DisplayMainProjector::project(&model, 20'000U, nullptr, view);

  CHECK_EQ(std::string_view{view.metrics_for(static_cast<MetricGroup>(0))[0].value.data()}, "--");
  const auto check_age = [&](const enenra::core::MonotonicTimeMs now, std::string_view expected) {
    DisplayMainProjector::project(&model, now, nullptr, view);
    CHECK_EQ(std::string_view{view.metrics_for(MetricGroup::gases)[0].state.data()}, expected);
  };
  check_age(20'000U, "19s");
  check_age(60'999U, "59s");
  check_age(61'000U, "1m");
  check_age(3'601'000U, "1h");
  check_age(36'000'001'000ULL, "9999h+");
  check_age(500U, "");
  CHECK_EQ(view.metrics_for(MetricGroup::gases)[0].quality_mark,
           enenra::presentation::DisplayQualityMark::stale);
}

TEST_CASE("UI-040 display includes independent formaldehyde and keeps copied group spans local") {
  StationSnapshot model = snapshot();
  CHECK(model.canonical_metrics.push_back(float_metric(CapabilityId::formaldehyde, 12.3F)));
  expect(model, CapabilityId::formaldehyde);
  model.attention.formaldehyde = condition(ConditionLevel::poor, FactorId::formaldehyde);
  model.attention.formaldehyde.contributor_mask =
      enenra::core::capability_bit(CapabilityId::formaldehyde);
  model.attention.dominant_factor = FactorId::formaldehyde;
  model.attention.primary_action =
      enenra::core::ActionId::reduce_formaldehyde_sources_and_ventilate_if_outdoor_air_allows;
  DisplayMainView view{};
  DisplayMainProjector::project(&model, 2'000U, nullptr, view);
  const auto gas = view.metrics_for(MetricGroup::gases);
  CHECK_EQ(std::string_view{gas[3].label.data()}, "HCHO");
  CHECK_EQ(std::string_view{gas[3].value.data()}, "12.3");
  CHECK_EQ(std::string_view{view.cards[0].condition.data()}, "Poor");
  CHECK_EQ(gas[3].emphasis, DisplayTone::poor);
  CHECK_EQ(gas[0].emphasis, DisplayTone::neutral);
  CHECK_EQ(std::string_view{view.factor.data()}, "High formaldehyde");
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

  DisplayMainView view{};
  const auto& trend = view.trends_for(MetricGroup::gases)[0];
  constexpr auto gap = enenra::presentation::DisplayTrendSeries::kGap;
  DisplayMainProjector::project(&first, first.created_at_ms, &history, view);
  CHECK(trend.visible);
  CHECK_EQ(trend.points.back(), gap);

  CHECK_EQ(history.ingest(first), enenra::history::TrendHistoryStatus::ok);
  DisplayMainProjector::project(&first, first.created_at_ms, &history, view);
  const auto first_point = trend.points.back();
  CHECK_NE(first_point, gap);
  CHECK_EQ(trend.points[trend.points.size() - 2U], gap);

  StationSnapshot second{};
  second.created_at_ms = enenra::history::kTrendBucketDurationMs + 1'000U;
  CHECK(second.canonical_metrics.push_back(float_metric(CapabilityId::carbon_dioxide, 800.0F)));
  second.canonical_metrics[0].timestamp_ms = second.created_at_ms;
  expect(second, CapabilityId::carbon_dioxide);
  CHECK_EQ(history.ingest(second), enenra::history::TrendHistoryStatus::ok);

  DisplayMainProjector::project(&second, second.created_at_ms, &history, view);
  CHECK(trend.visible);
  CHECK_EQ(trend.points.front(), gap);
  CHECK_EQ(trend.points[trend.points.size() - 2U], first_point);
  CHECK_GT(trend.points.back(), first_point);

  second.created_at_ms += trend.points.size() * enenra::history::kTrendBucketDurationMs;
  second.canonical_metrics[0].timestamp_ms = second.created_at_ms;
  CHECK_EQ(history.ingest(second), enenra::history::TrendHistoryStatus::ok);
  DisplayMainProjector::project(&second, second.created_at_ms, &history, view);
  CHECK_EQ(trend.points[trend.points.size() - 2U], gap);
  CHECK_GT(trend.points.back(), first_point);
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
  CHECK(gases[0].visible);
  CHECK_FALSE(gases[0].accuracy_limited);
  CHECK(gases[1].visible);
  CHECK(particles[0].visible);
  CHECK(particles[0].accuracy_limited);
  CHECK_EQ(particles[0].points[particles[0].points.size() - 2U],
           enenra::presentation::DisplayTrendSeries::kGap);
  CHECK_EQ(particles[0].tone, DisplayTone::neutral);

  DisplayMainView reused{};
  model.canonical_metrics[0].value = enenra::core::MetricValue::from_float(900.0F);
  DisplayMainProjector::project(&model, model.created_at_ms, &history, reused, &view);
  CHECK_EQ(reused.trend_series, view.trend_series);
  CHECK_NE(reused.metric_lines, view.metric_lines);

  // The assessment can change while the previous, limited history is still reusable.
  model.attention.dominant_factor = FactorId::pm2_5;
  const auto check_tone = [&](ConditionLevel level, DisplayTone expected) {
    model.attention.pm2_5 = condition(level, FactorId::pm2_5);
    model.attention.pm2_5.contributor_mask =
        enenra::core::capability_bit(CapabilityId::pm_mass_concentration_2_5);
    DisplayMainProjector::project(&model, model.created_at_ms, &history, reused, &view);
    const auto& trend = reused.trends_for(MetricGroup::particles)[0];
    CHECK_EQ(trend.points, particles[0].points);
    CHECK(trend.accuracy_limited);
    CHECK_EQ(trend.tone, expected);
    CHECK_EQ(reused.metrics_for(MetricGroup::particles)[0].emphasis, expected);
  };
  check_tone(ConditionLevel::good, DisplayTone::good);
  check_tone(ConditionLevel::fair, DisplayTone::fair);
  check_tone(ConditionLevel::poor, DisplayTone::poor);
  check_tone(ConditionLevel::very_poor, DisplayTone::very_poor);

  // A different metric in the same card position must read its own historical samples.
  model.canonical_metrics[0] = model.canonical_metrics[2];
  DisplayMainView fresh{};
  DisplayMainProjector::project(&model, model.created_at_ms, &history, fresh);
  DisplayMainProjector::project(&model, model.created_at_ms, &history, reused, &view);
  CHECK_EQ(reused, fresh);
}
