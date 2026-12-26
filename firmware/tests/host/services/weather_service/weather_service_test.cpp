#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <limits>
#include <span>
#include <string>
#include <vector>

#include "enenra/location/location_configuration.h"
#include "enenra/time/time_configuration.h"
#include "enenra/weather/forecast_protocol.h"
#include "enenra/weather/weather.h"
#include "enenra/weather/weather_configuration.h"

namespace {

using namespace enenra;

constexpr weather::ForecastQuery kCodecRequest{.reference_utc_seconds = 1'800'000'000};

const weather::IForecastProtocol& open_meteo() {
  return *weather::find_weather_protocol(weather::ProviderId::open_meteo);
}

class FixtureProtocol final : public weather::IForecastProtocol {
 public:
  const weather::WeatherProfile& profile() const noexcept override {
    static constexpr weather::WeatherProfile descriptor{
        .id = "weatherapi",
        .access_profile = "host_fixture",
        .name = "Fixture",
        .attribution_url = {},
        .requires_key = true,
    };
    return descriptor;
  }

  std::string_view host() const noexcept override { return "fixture.invalid"; }

  weather::ForecastCodecStatus build_url(const weather::ForecastQuery&,
                                         weather::ForecastUrl& output) const noexcept override {
    constexpr std::string_view url = "https://fixture.invalid/test";
    std::ranges::copy(url, output.bytes.begin());
    output.size = static_cast<std::uint16_t>(url.size());
    return weather::ForecastCodecStatus::ok;
  }

  weather::ForecastCodecStatus decode(const std::span<std::uint8_t> payload,
                                      const weather::ForecastQuery& query,
                                      weather::WeatherData& output) const noexcept override {
    if (payload.size() != 1U) return weather::ForecastCodecStatus::malformed_json;
    output = {};
    output.current.utc_unix_seconds = query.reference_utc_seconds;
    output.current.fields = weather::field_bit(weather::WeatherField::air_temperature);
    output.current.air_temperature_c = static_cast<float>(payload.front());
    return weather::ForecastCodecStatus::ok;
  }
};

class FakeProvider final : public weather::IWeatherProvider {
 public:
  const weather::WeatherProfile* profile(
      const weather::ProviderId provider) const noexcept override {
    if (provider == weather::ProviderId::open_meteo) return profile_descriptor;
    if (provider == weather::ProviderId::weatherapi && fixture != nullptr) {
      return &fixture->profile();
    }
    const auto* protocol = weather::find_weather_protocol(provider);
    return protocol == nullptr ? nullptr : &protocol->profile();
  }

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
    if (output.generation == 0U) output.generation = last_request.generation;
    pending = output.generation != last_request.generation;
    complete = false;
    return weather::ProviderPollStatus::complete;
  }

  void cancel() noexcept override {
    pending = false;
    ++cancel_count;
  }

  weather::ForecastRequest last_request{};
  weather::ProviderResult result{};
  const weather::WeatherProfile* profile_descriptor{&open_meteo().profile()};
  const FixtureProtocol* fixture{};
  std::uint32_t cancel_count{};
  bool allow_start{true};
  bool pending{};
  bool complete{};
};

weather::WeatherConfiguration enabled_configuration() {
  weather::WeatherConfiguration configuration{};
  configuration.enabled = true;
  configuration.location = {
      .latitude_e6 = 55'755'800, .longitude_e6 = 37'617'300, .configured = true};
  configuration.refresh_interval = weather::RefreshInterval::hour_1;
  CHECK(configuration.time_zone.assign("Europe/Moscow"));
  return configuration;
}

weather::ProviderResult successful_result() {
  weather::ProviderResult result{};
  result.status = weather::ProviderResultStatus::success;
  result.data.current.utc_unix_seconds = 1'800'000'000;
  result.data.current.air_temperature_c = 20.0F;
  result.data.current.fields = weather::field_bit(weather::WeatherField::air_temperature);
  result.data.forecast_count = weather::kForecastHourCount;
  result.data.forecast_start_utc_seconds =
      weather::forecast_start(kCodecRequest.reference_utc_seconds);
  for (std::size_t index = 0U; index < result.data.forecast.size(); ++index) {
    const auto hour = result.data.forecast_start_utc_seconds +
                      static_cast<std::int64_t>(index * weather::kWeatherHourSeconds);
    result.data.forecast[index] = {
        .utc_unix_seconds = hour,
        .period = {hour - weather::kWeatherHourSeconds, hour},
        .air_temperature_c = 19.0F,
        .resolution_seconds = weather::kWeatherHourSeconds,
        .fields = weather::field_bit(weather::WeatherField::air_temperature)};
  }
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
    payload += std::to_string(1'800'003'600 + static_cast<std::int64_t>(index * 3'600U));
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
  weather::ForecastQuery request{};
  request.latitude_e6 = -500'000;
  request.longitude_e6 = 37'617'300;
  weather::ForecastUrl url{};
  CHECK(open_meteo().build_url(request, url) == weather::ForecastCodecStatus::ok);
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
    const weather::ForecastQuery request{.latitude_e6 = -90'000'000,
                                         .longitude_e6 = -180'000'000,
                                         .reference_utc_seconds = test.reference};
    CHECK_EQ(open_meteo().build_url(request, url), weather::ForecastCodecStatus::ok);
    CHECK(url.view().ends_with(test.range));
  }
  for (const std::int64_t invalid : {-1LL, std::numeric_limits<long long>::max()}) {
    CHECK_EQ(open_meteo().build_url({.reference_utc_seconds = invalid}, url),
             weather::ForecastCodecStatus::invalid_request);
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
  CHECK_EQ(provider.last_request.query.reference_utc_seconds, 39'599);
  provider.result = successful_result();
  provider.complete = true;
  clock.utc_unix_seconds = 39'601;
  service.service(2'001U, true, clock);
  CHECK_EQ(provider.last_request.query.reference_utc_seconds, 39'599);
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
  CHECK_EQ(registry.descriptors().size(), 8U);

  core::ConfigurationSnapshot defaults;
  CHECK_EQ(registry.defaults(defaults), core::ConfigurationValidationStatus::ok);
  weather::WeatherConfiguration configuration{};
  CHECK(weather::read_weather_configuration(defaults, configuration));
  CHECK_FALSE(configuration.enabled);
  CHECK_FALSE(configuration.location.configured);

  constexpr std::array<std::uint8_t, 1> enabled{{1U}};
  core::ConfigurationSnapshot invalid_enabled;
  for (const core::ConfigurationEntry& entry : defaults.entries.values()) {
    const auto value = entry.id == core::SettingId::weather_enabled
                           ? std::span<const std::uint8_t>{enabled}
                           : defaults.value(entry);
    CHECK(invalid_enabled.append(entry.id, entry.type, value));
  }
  CHECK_EQ(registry.validate(invalid_enabled), core::ConfigurationValidationStatus::invalid_value);

  constexpr std::array<std::uint8_t, 1> keyed{1U};
  std::array<std::uint8_t, weather::kMaximumWeatherKeyBytes + 1U> key{};
  key.fill('a');
  const auto staged = [&](const std::span<const std::uint8_t> token, const bool enable) {
    core::ConfigurationSnapshot snapshot;
    for (const auto& entry : defaults.entries.values()) {
      auto value = defaults.value(entry);
      if (entry.id == core::SettingId::weather_provider) value = keyed;
      if (entry.id == core::SettingId::weather_enabled && enable) value = enabled;
      if (entry.id == core::SettingId::weather_weatherapi_api_key ||
          entry.id == core::SettingId::weather_yandex_api_key)
        value = token;
      if (entry.id == core::SettingId::system_location_latitude ||
          entry.id == core::SettingId::system_location_longitude) {
        static constexpr std::array<std::uint8_t, 4> zero{};
        value = zero;
      }
      if (!snapshot.append(entry.id, entry.type, value)) FAIL("Configuration arena overflow");
    }
    return snapshot;
  };
  const auto longest = std::span(key).first(weather::kMaximumWeatherKeyBytes);
  const auto configured = staged(longest, false);
  CHECK_EQ(registry.validate(configured), core::ConfigurationValidationStatus::ok);
  CHECK(weather::read_weather_configuration(configured, configuration));
  CHECK_EQ(configuration.provider, weather::ProviderId::weatherapi);
  CHECK(configuration.api_key.view().empty());
  CHECK_EQ(registry.validate(staged(key, false)),
           core::ConfigurationValidationStatus::invalid_value);
  CHECK_EQ(registry.validate(staged({}, true)), core::ConfigurationValidationStatus::invalid_value);
  const auto active = staged(longest, true);
  CHECK_EQ(registry.validate(active), core::ConfigurationValidationStatus::ok);
  CHECK(weather::read_weather_configuration(active, configuration));
  CHECK(configuration.enabled);
  CHECK(configuration.location.configured);
  CHECK_EQ(configuration.api_key.view().size(), weather::kMaximumWeatherKeyBytes);
  for (const auto forbidden : {0x0AU, 0x0DU, 0x7FU, 0xC2U}) {
    key.front() = static_cast<std::uint8_t>(forbidden);
    CHECK_EQ(registry.validate(staged(longest, false)),
             core::ConfigurationValidationStatus::invalid_value);
  }
}

TEST_CASE("WTHR-017 transport admits only the exact protocol HTTPS destination") {
  const FixtureProtocol fixture;
  const auto* open_meteo = weather::find_weather_protocol(weather::ProviderId::open_meteo);
  CHECK(open_meteo != nullptr);
  if (open_meteo == nullptr) return;
  weather::ForecastUrl url{};
  CHECK_EQ(fixture.build_url(kCodecRequest, url), weather::ForecastCodecStatus::ok);
  CHECK_EQ(weather::validated_forecast_path(fixture, url), "/test");
  CHECK(weather::validated_forecast_path(*open_meteo, url).empty());
  constexpr std::array<std::string_view, 7> forbidden{
      "http://fixture.invalid/test",
      "https://fixture.invalid.attacker.invalid/test",
      "https://fixture.invalid:443/test",
      "https://fixture.invalid@other.invalid/test",
      "https://fixture.invalid//other.invalid/test",
      "https://fixture.invalid/test#fragment",
      "https://fixture.invalid/test\r\nX:evil"};
  for (const auto invalid : forbidden) {
    std::ranges::copy(invalid, url.bytes.begin());
    url.size = static_cast<std::uint16_t>(invalid.size());
    CHECK(weather::validated_forecast_path(fixture, url).empty());
  }
}

TEST_CASE("WTHR-018 WeatherAPI request has an exact origin and a separately encoded key") {
  const auto* protocol = weather::find_weather_protocol(weather::ProviderId::weatherapi);
  CHECK(protocol != nullptr);
  if (protocol == nullptr) return;
  const auto query = weather::ForecastQuery{
      .latitude_e6 = -32'500'000, .longitude_e6 = 72, .reference_utc_seconds = 1'800'000'000};
  weather::ForecastUrl url{};
  CHECK_EQ(protocol->build_url(query, url), weather::ForecastCodecStatus::ok);
  CHECK_EQ(protocol->host(), "api.weatherapi.com");
  CHECK_EQ(protocol->authentication().location, weather::ForecastKeyLocation::query);
  CHECK_EQ(protocol->authentication().name, "key");
  const auto path = weather::validated_forecast_path(*protocol, url);
  CHECK(path.starts_with("/v1/forecast.json?q=-32.500000,0.000072&days=2"));
  CHECK(path.find(
            "hour_fields=time_epoch,temp_c,condition,precip_mm,chance_of_rain,chance_of_snow") !=
        std::string_view::npos);
  CHECK(path.find("key=") == std::string_view::npos);
  const auto* other = weather::find_weather_protocol(weather::ProviderId::open_meteo);
  if (other != nullptr) {
    CHECK(weather::validated_forecast_path(*other, url).empty());
    CHECK_EQ(other->authentication().location, weather::ForecastKeyLocation::none);
  }
  std::string_view remaining{"Az-._~&?=%# +"};
  std::array<char, 4> buffer{};
  std::string encoded;
  while (!remaining.empty()) {
    const auto count = weather::encode_query_value(remaining, buffer);
    if (count == 0U) {
      FAIL("Encoder made no progress");
      break;
    }
    encoded.append(buffer.data(), count);
  }
  CHECK_EQ(encoded, "Az-._~%26%3F%3D%25%23%20%2B");
}

TEST_CASE("WTHR-007 WeatherAPI retains actual UTC periods across both local dates") {
  const auto* protocol = weather::find_weather_protocol(weather::ProviderId::weatherapi);
  if (protocol == nullptr) {
    FAIL("WeatherAPI is not admitted");
    return;
  }
  constexpr auto midnight_ist = 1'704'220'200LL;  // 2024-01-02 18:30 UTC.
  const weather::ForecastQuery query{.reference_utc_seconds = midnight_ist - 7'200};
  std::string fixture =
      R"({"current":{"last_updated_epoch":)" + std::to_string(query.reference_utc_seconds) +
      R"(,"temp_c":0,"vis_km":1.75,"gust_kph":0,"dewpoint_c":null,"precip_mm":4,"humidity":101,"condition":{"code":9999}},"forecast":{"forecastday":[)";
  for (int day = 0; day < 2; ++day) {
    if (day != 0) fixture += ',';
    fixture += R"({"day":{"maxtemp_c":5},"astro":{},"hour":[)";
    for (int hour = 0; hour < 24; ++hour) {
      if (hour != 0) fixture += ',';
      const auto epoch = midnight_ist + static_cast<std::int64_t>((day - 1) * 24 + hour) * 3'600;
      fixture += R"({"time_epoch":)" + std::to_string(epoch);
      if (day == 1 && hour == 1) {
        fixture += R"(,"temp_c":null,"chance_of_rain":-1})";
      } else {
        fixture +=
            R"(,"temp_c":0.0,"condition":{"text":"Clear","icon":"//example.invalid/weather/icon.png","code":1000},)"
            R"("precip_mm":0.0,"chance_of_rain":17,"chance_of_snow":0,"temp_f":32,"wind_mph":7.5,"wind_kph":12.1,)"
            R"("wind_degree":72,"wind_dir":"ENE","pressure_mb":1021,"pressure_in":30.15,"precip_in":0,)"
            R"("snow_cm":0,"humidity":84,"cloud":15,"feelslike_c":-2.1,"feelslike_f":28.2,"windchill_c":-2.1,)"
            R"("windchill_f":28.2,"dewpoint_c":-1.5,"dewpoint_f":29.3,"vis_km":10,"vis_miles":6,"gust_mph":10.1,)"
            R"("gust_kph":16.3,"uv":0,"short_rad":0,"diff_rad":0,"dni":0,"gti":0})";
      }
    }
    fixture += "]}";
  }
  fixture += "]}}";
  CHECK_GT(fixture.size(), 16U * 1'024U);
  CHECK_LE(fixture.size(), protocol->payload_capacity());
  std::vector<std::uint8_t> body(fixture.begin(), fixture.end());
  weather::WeatherData data{};
  CHECK_EQ(protocol->decode(body, query, data), weather::ForecastCodecStatus::ok);
  CHECK_EQ(data.current.air_temperature_c, 0.0F);
  CHECK_EQ(data.current.visibility_m, 1'750.0F);
  CHECK_EQ(data.current.condition, weather::WeatherCondition::unknown);
  CHECK(weather::has_field(data.current.fields, weather::WeatherField::condition));
  CHECK(weather::has_field(data.current.fields, weather::WeatherField::air_temperature));
  CHECK_FALSE(weather::has_field(data.current.fields, weather::WeatherField::dew_point));
  CHECK_FALSE(weather::has_field(data.current.fields, weather::WeatherField::precipitation_amount));
  CHECK_FALSE(weather::has_field(data.current.fields, weather::WeatherField::relative_humidity));
  CHECK_EQ(data.forecast_count, 5U);
  CHECK_EQ(data.forecast[0].utc_unix_seconds, midnight_ist - 3'600);
  CHECK_EQ(data.forecast[1].utc_unix_seconds, midnight_ist);
  CHECK_EQ(data.forecast[2].utc_unix_seconds, midnight_ist + 7'200);
  CHECK_EQ(data.forecast[1].period.start_utc_seconds, midnight_ist);
  CHECK_EQ(data.forecast[1].period.end_utc_seconds, midnight_ist + 3'600);
  CHECK_EQ(data.forecast[1].condition, weather::WeatherCondition::clear);
  CHECK_EQ(data.forecast[1].rain_probability_percent, 17U);
  CHECK_EQ(data.forecast[1].snow_probability_percent, 0U);
  CHECK(weather::has_field(data.forecast[1].fields, weather::WeatherField::snow_probability));
  CHECK_FALSE(weather::has_field(data.forecast[1].fields, weather::WeatherField::any_probability));

  const std::string short_fixture =
      R"({"current":{"last_updated_epoch":1800000000,"temp_c":-3.5},"forecast":null})";
  body.assign(short_fixture.begin(), short_fixture.end());
  CHECK_EQ(protocol->decode(body, kCodecRequest, data), weather::ForecastCodecStatus::ok);
  CHECK_FALSE(weather::has_field(data.current.fields, weather::WeatherField::condition));
  CHECK_EQ(data.forecast_count, 0U);
  body.push_back('!');
  CHECK_EQ(protocol->decode(body, kCodecRequest, data),
           weather::ForecastCodecStatus::malformed_json);
  body.resize(protocol->payload_capacity() + 1U);
  CHECK_EQ(protocol->decode(body, kCodecRequest, data),
           weather::ForecastCodecStatus::capacity_exceeded);
}

TEST_CASE(
    "WTHR-015 WeatherAPI maps documented visibility conditions in current and forecast data") {
  using weather::WeatherCondition;
  struct Mapping {
    int code;
    WeatherCondition condition;
  };
  constexpr std::array<Mapping, 12> mappings{{
      {1012, WeatherCondition::haze},
      {1015, WeatherCondition::dust},
      {1018, WeatherCondition::dust},
      {1021, WeatherCondition::dust},
      {1024, WeatherCondition::sandstorm},
      {1027, WeatherCondition::sandstorm},
      {1033, WeatherCondition::smoke},
      {1036, WeatherCondition::smoke},
      {1039, WeatherCondition::smog},
      {1042, WeatherCondition::smog},
      {1045, WeatherCondition::dust},
      {1048, WeatherCondition::dust},
  }};
  const auto* protocol = weather::find_weather_protocol(weather::ProviderId::weatherapi);
  if (protocol == nullptr) {
    FAIL("WeatherAPI is not admitted");
    return;
  }
  for (const auto& [code, condition] : mappings) {
    CAPTURE(code);
    const auto field = std::to_string(code);
    const auto fixture =
        R"({"current":{"last_updated_epoch":1800000000,"temp_c":5,"condition":{"code":)" + field +
        R"(}},"forecast":{"forecastday":[{"hour":[{"time_epoch":1800003600,"temp_c":5,"condition":{"code":)" +
        field + R"(}}]}]}})";
    std::vector<std::uint8_t> body(fixture.begin(), fixture.end());
    weather::WeatherData data{};
    CHECK_EQ(protocol->decode(body, kCodecRequest, data), weather::ForecastCodecStatus::ok);
    CHECK(weather::has_field(data.current.fields, weather::WeatherField::condition));
    CHECK_EQ(data.current.condition, condition);
    CHECK_EQ(data.forecast_count, 1U);
    CHECK(weather::has_field(data.forecast[0].fields, weather::WeatherField::condition));
    CHECK_EQ(data.forecast[0].condition, condition);
  }
}

TEST_CASE("WTHR-008 WeatherAPI classifies errors and preserves the UTC monthly quota delay") {
  const auto* protocol = weather::find_weather_protocol(weather::ProviderId::weatherapi);
  if (protocol == nullptr) {
    FAIL("WeatherAPI is not admitted");
    return;
  }
  using Status = weather::ProviderResultStatus;
  const std::array errors{
      std::pair{1'006U, Status::location_unavailable},
      std::pair{2'006U, Status::authentication_failed},
      std::pair{2'007U, Status::quota_exhausted},
      std::pair{2'008U, Status::authentication_failed},
      std::pair{2'009U, Status::unsupported_profile},
  };
  constexpr weather::ForecastQuery february{.reference_utc_seconds = 1'706'745'600LL};
  for (const auto& [code, status] : errors) {
    const auto text =
        R"({"error":{"message":"synthetic provider text","code":)" + std::to_string(code) + "}}";
    std::vector<std::uint8_t> body(text.begin(), text.end());
    weather::ProviderResult result{.status = Status::http_error, .retry_after_seconds = 60};
    protocol->classify_http_error(body, february, result);
    CHECK_EQ(result.detail, code);
    CHECK_EQ(result.status, status);
    CHECK_EQ(result.retry_after_seconds, code == 2'007U ? 29U * 86'400U : 60U);
  }
  CHECK_EQ(protocol->profile().current_retention_ms, 3'600'000U);
  CHECK_EQ(protocol->profile().forecast_retention_ms, 86'400'000U);
}

TEST_CASE("Open-Meteo validates the whole value of unknown fields") {
  for (const auto* extra : {"[1,]", "[0 1]", "{\"x\":[true,]}", "{1:2}", "{\"a\" 2}", "{\"a\":}",
                            "[1e]", "[false true]", "\"\\ud800\"", "\"\xff\""}) {
    auto payload = forecast_payload();
    payload.insert(1, std::string{"\"extra\":"} + extra + ",");
    std::vector<std::uint8_t> bytes(payload.begin(), payload.end());
    weather::WeatherData data{};
    CHECK_FALSE(open_meteo().decode(bytes, kCodecRequest, data) ==
                weather::ForecastCodecStatus::ok);
  }
  auto payload = forecast_payload();
  payload.insert(1, R"("extra":[{},null,[],{"x":"\ud83d\ude00","y":-2e+3}],)");
  std::vector<std::uint8_t> bytes(payload.begin(), payload.end());
  weather::WeatherData data{};
  CHECK_EQ(open_meteo().decode(bytes, kCodecRequest, data), weather::ForecastCodecStatus::ok);
}

TEST_CASE("Open-Meteo parser accepts the fixed current and six-hour response") {
  std::string payload = forecast_payload();
  std::vector<std::uint8_t> bytes(payload.begin(), payload.end());
  weather::WeatherData data{};
  CHECK(open_meteo().decode(bytes, kCodecRequest, data) == weather::ForecastCodecStatus::ok);
  CHECK(data.current.origin == weather::WeatherOrigin::model);
  CHECK(data.current.condition == weather::WeatherCondition::overcast);
  CHECK(data.current.period.start_utc_seconds == 1'799'999'100);
  CHECK(data.current.period.end_utc_seconds == 1'800'000'000);
  CHECK(data.forecast_count == weather::kForecastHourCount);
  CHECK(data.current.air_temperature_c == doctest::Approx(20.5F));
  CHECK(data.current.dew_point_c == doctest::Approx(11.25F));
  CHECK(data.current.wind_direction_degrees == doctest::Approx(275.0F));
  CHECK(data.current.wind_gusts_kmh == doctest::Approx(22.8F));
  CHECK(data.current.visibility_m == doctest::Approx(18'400.0F));
  CHECK(data.forecast[5].utc_unix_seconds == 1'800'021'600);
  CHECK(data.forecast[5].period.start_utc_seconds == 1'800'018'000);
  CHECK(data.forecast[5].period.end_utc_seconds == 1'800'021'600);
  CHECK(data.forecast[5].any_probability_percent == 10U);
  CHECK_FALSE(weather::has_field(data.forecast[5].fields, weather::WeatherField::rain_probability));
}

TEST_CASE("WTHR-018 Yandex Smart Home uses a key-free JSON POST and a validated header") {
  using weather::ForecastCodecStatus;
  using weather::ProviderId;
  const auto* protocol = weather::find_weather_protocol(ProviderId::yandex);
  CHECK(protocol != nullptr);
  if (protocol == nullptr) return;
  const weather::ForecastQuery query{
      .latitude_e6 = -500'000, .longitude_e6 = 180'000'000, .reference_utc_seconds = 1'800'000'000};
  weather::ForecastUrl url{};
  CHECK_EQ(protocol->build_url(query, url), ForecastCodecStatus::ok);
  CHECK_EQ(protocol->host(), "api.weather.yandex.ru");
  CHECK_EQ(weather::validated_forecast_path(*protocol, url), "/graphql/query");
  const auto* open_meteo = weather::find_weather_protocol(ProviderId::open_meteo);
  if (open_meteo != nullptr) CHECK(weather::validated_forecast_path(*open_meteo, url).empty());

  const auto auth = protocol->authentication();
  CHECK_EQ(auth.location, weather::ForecastKeyLocation::header);
  CHECK_EQ(auth.name, "X-Yandex-Weather-Key");
  CHECK(weather::valid_forecast_authentication(auth, "synthetic-header-token"));
  CHECK_FALSE(weather::valid_forecast_authentication(auth, ""));
  CHECK_FALSE(weather::valid_forecast_authentication(auth, "synthetic\r\nInjected: x"));
  CHECK_FALSE(weather::valid_forecast_authentication(auth, "synthetic\tvalue"));
  CHECK_FALSE(
      weather::valid_forecast_authentication({weather::ForecastKeyLocation::none, {}}, "token"));
  std::array<char, weather::kMaximumForecastRequestBodyBytes> bytes{};
  std::size_t size{};
  CHECK_EQ(protocol->build_json_body(query, bytes, size), ForecastCodecStatus::ok);
  const std::string_view body{bytes.data(), size};
  CHECK_EQ(
      body,
      R"({"query":"{serverTime weatherByPoint(request:{lat:-0.500000,lon:180.000000}){now{temperature feelsLike windSpeed condition} forecast{days{hours{time temperature condition}}}}}"})");
  CHECK(body.find(auth.name) == std::string_view::npos);
  CHECK_EQ(protocol->build_json_body(query, std::span(bytes).first(20U), size),
           ForecastCodecStatus::capacity_exceeded);
  CHECK_EQ(size, 0U);
}

TEST_CASE("WTHR-014 Yandex retains usable GraphQL partial data and native UTC times") {
  using weather::ForecastCodecStatus;
  using weather::WeatherField;
  const auto* protocol = weather::find_weather_protocol(weather::ProviderId::yandex);
  CHECK(protocol != nullptr);
  if (protocol == nullptr) return;
  // The request starts on leap day at 16:30 UTC, which is 22:00 in the response time zone.
  constexpr weather::ForecastQuery query{.reference_utc_seconds = 1'709'224'200};
  weather::WeatherData data{};
  const auto decode = [&](const std::string_view fixture) {
    std::vector<std::uint8_t> bytes(fixture.begin(), fixture.end());
    return protocol->decode(bytes, query, data);
  };
  const auto response = R"({
    "errors":[{"message":"synthetic partial error","path":["data","forecast",1]}],
    "data":{
      "weatherByPoint":{
        "now":{"temperature":0,"windSpeed":2.5,"condition":"THUNDERSTORM_WITH_HAIL","feelsLike":null,"humidity":90},
        "forecast":{"days":[
          {"hours":[{"time":"2024-02-29T22:00:00+05:30","temperature":10},
                    {"time":"2024-02-29T23:00:00+05:30","temperature":-2,"condition":"SNOW"}]},
          {"hours":[{"time":"2024-03-01T00:00:00+05:30","temperature":0,"condition":"UNMAPPED"},
                    {"time":"2024-02-30T01:00:00+05:30","temperature":25},
                    {"time":"2024-03-01T02:00:00.123+05:30","condition":"CLEAR"}]}
        ]}
      },
      "serverTime":"2024-02-29T22:00:00.123456789+05:30"
    }
  })";
  CHECK_EQ(decode(response), ForecastCodecStatus::ok);
  CHECK_EQ(data.current.utc_unix_seconds, query.reference_utc_seconds);
  CHECK_EQ(data.current.air_temperature_c, 0.0F);
  CHECK_EQ(data.current.wind_speed_kmh, 9.0F);
  CHECK_EQ(data.current.condition, weather::WeatherCondition::thunderstorm);
  CHECK(weather::has_field(data.current.fields, WeatherField::air_temperature));
  CHECK_FALSE(weather::has_field(data.current.fields, WeatherField::apparent_temperature));
  CHECK_FALSE(weather::has_field(data.current.fields, WeatherField::relative_humidity));
  CHECK_EQ(data.forecast_count, 3U);
  CHECK_EQ(data.forecast[0].utc_unix_seconds, query.reference_utc_seconds + 3'600);
  CHECK_EQ(data.forecast[1].utc_unix_seconds, query.reference_utc_seconds + 7'200);
  CHECK_EQ(data.forecast[2].utc_unix_seconds, query.reference_utc_seconds + 14'400);
  CHECK_EQ(data.forecast[1].condition, weather::WeatherCondition::unknown);
  CHECK_FALSE(weather::has_field(data.forecast[2].fields, WeatherField::air_temperature));
  CHECK_FALSE(weather::has_field(data.forecast[0].fields, WeatherField::precipitation_amount));
  CHECK_EQ(data.forecast[0].period.start_utc_seconds, 0);
  CHECK_EQ(data.provider_issued_utc_seconds, 0);

  CHECK_EQ(decode(R"({"data":{"weatherByPoint":null}})"),
           ForecastCodecStatus::location_unavailable);
  CHECK_EQ(decode(R"({"errors":[{"message":"synthetic failure"}],"data":null})"),
           ForecastCodecStatus::provider_error);
  CHECK_EQ(
      decode(
          R"({"data":{"serverTime":"2024-02-29T16:30:00Z","weatherByPoint":{"now":{"temperature":-3}}}})"),
      ForecastCodecStatus::ok);
  CHECK_EQ(data.current.utc_unix_seconds, query.reference_utc_seconds);
  CHECK_EQ(
      decode(
          R"({"data":{"serverTime":"2024-02-29T16:30:00+05:99","weatherByPoint":{"now":{"temperature":-3}}}})"),
      ForecastCodecStatus::missing_field);
  CHECK_EQ(decode(R"({"data":{"weatherByPoint":)"), ForecastCodecStatus::malformed_json);
  std::string dense{R"({"data":{"weatherByPoint":{"forecast":{"days":[)"};
  for (const auto date : {"2024-02-29", "2024-03-01"}) {
    if (dense.back() != '[') dense += ',';
    dense += R"({"hours":[)";
    for (int hour = 0; hour < 24; ++hour) {
      if (hour != 0) dense += ',';
      dense += R"({"time":")";
      dense += date;
      dense += 'T';
      if (hour < 10) dense += '0';
      dense += std::to_string(hour);
      dense += R"(:00:00.123456789+05:30","temperature":-10,"condition":"THUNDERSTORM_WITH_HAIL"})";
    }
    dense += "]}";
  }
  dense += "]}}}}";
  CHECK_GT(dense.size(), weather::kCompactForecastPayloadBytes);
  CHECK_LE(dense.size(), protocol->payload_capacity());
  CHECK_EQ(decode(dense), ForecastCodecStatus::ok);
  CHECK_EQ(data.forecast_count, weather::kForecastHourCount);
  CHECK_EQ(data.current.fields, 0U);
  std::vector<std::uint8_t> oversized(protocol->payload_capacity() + 1U);
  CHECK_EQ(protocol->decode(oversized, query, data), ForecastCodecStatus::capacity_exceeded);
}

TEST_CASE("WTHR-008 Yandex limits attempts across failures, reconnect and provider switches") {
  using weather::ProviderId;
  using weather::ProviderResultStatus;
  FakeProvider provider;
  weather::WeatherStorage storage;
  weather::WeatherService service{provider, storage};
  auto yandex = enabled_configuration();
  yandex.provider = ProviderId::yandex;
  yandex.refresh_interval = weather::RefreshInterval::hours_3;
  CHECK(yandex.api_key.assign("synthetic-yandex-key"));
  constexpr core::MonotonicTimeMs hour{3'600'000U};
  CHECK(service.apply_configuration(yandex, 100U));
  CHECK_EQ(service.snapshot(100U).refresh_interval, weather::RefreshInterval::hours_3);
  CHECK_EQ(service.snapshot(100U).effective_refresh_ms, hour);
  service.service(100U, true, valid_clock(100U));
  CHECK(provider.pending);
  CHECK_EQ(provider.last_request.provider, ProviderId::yandex);
  service.service(101U, false, valid_clock(101U));
  service.service(102U, true, valid_clock(102U));
  CHECK_FALSE(provider.pending);
  CHECK_EQ(service.next_action_ms(), 100U + hour);

  CHECK(service.apply_configuration(enabled_configuration(), 103U));
  service.service(103U, true, valid_clock(103U));
  CHECK(provider.pending);
  CHECK_EQ(provider.last_request.provider, ProviderId::open_meteo);
  CHECK(provider.last_request.api_key.view().empty());
  CHECK(service.apply_configuration(yandex, 104U));
  service.service(104U, true, valid_clock(104U));
  CHECK_FALSE(provider.pending);
  CHECK_EQ(service.next_action_ms(), 100U + hour);

  service.service(100U + hour, true, valid_clock(100U + hour));
  CHECK(provider.pending);
  provider.result = {.status = ProviderResultStatus::rate_limited,
                     .retry_after_seconds = 7'200U,
                     .http_status = 429U};
  provider.complete = true;
  service.service(101U + hour, true, valid_clock(101U + hour));
  CHECK_EQ(service.next_action_ms(), 101U + (3U * hour));

  const auto after_retry = service.next_action_ms();
  service.service(after_retry, true, valid_clock(after_retry));
  CHECK(provider.pending);
  provider.result = {.status = ProviderResultStatus::success};
  provider.result.data.current = {
      .utc_unix_seconds = valid_clock(after_retry).utc_unix_seconds,
      .air_temperature_c = 12.0F,
      .fields = weather::field_bit(weather::WeatherField::air_temperature),
  };
  provider.complete = true;
  service.service(after_retry + 1U, true, valid_clock(after_retry + 1U));
  CHECK_EQ(service.snapshot(after_retry + 1U).state, weather::WeatherServiceState::ready);
  CHECK_EQ(service.next_action_ms(), after_retry + 1U + hour);

  auto open_meteo = enabled_configuration();
  open_meteo.refresh_interval = yandex.refresh_interval;
  CHECK(service.apply_configuration(open_meteo, after_retry + 2U));
  CHECK_EQ(service.snapshot(after_retry + 2U).effective_refresh_ms, 3U * hour);
  CHECK_FALSE(service.snapshot(after_retry + 2U).has_acquisition);
}

TEST_CASE("Open-Meteo parser rejects incomplete and trailing payloads") {
  std::vector<std::uint8_t> incomplete{'{', '}', '\0'};
  weather::WeatherData data{};
  CHECK(open_meteo().decode(std::span<std::uint8_t>{incomplete.data(), incomplete.size() - 1U},
                            kCodecRequest, data) == weather::ForecastCodecStatus::missing_field);

  std::string payload = forecast_payload() + " trailing";
  std::vector<std::uint8_t> trailing(payload.begin(), payload.end());
  CHECK(open_meteo().decode(trailing, kCodecRequest, data) ==
        weather::ForecastCodecStatus::malformed_json);
}

TEST_CASE("WTHR-014 Open-Meteo preserves independent fields, zeros, unknown codes and UTC gaps") {
  using weather::WeatherField;
  const auto parse = [](const std::string& input, weather::WeatherData& data) {
    std::vector<std::uint8_t> bytes(input.begin(), input.end());
    return open_meteo().decode(bytes, kCodecRequest, data);
  };
  weather::WeatherData data{};
  CHECK_EQ(parse(R"({"current":{"time":1800000000,"temperature_2m":0,"precipitation":0,)"
                 R"("relative_humidity_2m":null,"visibility":-1,"weather_code":20,)"
                 R"("unrecognized_field_with_a_name_longer_than_the_old_key_buffer":{"x":true}}})",
                 data),
           weather::ForecastCodecStatus::ok);
  CHECK(weather::has_field(data.current.fields, WeatherField::air_temperature));
  CHECK_EQ(data.current.air_temperature_c, 0.0F);
  CHECK(data.current.condition == weather::WeatherCondition::unknown);
  CHECK(weather::has_field(data.current.fields, WeatherField::condition));
  CHECK_FALSE(weather::has_field(data.current.fields, WeatherField::precipitation_amount));
  CHECK_FALSE(weather::has_field(data.current.fields, WeatherField::relative_humidity));
  CHECK_FALSE(weather::has_field(data.current.fields, WeatherField::visibility));
  CHECK_EQ(data.forecast_count, 0U);

  CHECK_EQ(parse(R"({"hourly":{"temperature_2m":[null,13,0],"weather_code":[3,97,85],)"
                 R"("time":[1800000000,1800003600,1800010800],)"
                 R"("precipitation_probability":[null,null,0],"precipitation":[0,1]}})",
                 data),
           weather::ForecastCodecStatus::ok);
  CHECK_EQ(data.current.fields, 0U);
  CHECK_EQ(data.forecast_count, 2U);
  CHECK_EQ(data.forecast[0].condition, weather::WeatherCondition::thunderstorm);
  CHECK_EQ(data.forecast[1].utc_unix_seconds, 1'800'010'800);
  CHECK_EQ(data.forecast[1].condition, weather::WeatherCondition::snow_showers);
  CHECK_EQ(data.forecast[1].any_probability_percent, 0U);
  CHECK(weather::has_field(data.forecast[1].fields, WeatherField::any_probability));
  CHECK_FALSE(weather::has_field(data.forecast[1].fields, WeatherField::precipitation_amount));
  CHECK_FALSE(weather::has_field(data.forecast[0].fields, WeatherField::any_probability));
  CHECK_EQ(parse(R"({"current":{"temperature_2m":0}})", data),
           weather::ForecastCodecStatus::missing_field);
  CHECK_EQ(parse(R"({"error":true,"reason":"invalid location"})", data),
           weather::ForecastCodecStatus::provider_error);
}

TEST_CASE(
    "WTHR-009 and WTHR-016 cache retains true coarse periods and clears profile-expired values") {
  static const auto kProfile = [] {
    auto descriptor = open_meteo().profile();
    descriptor.current_retention_ms = 3'000U;
    descriptor.minimum_refresh_ms = 2U * 60U * 60U * 1'000U;
    return descriptor;
  }();
  FakeProvider provider;
  provider.profile_descriptor = &kProfile;
  weather::WeatherStorage storage;
  weather::WeatherService service{provider, storage};
  CHECK(service.apply_configuration(enabled_configuration(), 1U));
  auto clock = valid_clock(1U);
  service.service(1U, true, clock);
  provider.result = successful_result();
  provider.result.data.forecast_count = 2U;
  const auto start = provider.result.data.forecast_start_utc_seconds;
  provider.result.data.forecast[0].period = {start, start + 10'800};
  provider.result.data.forecast[0].resolution_seconds = 10'800;
  provider.result.data.forecast[1].utc_unix_seconds = start + 10'800;
  provider.result.data.forecast[1].period = {start + 10'800, start + 21'600};
  provider.result.data.forecast[1].resolution_seconds = 10'800;
  provider.complete = true;
  service.service(2U, true, clock);
  CHECK_EQ(service.snapshot(2U).effective_refresh_ms, kProfile.minimum_refresh_ms);

  service.service(1'001U, false, clock);
  service.service(1'100U, true, clock);
  CHECK_FALSE(provider.pending);
  CHECK_EQ(service.next_action_ms(), 2U + kProfile.minimum_refresh_ms);
  CHECK_EQ(service.snapshot(1'200U).current_expiry_ms, 3'002U);

  clock.utc_unix_seconds = start + 3'600;
  service.service(3'003U, true, clock);
  auto snapshot = service.snapshot(3'003U);
  CHECK_EQ(snapshot.current_freshness, weather::WeatherFreshness::expired);
  CHECK_EQ(storage.data.current.fields, 0U);
  CHECK_EQ(storage.data.current.air_temperature_c, 0.0F);
  CHECK_EQ(snapshot.data.forecast_count, 2U);
  CHECK_EQ(snapshot.data.forecast[0].period.end_utc_seconds, start + 10'800);

  clock.utc_unix_seconds = start + 10'800;
  service.service(3'004U, true, clock);
  snapshot = service.snapshot(3'004U);
  CHECK_EQ(snapshot.data.forecast_count, 1U);
  CHECK_EQ(snapshot.data.forecast[0].utc_unix_seconds, start + 10'800);
  CHECK_EQ(snapshot.data.forecast_start_utc_seconds, start);
  CHECK_EQ(storage.data.forecast[1].fields, 0U);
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
  CHECK(provider.last_request.query.latitude_e6 == configuration.location.latitude_e6);

  provider.result = successful_result();
  provider.complete = true;
  service.service(2'100U, true, valid_clock(2'100U));
  const weather::WeatherSnapshot ready = service.snapshot(2'100U);
  CHECK(ready.state == weather::WeatherServiceState::ready);
  CHECK(ready.has_acquisition);
  CHECK(ready.current_freshness == weather::WeatherFreshness::fresh);
  CHECK(ready.forecast_freshness == weather::WeatherFreshness::fresh);
  CHECK(ready.location == configuration.location);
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
  CHECK(service.snapshot(2'100U + weather::kForecastExpiryMs + 1U).has_acquisition);
}

TEST_CASE("WTHR-008 reconnect and presentation edits preserve the acquisition and deadline") {
  FakeProvider provider;
  weather::WeatherStorage storage;
  weather::WeatherService service{provider, storage};
  auto configuration = enabled_configuration();
  configuration.refresh_interval = weather::RefreshInterval::hours_3;
  CHECK(service.apply_configuration(configuration, 1'000U));
  service.service(1'000U, true, valid_clock(1'000U));
  provider.result = successful_result();
  provider.complete = true;
  service.service(2'000U, true, valid_clock(2'000U));
  const auto due = service.next_action_ms();
  CHECK_EQ(due, 2'000U + weather::refresh_interval_ms(configuration.refresh_interval));

  service.service(3'000U, false, {});
  CHECK(configuration.time_zone.assign("UTC"));
  CHECK(service.apply_configuration(configuration, 4'000U));
  constexpr auto reconnected = 20U * 60U * 1'000U;
  service.service(reconnected, true, valid_clock(reconnected));
  const auto retained = service.snapshot(reconnected);
  CHECK_FALSE(provider.pending);
  CHECK_EQ(retained.acquired_ms, 2'000U);
  CHECK_EQ(retained.time_zone.view(), "UTC");
  CHECK_EQ(retained.next_action_ms, due);
  configuration.refresh_interval = weather::RefreshInterval::hour_1;
  CHECK(service.apply_configuration(configuration, reconnected));
  const auto new_due = 2'000U + weather::refresh_interval_ms(configuration.refresh_interval);
  CHECK_EQ(service.next_action_ms(), new_due);
  CHECK_EQ(service.snapshot(reconnected).acquired_ms, 2'000U);
  service.service(new_due, true, valid_clock(new_due));
  CHECK(provider.pending);
  CHECK(configuration.time_zone.assign("Europe/Moscow"));
  CHECK(service.apply_configuration(configuration, new_due + 1U));
  CHECK(provider.pending);
  CHECK_EQ(provider.cancel_count, 0U);
}

TEST_CASE("Weather service applies bounded failure backoff and provider retry hint") {
  FakeProvider provider;
  weather::WeatherStorage storage;
  weather::WeatherService service{provider, storage};
  auto configuration = enabled_configuration();
  CHECK(service.apply_configuration(configuration, 1'000U));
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
    CHECK_FALSE(failed.has_acquisition);
    CHECK(failed.next_action_ms == completion_ms + expected_delays[index]);
    configuration.refresh_interval = weather::RefreshInterval::minutes_15;
    CHECK(service.apply_configuration(configuration, completion_ms + 1U));
    CHECK_EQ(service.next_action_ms(), failed.next_action_ms);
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

TEST_CASE("WTHR-010 TLS evidence survives retry and clears after a successful acquisition") {
  FakeProvider provider;
  weather::WeatherStorage storage;
  weather::WeatherService service{provider, storage};
  CHECK(service.apply_configuration(enabled_configuration(), 1'000U));
  service.service(1'000U, true, valid_clock(1'000U));
  provider.result = {
      .status = weather::ProviderResultStatus::tls_failed,
      .detail = 0x801AU,
      .transport_error = {.tls_code = -0x2700, .certificate_flags = 0x08U, .socket_errno = 11}};
  provider.complete = true;
  service.service(1'001U, true, valid_clock(1'001U));
  const auto failed = service.snapshot(1'001U);
  CHECK_EQ(failed.last_detail, 0x801AU);
  CHECK_EQ(failed.transport_error.tls_code, -0x2700);
  CHECK_EQ(failed.transport_error.certificate_flags, 0x08U);
  CHECK_EQ(failed.transport_error.socket_errno, 11);
  service.service(failed.next_action_ms, true, valid_clock(failed.next_action_ms));
  CHECK_EQ(service.snapshot(failed.next_action_ms).transport_error.tls_code, -0x2700);
  provider.result = successful_result();
  provider.complete = true;
  service.service(failed.next_action_ms + 1U, true, valid_clock(failed.next_action_ms + 1U));
  const auto recovered = service.snapshot(failed.next_action_ms + 1U);
  CHECK_EQ(recovered.last_result, weather::ProviderResultStatus::success);
  CHECK_EQ(recovered.transport_error.tls_code, 0);
  CHECK_EQ(recovered.transport_error.certificate_flags, 0U);
  CHECK_EQ(recovered.transport_error.socket_errno, 0);

  service.service(recovered.next_action_ms, true, valid_clock(recovered.next_action_ms));
  provider.result = {.status = weather::ProviderResultStatus::tls_failed,
                     .transport_error = {.tls_code = -141}};
  provider.complete = true;
  service.service(recovered.next_action_ms + 1U, true, valid_clock(recovered.next_action_ms + 1U));
  const auto retry_ms = service.next_action_ms();
  provider.allow_start = false;
  service.service(retry_ms, true, valid_clock(retry_ms));
  CHECK_EQ(service.snapshot(retry_ms).last_result, weather::ProviderResultStatus::busy);
  CHECK_EQ(service.snapshot(retry_ms).transport_error.tls_code, 0);
}

TEST_CASE("Weather service cancels an in-flight request and retries immediately after recovery") {
  FakeProvider provider;
  weather::WeatherStorage storage;
  weather::WeatherService service{provider, storage};
  CHECK(service.apply_configuration(enabled_configuration(), 1'000U));
  service.service(1'000U, true, valid_clock(1'000U));
  CHECK(provider.pending);
  const auto fetching_revision = service.snapshot(1'000U).revision;

  service.service(1'100U, false, valid_clock(1'100U));
  CHECK_FALSE(provider.pending);
  CHECK(provider.cancel_count == 1U);
  const auto offline = service.snapshot(1'100U);
  CHECK_EQ(offline.state, weather::WeatherServiceState::waiting_for_dependencies);
  CHECK_GT(offline.revision, fetching_revision);
  service.service(1'200U, false, valid_clock(1'200U));
  CHECK_EQ(service.snapshot(1'200U).revision, offline.revision);

  service.service(2'000U, true, valid_clock(2'000U));
  CHECK(provider.pending);
  CHECK(service.snapshot(2'000U).state == weather::WeatherServiceState::fetching);
}

TEST_CASE("WTHR-018 switches protocol without mixing credentials, results, or retry floors") {
  const FixtureProtocol fixture;
  FakeProvider provider;
  provider.fixture = &fixture;
  weather::WeatherStorage storage;
  weather::WeatherService service{provider, storage};
  const auto open_meteo = enabled_configuration();
  CHECK(service.apply_configuration(open_meteo, 1U));
  service.service(1U, true, valid_clock(1U));
  const auto old_generation = provider.last_request.generation;
  CHECK(provider.last_request.api_key.view().empty());

  auto keyed = open_meteo;
  keyed.provider = weather::ProviderId::weatherapi;
  CHECK_FALSE(service.apply_configuration(keyed, 2U));
  CHECK(provider.pending);
  CHECK(keyed.api_key.assign("host-fixture-token"));
  CHECK(service.apply_configuration(keyed, 2U));
  CHECK_EQ(provider.cancel_count, 1U);
  CHECK(service.snapshot(2U).profile == &fixture.profile());
  CHECK(service.snapshot(2U).data.current.fields == 0U);
  service.service(2U, true, valid_clock(2U));
  CHECK_EQ(provider.last_request.api_key.view(), "host-fixture-token");
  CHECK_EQ(provider.last_request.provider, weather::ProviderId::weatherapi);
  CHECK_NE(provider.last_request.generation, old_generation);
  provider.result = successful_result();
  provider.result.generation = old_generation;
  provider.complete = true;
  service.service(3U, true, valid_clock(3U));
  CHECK_EQ(service.snapshot(3U).state, weather::WeatherServiceState::fetching);
  CHECK_EQ(service.snapshot(3U).data.current.fields, 0U);

  provider.result = {.status = weather::ProviderResultStatus::success};
  std::array<std::uint8_t, 1> payload{23U};
  CHECK_EQ(fixture.decode(payload, provider.last_request.query, provider.result.data),
           weather::ForecastCodecStatus::ok);
  provider.complete = true;
  service.service(4U, true, valid_clock(4U));
  CHECK_EQ(service.snapshot(4U).data.current.air_temperature_c, 23.0F);

  const auto retry_start = service.next_action_ms();
  service.service(retry_start, true, valid_clock(retry_start));
  CHECK(provider.pending);
  provider.result = {.status = weather::ProviderResultStatus::rate_limited,
                     .retry_after_seconds = 3'600U,
                     .http_status = 429U};
  provider.complete = true;
  service.service(retry_start + 1U, true, valid_clock(retry_start + 1U));
  const auto not_before = service.next_action_ms();
  CHECK(service.apply_configuration(open_meteo, retry_start + 2U));
  CHECK_EQ(service.snapshot(retry_start + 2U).data.current.fields, 0U);
  service.service(retry_start + 2U, true, valid_clock(retry_start + 2U));
  CHECK(provider.pending);
  CHECK(provider.last_request.api_key.view().empty());
  CHECK(keyed.api_key.assign("rotated-host-fixture-token"));
  CHECK(service.apply_configuration(keyed, retry_start + 3U));
  service.service(retry_start + 4U, false, valid_clock(retry_start + 4U));
  service.service(not_before - 1U, true, valid_clock(not_before - 1U));
  CHECK_EQ(service.next_action_ms(), not_before);
  CHECK_FALSE(provider.pending);
  service.service(not_before, true, valid_clock(not_before));
  CHECK(provider.pending);
  CHECK_EQ(provider.last_request.api_key.view(), "rotated-host-fixture-token");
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
