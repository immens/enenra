#include <doctest/doctest.h>

#include <array>
#include <cstdint>
#include <limits>
#include <span>
#include <string>
#include <vector>

#include "enenra/location/location_configuration.h"
#include "enenra/time/time_configuration.h"
#include "enenra/weather/open_meteo_codec.h"
#include "enenra/weather/weather.h"
#include "enenra/weather/weather_configuration.h"

namespace {

using namespace enenra;

class FakeProvider final : public weather::IWeatherProvider {
 public:
  bool start(const weather::ForecastRequest& request) noexcept override {
    if (!allow_start || pending) {
      return false;
    }
    last_request = request;
    pending = true;
    return true;
  }

  weather::ProviderPollStatus poll(weather::ProviderResult& output) noexcept override {
    if (!pending) {
      return weather::ProviderPollStatus::idle;
    }
    if (!complete) {
      return weather::ProviderPollStatus::pending;
    }
    output = result;
    pending = false;
    complete = false;
    return weather::ProviderPollStatus::complete;
  }

  void cancel() noexcept override {
    pending = false;
    ++cancel_count;
  }

  weather::ForecastRequest last_request{};
  weather::ProviderResult result{};
  std::uint32_t cancel_count{};
  bool allow_start{true};
  bool pending{};
  bool complete{};
};

weather::WeatherConfiguration enabled_configuration() {
  weather::WeatherConfiguration configuration{};
  configuration.enabled = true;
  configuration.latitude_e6 = 55'755'800;
  configuration.longitude_e6 = 37'617'300;
  configuration.refresh_interval = weather::RefreshInterval::hour_1;
  CHECK(configuration.location_label.assign("Moscow"));
  CHECK(configuration.time_zone.assign("Europe/Moscow"));
  return configuration;
}

weather::ProviderResult successful_result() {
  weather::ProviderResult result{};
  result.status = weather::ProviderResultStatus::success;
  result.data.current_present = true;
  result.data.current.utc_unix_seconds = 1'800'000'000;
  result.data.current.air_temperature_c = 20.0F;
  result.data.hourly_count = weather::kForecastHourCount;
  return result;
}

time::WallClockSnapshot valid_clock(const core::MonotonicTimeMs now_ms) {
  time::WallClockSnapshot result{};
  result.validity = time::WallClockValidity::valid;
  result.utc_unix_seconds = 1'800'000'000;
  result.captured_ms = now_ms;
  CHECK(result.time_zone.assign("Europe/Moscow"));
  return result;
}

std::string forecast_payload() {
  std::string payload =
      R"({"latitude":55.75,"longitude":37.62,"current":{"time":1800000000,"interval":900,"temperature_2m":20.5,"relative_humidity_2m":55,"dew_point_2m":11.25,"apparent_temperature":19.7,"precipitation":0.1,"weather_code":3,"wind_speed_10m":12.4,"wind_direction_10m":275,"wind_gusts_10m":22.8,"visibility":18400},"hourly":{"time":[)";
  for (std::size_t index = 0U; index < weather::kForecastHourCount; ++index) {
    if (index != 0U) payload += ',';
    payload += std::to_string(1'800'000'000 + static_cast<std::int64_t>(index * 3'600U));
  }
  payload += R"(],"temperature_2m":[)";
  for (std::size_t index = 0U; index < weather::kForecastHourCount; ++index) {
    if (index != 0U) payload += ',';
    payload += "20.5";
  }
  payload += R"(],"precipitation_probability":[)";
  for (std::size_t index = 0U; index < weather::kForecastHourCount; ++index) {
    if (index != 0U) payload += ',';
    payload += "10";
  }
  payload += R"(],"precipitation":[)";
  for (std::size_t index = 0U; index < weather::kForecastHourCount; ++index) {
    if (index != 0U) payload += ',';
    payload += "0.0";
  }
  payload += R"(],"weather_code":[)";
  for (std::size_t index = 0U; index < weather::kForecastHourCount; ++index) {
    if (index != 0U) payload += ',';
    payload += "3";
  }
  payload += R"(]},"generationtime_ms":0.2})";
  return payload;
}

TEST_CASE("Open-Meteo URL is bounded and requests only the compact forecast profile") {
  weather::ForecastRequest request{};
  request.latitude_e6 = -500'000;
  request.longitude_e6 = 37'617'300;
  weather::ForecastUrl url{};
  CHECK(weather::build_open_meteo_forecast_url(request, url) == weather::OpenMeteoCodecStatus::ok);
  CHECK(url.view().find("latitude=-0.500000") != std::string_view::npos);
  CHECK(url.view().find("forecast_hours=") == std::string_view::npos);
  CHECK(url.view().find("relative_humidity_2m,dew_point_2m") != std::string_view::npos);
  CHECK(url.view().find("wind_direction_10m,wind_gusts_10m,visibility") != std::string_view::npos);
  CHECK(url.view().find("daily=") == std::string_view::npos);
  CHECK(url.view().find("minutely_15=") == std::string_view::npos);
}

TEST_CASE("WTHR-007 forecast begins strictly next hour and spans exactly six UTC points") {
  struct Case {
    std::int64_t reference;
    std::string_view range;
  };
  constexpr std::array<Case, 6> cases{{
      {37'800, "&start_hour=1970-01-01T11:00&end_hour=1970-01-01T16:00"},
      {36'000, "&start_hour=1970-01-01T11:00&end_hour=1970-01-01T16:00"},
      {86'399, "&start_hour=1970-01-02T00:00&end_hour=1970-01-02T05:00"},
      {951'782'399, "&start_hour=2000-02-29T00:00&end_hour=2000-02-29T05:00"},
      {951'868'799, "&start_hour=2000-03-01T00:00&end_hour=2000-03-01T05:00"},
      {1'798'761'599, "&start_hour=2027-01-01T00:00&end_hour=2027-01-01T05:00"},
  }};
  weather::ForecastUrl url{};
  for (const Case& test : cases) {
    CAPTURE(test.reference);
    const weather::ForecastRequest request{.latitude_e6 = -90'000'000,
                                           .longitude_e6 = -180'000'000,
                                           .reference_utc_seconds = test.reference};
    CHECK_EQ(weather::build_open_meteo_forecast_url(request, url),
             weather::OpenMeteoCodecStatus::ok);
    CHECK(url.view().ends_with(test.range));
  }
  for (const std::int64_t invalid : {-1LL, std::numeric_limits<long long>::max()}) {
    CHECK_EQ(weather::build_open_meteo_forecast_url({.reference_utc_seconds = invalid}, url),
             weather::OpenMeteoCodecStatus::invalid_request);
  }
}

TEST_CASE("WTHR-007 range uses refresh-start clock while freshness uses successful completion") {
  FakeProvider provider;
  weather::WeatherStorage storage;
  weather::WeatherService service{provider, storage};
  CHECK(service.apply_configuration(enabled_configuration(), 1U));
  auto clock = valid_clock(1U);
  clock.utc_unix_seconds = 39'599;
  service.service(1U, true, clock);
  CHECK(provider.pending);
  CHECK_EQ(provider.last_request.reference_utc_seconds, 39'599);
  provider.result = successful_result();
  provider.complete = true;
  clock.utc_unix_seconds = 39'601;
  service.service(2'001U, true, clock);
  CHECK_EQ(provider.last_request.reference_utc_seconds, 39'599);
  CHECK_EQ(service.snapshot(3'001U).acquired_utc_seconds, 39'601);
  CHECK_EQ(service.snapshot(3'001U).age_ms, 1'000U);
}

TEST_CASE("weather settings consume the shared system location") {
  core::ConfigurationRegistry registry;
  CHECK_EQ(location::register_location_configuration(registry),
           core::ConfigurationRegistryStatus::ok);
  CHECK_EQ(time::register_time_configuration(registry), core::ConfigurationRegistryStatus::ok);
  CHECK_EQ(weather::register_weather_configuration(registry),
           core::ConfigurationRegistryStatus::ok);
  CHECK_EQ(registry.descriptors().size(), 6U);

  core::ConfigurationSnapshot defaults;
  CHECK_EQ(registry.defaults(defaults), core::ConfigurationValidationStatus::ok);
  weather::WeatherConfiguration configuration{};
  CHECK(weather::read_weather_configuration(defaults, configuration));
  CHECK_FALSE(configuration.enabled);
  CHECK(configuration.location_label.view().empty());

  constexpr std::array<std::uint8_t, 1> enabled{{1U}};
  core::ConfigurationSnapshot invalid_enabled;
  for (const core::ConfigurationEntry& entry : defaults.entries.values()) {
    const auto value = entry.id == core::SettingId::weather_enabled
                           ? std::span<const std::uint8_t>{enabled}
                           : defaults.value(entry);
    CHECK(invalid_enabled.append(entry.id, entry.type, value));
  }
  CHECK_EQ(registry.validate(invalid_enabled), core::ConfigurationValidationStatus::invalid_value);
}

TEST_CASE("Open-Meteo parser accepts the fixed current and six-hour response") {
  std::string payload = forecast_payload();
  std::vector<std::uint8_t> bytes(payload.begin(), payload.end());
  weather::WeatherData data{};
  CHECK(weather::parse_open_meteo_forecast(bytes, data) == weather::OpenMeteoCodecStatus::ok);
  CHECK(data.current_present);
  CHECK(data.hourly_count == weather::kForecastHourCount);
  CHECK(data.current.air_temperature_c == doctest::Approx(20.5F));
  CHECK(data.current.dew_point_c == doctest::Approx(11.25F));
  CHECK(data.current.wind_direction_degrees == doctest::Approx(275.0F));
  CHECK(data.current.wind_gusts_kmh == doctest::Approx(22.8F));
  CHECK(data.current.visibility_m == doctest::Approx(18'400.0F));
  CHECK(data.hourly[5].utc_unix_seconds == 1'800'018'000);
}

TEST_CASE("Open-Meteo parser rejects incomplete and trailing payloads") {
  std::vector<std::uint8_t> incomplete{'{', '}', '\0'};
  weather::WeatherData data{};
  CHECK(weather::parse_open_meteo_forecast(
            std::span<std::uint8_t>{incomplete.data(), incomplete.size() - 1U}, data) ==
        weather::OpenMeteoCodecStatus::malformed_json);

  std::string payload = forecast_payload() + " trailing";
  std::vector<std::uint8_t> trailing(payload.begin(), payload.end());
  CHECK(weather::parse_open_meteo_forecast(trailing, data) ==
        weather::OpenMeteoCodecStatus::malformed_json);
}

TEST_CASE("Weather service waits for shared prerequisites and owns fetch pacing") {
  FakeProvider provider;
  weather::WeatherStorage storage;
  weather::WeatherService service{provider, storage};
  const weather::WeatherConfiguration configuration = enabled_configuration();
  CHECK(service.apply_configuration(configuration, 1'000U));

  service.service(1'000U, false, {});
  CHECK(service.snapshot(1'000U).state == weather::WeatherServiceState::waiting_for_dependencies);
  CHECK_FALSE(provider.pending);

  service.service(2'000U, true, valid_clock(2'000U));
  CHECK(provider.pending);
  CHECK(service.snapshot(2'000U).state == weather::WeatherServiceState::fetching);
  CHECK(provider.last_request.latitude_e6 == configuration.latitude_e6);

  provider.result = successful_result();
  provider.complete = true;
  service.service(2'100U, true, valid_clock(2'100U));
  const weather::WeatherSnapshot ready = service.snapshot(2'100U);
  CHECK(ready.state == weather::WeatherServiceState::ready);
  CHECK(ready.current_freshness == weather::WeatherFreshness::fresh);
  CHECK(ready.forecast_freshness == weather::WeatherFreshness::fresh);
  CHECK(ready.location_label.view() == "Moscow");
  CHECK(ready.time_zone.view() == "Europe/Moscow");
  CHECK(ready.refresh_interval == weather::RefreshInterval::hour_1);

  service.service(2'100U + weather::kCurrentFreshMs + 1U, true,
                  valid_clock(2'100U + weather::kCurrentFreshMs + 1U));
  CHECK(service.snapshot(2'100U + weather::kCurrentFreshMs + 1U).current_freshness ==
        weather::WeatherFreshness::stale);

  CHECK(service.snapshot(2'100U + weather::kCurrentExpiryMs + 1U).current_freshness ==
        weather::WeatherFreshness::expired);
  CHECK(service.snapshot(2'100U + weather::kForecastExpiryMs + 1U).forecast_freshness ==
        weather::WeatherFreshness::expired);
}

TEST_CASE("Weather service applies bounded failure backoff and provider retry hint") {
  FakeProvider provider;
  weather::WeatherStorage storage;
  weather::WeatherService service{provider, storage};
  CHECK(service.apply_configuration(enabled_configuration(), 1'000U));
  service.service(1'000U, true, valid_clock(1'000U));

  const std::array<core::MonotonicTimeMs, 4> expected_delays{
      60U * 1'000U, 5U * 60U * 1'000U, 15U * 60U * 1'000U, 30U * 60U * 1'000U};
  core::MonotonicTimeMs completion_ms = 1'100U;
  for (std::size_t index = 0U; index < expected_delays.size(); ++index) {
    provider.result = {.status = weather::ProviderResultStatus::timeout};
    provider.complete = true;
    service.service(completion_ms, true, valid_clock(completion_ms));
    const weather::WeatherSnapshot failed = service.snapshot(completion_ms);
    CHECK(failed.state == weather::WeatherServiceState::provider_failed);
    CHECK(failed.consecutive_failures == index + 1U);
    CHECK(failed.next_action_ms == completion_ms + expected_delays[index]);
    service.service(failed.next_action_ms, true, valid_clock(failed.next_action_ms));
    CHECK(provider.pending);
    completion_ms = failed.next_action_ms + 100U;
  }

  provider.result = {.status = weather::ProviderResultStatus::rate_limited,
                     .retry_after_seconds = 3'600U,
                     .http_status = 429U};
  provider.complete = true;
  service.service(completion_ms, true, valid_clock(completion_ms));
  const weather::WeatherSnapshot limited = service.snapshot(completion_ms);
  CHECK(limited.next_action_ms == completion_ms + 3'600U * 1'000U);
  CHECK(limited.retry_after_seconds == 3'600U);
  CHECK(limited.last_http_status == 429U);
}

TEST_CASE("Weather service cancels an in-flight request and retries immediately after recovery") {
  FakeProvider provider;
  weather::WeatherStorage storage;
  weather::WeatherService service{provider, storage};
  CHECK(service.apply_configuration(enabled_configuration(), 1'000U));
  service.service(1'000U, true, valid_clock(1'000U));
  CHECK(provider.pending);

  service.service(1'100U, false, valid_clock(1'100U));
  CHECK_FALSE(provider.pending);
  CHECK(provider.cancel_count == 1U);
  CHECK(service.snapshot(1'100U).state == weather::WeatherServiceState::waiting_for_dependencies);

  service.service(2'000U, true, valid_clock(2'000U));
  CHECK(provider.pending);
  CHECK(service.snapshot(2'000U).state == weather::WeatherServiceState::fetching);
}

TEST_CASE("Disabling weather cancels work and clears volatile data") {
  FakeProvider provider;
  weather::WeatherStorage storage;
  weather::WeatherService service{provider, storage};
  CHECK(service.apply_configuration(enabled_configuration(), 1U));
  service.service(1U, true, valid_clock(1U));
  CHECK(provider.pending);

  weather::WeatherConfiguration disabled = enabled_configuration();
  disabled.enabled = false;
  CHECK(service.apply_configuration(disabled, 2U));
  const weather::WeatherSnapshot snapshot = service.snapshot(2U);
  CHECK(snapshot.state == weather::WeatherServiceState::disabled);
  CHECK(snapshot.current_freshness == weather::WeatherFreshness::unavailable);
  CHECK(provider.cancel_count == 1U);
}

}  // namespace
