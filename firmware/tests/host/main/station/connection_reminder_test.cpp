#include "station/connection_reminder.h"

#include <doctest/doctest.h>

namespace {

using namespace enenra;

struct Connections {
  station::ConnectionReminder reminder{};
  network::NetworkDiagnosticsSnapshot link{
      .runtime = {.station_state = network::NetworkStationState::connected},
      .station_configured = true};
  mqtt::PublisherDiagnostics broker{};
  weather::WeatherSnapshot forecast{};

  bool at(core::MonotonicTimeMs now_ms) { return reminder.update(now_ms, link, broker, forecast); }
};

TEST_CASE("Only uninterrupted loss of the configured station link counts") {
  Connections c;
  c.link.runtime.station_state = network::NetworkStationState::connecting;
  CHECK_FALSE(c.at(0U));
  CHECK_FALSE(c.at(119'999U));
  c.link.candidate_active = true;
  CHECK_FALSE(c.at(120'000U));
  c.link.candidate_active = false;
  CHECK_FALSE(c.at(121'000U));
  c.link.runtime.station_state = network::NetworkStationState::reconnect_wait;
  CHECK_FALSE(c.at(240'999U));
  CHECK(c.at(241'000U));
  c.link.station_configured = false;
  CHECK_FALSE(c.at(242'000U));
}

TEST_CASE("Broker retries share a clock, waiting for prerequisites and disabling reset it") {
  Connections c;
  c.broker.enabled = true;
  c.broker.state = mqtt::PublisherState::connecting;
  CHECK_FALSE(c.at(0U));
  c.broker.state = mqtt::PublisherState::waiting_for_time;
  CHECK_FALSE(c.at(300'000U));
  CHECK_FALSE(c.at(900'000U));
  c.broker.state = mqtt::PublisherState::fault;
  CHECK_FALSE(c.at(901'000U));
  c.broker.state = mqtt::PublisherState::connecting;
  CHECK_FALSE(c.at(1'200'999U));
  CHECK(c.at(1'201'000U));
  c.broker.enabled = false;
  CHECK_FALSE(c.at(1'201'001U));
  c.broker.enabled = true;
  CHECK_FALSE(c.at(1'201'002U));
  c.link.runtime.station_state = network::NetworkStationState::reconnect_wait;
  CHECK_FALSE(c.at(1'501'002U));
  CHECK(c.at(1'621'002U));
  c.link.runtime.station_state = network::NetworkStationState::connected;
  CHECK_FALSE(c.at(1'621'003U));
}

TEST_CASE("A pending first weather request or intentional wait cannot signal an outage") {
  Connections c;
  c.forecast.effective_refresh_ms = 900'000U;
  c.forecast.state = weather::WeatherServiceState::fetching;
  CHECK_FALSE(c.at(0U));
  CHECK_FALSE(c.at(7'200'000U));
  c.forecast.state = weather::WeatherServiceState::waiting_for_dependencies;
  c.forecast.consecutive_failures = 1U;
  CHECK_FALSE(c.at(8'000'000U));
  CHECK_FALSE(c.at(16'000'000U));
  c.forecast.state = weather::WeatherServiceState::disabled;
  CHECK_FALSE(c.at(24'000'000U));
}

TEST_CASE("First weather failure waits one effective refresh interval across retries") {
  Connections c;
  auto& w = c.forecast;
  w.state = weather::WeatherServiceState::provider_failed;
  w.consecutive_failures = 1U;
  w.effective_refresh_ms = 3'600'000U;
  CHECK_FALSE(c.at(10U));
  w.consecutive_failures = 2U;
  w.state = weather::WeatherServiceState::fetching;
  CHECK_FALSE(c.at(3'600'009U));
  CHECK(c.at(3'600'010U));
  w.state = weather::WeatherServiceState::waiting_for_dependencies;
  CHECK_FALSE(c.at(3'600'011U));
  w.state = weather::WeatherServiceState::provider_failed;
  CHECK_FALSE(c.at(8'000'000U));
  w.effective_refresh_ms = 900'000U;
  CHECK(c.at(8'900'000U));
  w.consecutive_failures = 0U;
  w.state = weather::WeatherServiceState::ready;
  CHECK_FALSE(c.at(8'900'001U));
}

TEST_CASE("Cached weather requires a failed request and two intervals or loss of freshness") {
  Connections c;
  auto& w = c.forecast;
  w.state = weather::WeatherServiceState::fetching;
  w.effective_refresh_ms = 900'000U;
  w.has_acquisition = true;
  w.current_freshness = weather::WeatherFreshness::fresh;
  w.consecutive_failures = 1U;
  w.age_ms = 1'799'999U;
  CHECK_FALSE(c.at(w.age_ms));
  w.age_ms++;
  CHECK(c.at(w.age_ms));
  w.effective_refresh_ms = 10'800'000U;
  CHECK_FALSE(c.at(w.age_ms));
  w.age_ms = 10'800'001U;
  w.current_freshness = weather::WeatherFreshness::stale;
  CHECK(c.at(w.age_ms));
  w.age_ms = 21'600'001U;
  w.current_freshness = weather::WeatherFreshness::expired;
  w.forecast_freshness = weather::WeatherFreshness::fresh;
  CHECK(c.at(w.age_ms));
  w.consecutive_failures = 0U;
  CHECK_FALSE(c.at(w.age_ms));
}

TEST_CASE(
    "Concurrent failures keep independent delays and disappear with the last affected service") {
  Connections c;
  c.broker.enabled = true;
  c.broker.state = mqtt::PublisherState::fault;
  c.forecast.state = weather::WeatherServiceState::provider_failed;
  c.forecast.consecutive_failures = 1U;
  c.forecast.effective_refresh_ms = 900'000U;
  CHECK_FALSE(c.at(0U));
  CHECK(c.at(300'000U));
  CHECK(c.at(900'000U));
  c.broker.state = mqtt::PublisherState::connected;
  CHECK(c.at(900'001U));
  c.forecast.state = weather::WeatherServiceState::disabled;
  CHECK_FALSE(c.at(900'002U));
}

}  // namespace
