#include "enenra/presentation/ssd1306_summary.h"

#include <doctest/doctest.h>

#include <array>
#include <cstring>
#include <string_view>

#include "enenra/presentation/ssd1306_bootstrap.h"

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
using enenra::network::CaptiveAccessConfiguration;
using enenra::network::CaptiveTransitionState;
using enenra::network::NetworkBootstrapPresentationSnapshot;
using enenra::network::NetworkPlatformFailure;
using enenra::presentation::Ssd1306BootstrapProjector;
using enenra::presentation::Ssd1306SummaryContent;
using enenra::presentation::Ssd1306SummaryProjector;
using enenra::presentation::Ssd1306TextFrame;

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
      .has_value = true,
  };
}

[[nodiscard]] Metric uint_metric(const CapabilityId capability, const std::uint32_t value) {
  return {
      .capability = capability,
      .value = MetricValue::from_uint32(value),
      .timestamp_ms = 1'000U,
      .quality = MetricQuality::valid,
      .reason = QualityReason::none,
      .kind = MetricKind::canonical,
      .has_value = true,
  };
}

[[nodiscard]] ConditionResult condition(const ConditionLevel level, const FactorId factor) {
  return {
      .level = level,
      .factor = factor,
      .quality = MetricQuality::valid,
      .reason = QualityReason::none,
      .has_level = true,
  };
}

void expect_capability(StationSnapshot& snapshot, const CapabilityId capability) {
  snapshot.expected_capabilities |= enenra::core::capability_bit(capability);
}

[[nodiscard]] StationSnapshot complete_snapshot() {
  StationSnapshot snapshot{};
  snapshot.attention.co2 = condition(ConditionLevel::good, FactorId::carbon_dioxide);
  snapshot.attention.particulate = condition(ConditionLevel::good, FactorId::pm2_5);
  snapshot.attention.voc = condition(ConditionLevel::good, FactorId::tvoc);
  snapshot.attention.comfort = condition(ConditionLevel::fair, FactorId::temperature_high);
  snapshot.attention.overall = condition(ConditionLevel::fair, FactorId::temperature_high);
  snapshot.attention.dominant_factor = FactorId::temperature_high;
  snapshot.attention.primary_action = ActionId::cool_room;

  constexpr std::array models{"SCD41", "SCD30", "BME280", "SGP30", "SPS30"};
  for (std::size_t index = 0U; index < models.size(); ++index) {
    StationDeviceSnapshot device{};
    device.identity.model = models[index];
    device.identity.instance_id = index + 1U;
    device.health.state = DriverState::operational;
    CHECK(snapshot.devices.push_back(device));
  }

  CHECK(snapshot.canonical_metrics.push_back(float_metric(CapabilityId::carbon_dioxide, 485.0F)));
  CHECK(snapshot.canonical_metrics.push_back(
      float_metric(CapabilityId::pm_mass_concentration_2_5, 6.0F)));
  CHECK(snapshot.canonical_metrics.push_back(
      float_metric(CapabilityId::pm_mass_concentration_10, 7.0F)));
  CHECK(snapshot.canonical_metrics.push_back(
      uint_metric(CapabilityId::total_volatile_organic_compounds, 89U)));
  CHECK(snapshot.canonical_metrics.push_back(float_metric(CapabilityId::temperature, 24.0F)));
  CHECK(snapshot.canonical_metrics.push_back(float_metric(CapabilityId::relative_humidity, 48.0F)));
  CHECK(snapshot.canonical_metrics.push_back(
      float_metric(CapabilityId::atmospheric_pressure, 992.0F)));

  expect_capability(snapshot, CapabilityId::carbon_dioxide);
  expect_capability(snapshot, CapabilityId::pm_mass_concentration_2_5);
  expect_capability(snapshot, CapabilityId::pm_mass_concentration_10);
  expect_capability(snapshot, CapabilityId::total_volatile_organic_compounds);
  expect_capability(snapshot, CapabilityId::temperature);
  expect_capability(snapshot, CapabilityId::relative_humidity);
  expect_capability(snapshot, CapabilityId::atmospheric_pressure);
  return snapshot;
}

void check_fixed_rows(const Ssd1306TextFrame& frame) {
  for (const auto& row : frame.rows) {
    CHECK_EQ(std::strlen(row.data()), Ssd1306TextFrame::kMaximumCharactersPerRow);
    CHECK_EQ(row.back(), '\0');
  }
}

}  // namespace

TEST_CASE("SSD1306 summary has no content without a complete StationModel generation") {
  Ssd1306SummaryContent content{};
  content.overall_header[0] = 'X';

  CHECK_FALSE(Ssd1306SummaryProjector::project(nullptr, content));
  CHECK_EQ(content, Ssd1306SummaryContent{});
}

TEST_CASE("SSD1306 summary composes the accepted fixed-column layout") {
  const StationSnapshot snapshot = complete_snapshot();
  Ssd1306SummaryContent content{};
  Ssd1306TextFrame frame{};

  CHECK(Ssd1306SummaryProjector::project(&snapshot, content));
  Ssd1306SummaryProjector::compose(content, 0U, frame);

  CHECK_EQ(std::string_view{frame.rows[0].data()}, "FAIR                5/5 +");
  CHECK_EQ(std::string_view{frame.rows[1].data()}, "Reduce heat or cool the r");
  CHECK_EQ(std::string_view{frame.rows[2].data()}, "                         ");
  CHECK_EQ(std::string_view{frame.rows[3].data()}, "> T          24.00 C    +");
  CHECK_EQ(std::string_view{frame.rows[4].data()}, "  PM25        6.00 ugm3 +");
  CHECK_EQ(std::string_view{frame.rows[5].data()}, "  CO2       485.00 ppm  +");
  CHECK_EQ(std::string_view{frame.rows[6].data()}, "  TVOC       89.00 ppb  +");
  CHECK_EQ(std::string_view{frame.rows[7].data()}, "  RH         48.00 %    +");
  check_fixed_rows(frame);
}

TEST_CASE("SSD1306 summary uses the recovered columns for ordinary sensor values") {
  StationSnapshot snapshot = complete_snapshot();
  snapshot.canonical_metrics[0].value.float32_value = 57'330.0F;
  snapshot.canonical_metrics[1].value.float32_value = 3'541.34326F;
  Ssd1306SummaryContent content{};
  Ssd1306TextFrame frame{};

  CHECK(Ssd1306SummaryProjector::project(&snapshot, content));
  Ssd1306SummaryProjector::compose(content, 0U, frame);
  CHECK_EQ(std::string_view{frame.rows[4].data()}, "  PM25     3541.34 ugm3 +");
  CHECK_EQ(std::string_view{frame.rows[5].data()}, "  CO2     57330.00 ppm  +");
}

TEST_CASE("SSD1306 summary alternates overall and compact action without moving device health") {
  const StationSnapshot snapshot = complete_snapshot();
  Ssd1306SummaryContent content{};
  Ssd1306TextFrame frame{};

  CHECK(Ssd1306SummaryProjector::project(&snapshot, content));
  CHECK(content.alternate_header);
  Ssd1306SummaryProjector::compose(content, Ssd1306SummaryProjector::kHeaderDwellMs, frame);
  CHECK_EQ(std::string_view{frame.rows[0].data()}, "COOL                5/5 +");

  Ssd1306SummaryProjector::compose(content, 2U * Ssd1306SummaryProjector::kHeaderDwellMs, frame);
  CHECK_EQ(std::string_view{frame.rows[0].data()}, "FAIR                5/5 +");
}

TEST_CASE("SSD1306 summary scrolls only an overflowing full message with endpoint dwell") {
  const StationSnapshot snapshot = complete_snapshot();
  Ssd1306SummaryContent content{};
  Ssd1306TextFrame frame{};

  CHECK(Ssd1306SummaryProjector::project(&snapshot, content));
  CHECK(Ssd1306SummaryProjector::animates(content));
  Ssd1306SummaryProjector::compose(content, Ssd1306SummaryProjector::kMarqueeEndpointPauseMs,
                                   frame);
  CHECK_EQ(std::string_view{frame.rows[1].data()}, "Reduce heat or cool the r");

  Ssd1306SummaryProjector::compose(
      content,
      Ssd1306SummaryProjector::kMarqueeEndpointPauseMs + Ssd1306SummaryProjector::kMarqueeStepMs,
      frame);
  CHECK_EQ(std::string_view{frame.rows[1].data()}, "educe heat or cool the ro");
}

TEST_CASE("SSD1306 summary ranks adverse human impact and uses one attention marker per domain") {
  StationSnapshot snapshot = complete_snapshot();
  snapshot.attention.co2 = condition(ConditionLevel::poor, FactorId::carbon_dioxide);
  snapshot.attention.particulate = condition(ConditionLevel::fair, FactorId::pm2_5);
  snapshot.attention.comfort = condition(ConditionLevel::very_poor, FactorId::humidity_high);
  snapshot.attention.overall = condition(ConditionLevel::very_poor, FactorId::humidity_high);
  snapshot.attention.dominant_factor = FactorId::humidity_high;
  snapshot.attention.primary_action = ActionId::reduce_humidity;
  Ssd1306SummaryContent content{};
  Ssd1306TextFrame frame{};

  CHECK(Ssd1306SummaryProjector::project(&snapshot, content));
  Ssd1306SummaryProjector::compose(content, 0U, frame);
  CHECK_EQ(std::string_view{frame.rows[3].data()}, "> RH         48.00 %    +");
  CHECK_EQ(std::string_view{frame.rows[4].data()}, "> CO2       485.00 ppm  +");
  CHECK_EQ(std::string_view{frame.rows[5].data()}, "> PM25        6.00 ugm3 +");
  CHECK_EQ(frame.rows[6][0], ' ');
  CHECK_EQ(frame.rows[7][0], ' ');
}

TEST_CASE("SSD1306 summary selects PM10 when it determines particulate impact") {
  StationSnapshot snapshot = complete_snapshot();
  snapshot.attention.particulate = condition(ConditionLevel::poor, FactorId::pm10);
  snapshot.attention.overall = condition(ConditionLevel::poor, FactorId::pm10);
  snapshot.attention.dominant_factor = FactorId::pm10;
  snapshot.attention.primary_action = ActionId::reduce_particle_sources;
  Ssd1306SummaryContent content{};
  Ssd1306TextFrame frame{};

  CHECK(Ssd1306SummaryProjector::project(&snapshot, content));
  Ssd1306SummaryProjector::compose(content, 0U, frame);
  CHECK_EQ(std::string_view{frame.rows[3].data()}, "> PM10        7.00 ugm3 +");
}

TEST_CASE("SSD1306 summary falls back to PM2.5 when selected PM10 is absent") {
  StationSnapshot snapshot = complete_snapshot();
  snapshot.attention.particulate = condition(ConditionLevel::poor, FactorId::pm10);
  snapshot.attention.overall = condition(ConditionLevel::poor, FactorId::pm10);
  snapshot.attention.dominant_factor = FactorId::pm10;

  decltype(snapshot.canonical_metrics) available_metrics{};
  for (const Metric& metric : snapshot.canonical_metrics.values()) {
    if (metric.capability != CapabilityId::pm_mass_concentration_10) {
      CHECK(available_metrics.push_back(metric));
    }
  }
  snapshot.canonical_metrics = available_metrics;

  Ssd1306SummaryContent content{};
  Ssd1306TextFrame frame{};
  CHECK(Ssd1306SummaryProjector::project(&snapshot, content));
  Ssd1306SummaryProjector::compose(content, 0U, frame);
  CHECK_EQ(std::string_view{frame.rows[3].data()}, "> PM25        6.00 ugm3 +");
}

TEST_CASE("SSD1306 summary keeps data quality separate from environmental attention") {
  StationSnapshot snapshot = complete_snapshot();
  CHECK_EQ(snapshot.canonical_metrics[1].capability, CapabilityId::pm_mass_concentration_2_5);
  snapshot.canonical_metrics[1].quality = MetricQuality::degraded;
  snapshot.canonical_metrics[1].reason = QualityReason::warming_window;
  Ssd1306SummaryContent content{};
  Ssd1306TextFrame frame{};

  CHECK(Ssd1306SummaryProjector::project(&snapshot, content));
  Ssd1306SummaryProjector::compose(content, 0U, frame);
  CHECK_EQ(std::string_view{frame.rows[4].data()}, "  PM25        6.00 ugm3 ^");
}

TEST_CASE("SSD1306 summary gives hardware failure priority over the action message") {
  StationSnapshot snapshot = complete_snapshot();
  snapshot.devices[3].health.state = DriverState::unavailable;
  Ssd1306SummaryContent content{};
  Ssd1306TextFrame frame{};

  CHECK(Ssd1306SummaryProjector::project(&snapshot, content));
  Ssd1306SummaryProjector::compose(content, 0U, frame);
  CHECK_EQ(std::string_view{frame.rows[0].data()}, "FAIR                4/5 !");
  CHECK_EQ(std::string_view{frame.rows[1].data()}, "SGP30: unavailable       ");
  CHECK_EQ(std::string_view{content.message.data()}, "SGP30: unavailable");
}

TEST_CASE("SSD1306 summary preserves animation phase across metric-only content changes") {
  StationSnapshot snapshot = complete_snapshot();
  Ssd1306SummaryContent first{};
  Ssd1306SummaryContent second{};
  CHECK(Ssd1306SummaryProjector::project(&snapshot, first));

  CHECK_EQ(snapshot.canonical_metrics[4].capability, CapabilityId::temperature);
  snapshot.canonical_metrics[4].value.float32_value = 24.5F;
  CHECK(Ssd1306SummaryProjector::project(&snapshot, second));

  CHECK_NE(first, second);
  CHECK(Ssd1306SummaryProjector::same_animation_identity(first, second));
}

TEST_CASE("SSD1306 bootstrap is absent without an applicable captive activation") {
  Ssd1306TextFrame frame{};
  frame.rows[0][0] = 'X';
  NetworkBootstrapPresentationSnapshot snapshot{};

  CHECK_FALSE(Ssd1306BootstrapProjector::project(nullptr, frame));
  CHECK_EQ(frame, Ssd1306TextFrame{});
  CHECK_FALSE(Ssd1306BootstrapProjector::project(&snapshot, frame));
  CHECK_EQ(frame, Ssd1306TextFrame{});
}

TEST_CASE("SSD1306 bootstrap shows the exact volatile captive credentials") {
  CaptiveAccessConfiguration access{};
  CHECK(access.ssid.assign("Enenra-ABCDEF"));
  CHECK(access.passphrase.assign("01234567"));
  const NetworkBootstrapPresentationSnapshot snapshot{
      .access = &access,
      .state = CaptiveTransitionState::captive_available,
  };
  Ssd1306TextFrame frame{};

  CHECK(Ssd1306BootstrapProjector::project(&snapshot, frame));
  CHECK_EQ(std::string_view{frame.rows[0].data()}, "NETWORK SETUP            ");
  CHECK_EQ(std::string_view{frame.rows[1].data()}, "WiFi Enenra-ABCDEF       ");
  CHECK_EQ(std::string_view{frame.rows[2].data()}, "Pass 01234567            ");
  CHECK_EQ(std::string_view{frame.rows[3].data()}, "                         ");
  CHECK_EQ(std::string_view{frame.rows[4].data()}, "Connect phone or laptop  ");
  CHECK_EQ(std::string_view{frame.rows[5].data()}, "Open WiFi sign-in page   ");
  CHECK_EQ(std::string_view{frame.rows[7].data()}, "Waiting for settings     ");
  check_fixed_rows(frame);
}

TEST_CASE("SSD1306 bootstrap gives bounded actionable trial and failure states") {
  CaptiveAccessConfiguration access{};
  CHECK(access.ssid.assign("Enenra-010203"));
  CHECK(access.passphrase.assign("76543210"));
  NetworkBootstrapPresentationSnapshot snapshot{
      .access = &access,
      .state = CaptiveTransitionState::candidate_connecting,
  };
  Ssd1306TextFrame frame{};

  CHECK(Ssd1306BootstrapProjector::project(&snapshot, frame));
  CHECK_EQ(std::string_view{frame.rows[0].data()}, "TRYING NETWORK           ");
  CHECK_EQ(std::string_view{frame.rows[4].data()}, "Testing WiFi settings    ");
  CHECK_EQ(std::string_view{frame.rows[5].data()}, "Setup AP remains active  ");

  snapshot.state = CaptiveTransitionState::candidate_usable_ip;
  CHECK(Ssd1306BootstrapProjector::project(&snapshot, frame));
  CHECK_EQ(std::string_view{frame.rows[0].data()}, "NETWORK REACHED          ");
  CHECK_EQ(std::string_view{frame.rows[4].data()}, "IP configuration works   ");

  snapshot.state = CaptiveTransitionState::captive_available;
  snapshot.last_failure = NetworkPlatformFailure::authentication_rejected;
  CHECK(Ssd1306BootstrapProjector::project(&snapshot, frame));
  CHECK_EQ(std::string_view{frame.rows[0].data()}, "SETUP FAILED             ");
  CHECK_EQ(std::string_view{frame.rows[4].data()}, "WiFi password rejected   ");
  CHECK_EQ(std::string_view{frame.rows[5].data()}, "Correct settings, retry  ");
  CHECK_EQ(std::string_view{frame.rows[7].data()}, "Setup AP stays available ");
}

TEST_CASE("SSD1306 bootstrap keeps credentials visible during successful handover") {
  CaptiveAccessConfiguration access{};
  CHECK(access.ssid.assign("Enenra-112233"));
  CHECK(access.passphrase.assign("12345678"));
  const NetworkBootstrapPresentationSnapshot snapshot{
      .access = &access,
      .state = CaptiveTransitionState::successful_handover,
  };
  Ssd1306TextFrame frame{};

  CHECK(Ssd1306BootstrapProjector::project(&snapshot, frame));
  CHECK_EQ(std::string_view{frame.rows[0].data()}, "NETWORK CONNECTED        ");
  CHECK_EQ(std::string_view{frame.rows[1].data()}, "WiFi Enenra-112233       ");
  CHECK_EQ(std::string_view{frame.rows[2].data()}, "Pass 12345678            ");
  CHECK_EQ(std::string_view{frame.rows[5].data()}, "Setup AP closing soon    ");
}
