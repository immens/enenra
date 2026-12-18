#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <string>
#include <string_view>

#include "enenra/weather/forecast_protocol.h"
#include "enenra/web/weather_api.h"
#include "platform/forecast_http_response.h"

namespace {
using namespace enenra;

constexpr std::int64_t kReferenceUtc = 1'800'000'000;
constexpr core::MonotonicTimeMs kStartMs = 1'000U;
constexpr core::MonotonicTimeMs kCompletionMs = 3'000U;

struct Fixture {
  weather::ProviderId provider;
  std::string_view key;
  std::string_view prefix;
  std::string_view current;
  std::string_view forecast;
  std::string_view suffix;
};

constexpr std::array kFixtures{
    Fixture{weather::ProviderId::open_meteo, "", "{",
            R"("current":{"time":1800000000,"temperature_2m":0,"weather_code":999})",
            R"("hourly":{"time":[1800003600,1800010800],"temperature_2m":[0,2]})", "}"},
    Fixture{weather::ProviderId::weatherapi, "weatherapi-synthetic-key", "{",
            R"("current":{"last_updated_epoch":1800000000,"temp_c":0,"condition":{"code":9999}})",
            R"("forecast":{"forecastday":[{"hour":[{"time_epoch":1800003600,"temp_c":0},)"
            R"({"time_epoch":1800010800,"temp_c":2}]}]})",
            "}"},
    Fixture{weather::ProviderId::yandex, "yandex-synthetic-key",
            R"({"data":{"serverTime":"2027-01-15T08:00:00Z","weatherByPoint":{)",
            R"("now":{"temperature":0,"condition":"UNMAPPED"})",
            R"("forecast":{"days":[{"hours":[{"time":"2027-01-15T09:00:00Z","temperature":0},)"
            R"({"time":"2027-01-15T11:00:00Z","temperature":2}]}]})",
            "}}}"},
};

// Control delivery timing at the same mailbox boundary as the target worker.
class ForecastMailbox final : public weather::IWeatherProvider {
 public:
  const weather::WeatherProfile* profile(weather::ProviderId provider) const noexcept override {
    const auto* protocol = weather::find_weather_protocol(provider);
    return protocol == nullptr ? nullptr : &protocol->profile();
  }

  bool start(const weather::ForecastRequest& request) noexcept override {
    last_request = request;
    return true;
  }

  weather::ProviderPollStatus poll(weather::ProviderResult& output) noexcept override {
    if (result.status == weather::ProviderResultStatus::none) {
      return weather::ProviderPollStatus::pending;
    }
    output = result;
    result = {};
    return weather::ProviderPollStatus::complete;
  }

  void cancel() noexcept override { ++cancellations; }

  weather::ForecastRequest last_request{};
  weather::ProviderResult result{};
  unsigned cancellations{};
};

weather::WeatherConfiguration configuration_for(const Fixture& fixture) {
  weather::WeatherConfiguration configuration{.provider = fixture.provider, .enabled = true};
  configuration.location.configured = true;
  CHECK(configuration.api_key.assign(fixture.key));
  return configuration;
}

time::WallClockSnapshot clock_at(const core::MonotonicTimeMs now_ms) {
  return {
      .validity = time::WallClockValidity::valid,
      .utc_unix_seconds = kReferenceUtc + static_cast<std::int64_t>((now_ms - kStartMs) / 1'000U),
      .captured_ms = now_ms};
}

weather::ProviderResult decode_response(const Fixture& fixture,
                                        const weather::ForecastRequest& request, const bool current,
                                        const bool forecast) {
  const auto* protocol = weather::find_weather_protocol(fixture.provider);
  CHECK(protocol != nullptr);
  if (protocol == nullptr) return {};
  std::string body{fixture.prefix};
  if (current) body.append(fixture.current);
  if (current && forecast) body.push_back(',');
  if (forecast) body.append(fixture.forecast);
  body.append(fixture.suffix);

  std::array<std::uint8_t, weather::kMaximumForecastPayloadBytes> payload{};
  station::ForecastHttpResponse http;
  CHECK_LE(protocol->payload_capacity(), payload.size());
  if (protocol->payload_capacity() > payload.size()) return {};
  http.reset(std::span(payload).first(protocol->payload_capacity()));
  const auto wire =
      "HTTP/1.1 200 OK\r\nContent-Length: " + std::to_string(body.size()) + "\r\n\r\n" + body;
  const std::string_view wire_view{wire};
  for (std::size_t offset = 0; offset < wire.size(); offset += 17U) {
    const bool accepted = http.feed(wire_view.substr(offset, 17U));
    CHECK(accepted);
    if (!accepted) return {};
  }
  CHECK(http.complete());
  CHECK_EQ(http.size(), body.size());
  weather::ProviderResult result{.status = weather::ProviderResultStatus::success,
                                 .http_status = http.status(),
                                 .generation = request.generation};
  CHECK_EQ(protocol->decode(std::span(payload).first(http.size()), request.query, result.data),
           weather::ForecastCodecStatus::ok);
  return result;
}

std::string web_response(const weather::WeatherSnapshot& snapshot, bool startup = false) {
  std::string body;
  const web::JsonChunkSink sink{.context = &body,
                                .write = [](void* context, const std::string_view chunk) noexcept {
                                  static_cast<std::string*>(context)->append(chunk);
                                  return true;
                                }};
  CHECK_EQ(web::stream_weather_json(snapshot, sink, startup), web::WebStatusApiStatus::ok);
  return body;
}

bool includes(const std::string_view text, const std::string_view part) {
  return text.find(part) != std::string_view::npos;
}
}  // namespace

TEST_CASE("Weather startup evidence survives recovery and resets with the source") {
  const auto& fixture = kFixtures[1];
  ForecastMailbox mailbox;
  weather::WeatherStorage storage;
  weather::WeatherService service{mailbox, storage};
  auto configuration = configuration_for(fixture);
  CHECK(service.apply_configuration(configuration, kStartMs));
  auto now = kStartMs;
  for (const auto bytes : {8192U, 16384U}) {
    service.service(now, true, clock_at(now));
    mailbox.result = {.status = weather::ProviderResultStatus::timeout,
                      .http_status = 200U,
                      .generation = mailbox.last_request.generation,
                      .transfer = {.elapsed_ms = 15000U,
                                   .sent_ms = 300U,
                                   .first_byte_ms = 420U,
                                   .headers_complete_ms = 440U,
                                   .first_body_ms = 450U,
                                   .last_byte_ms = 700U,
                                   .socket_last_byte_ms = 725U,
                                   .max_poll_gap_ms = 12U,
                                   .read_waits = 1400U,
                                   .received_bytes = bytes + 300U,
                                   .body_bytes = bytes,
                                   .content_length = 36065U,
                                   .minimum_free_stack_bytes = 2100U,
                                   .socket_bytes = bytes + 900U,
                                   .socket_bytes_since_http = 480U,
                                   .socket_waits = 1399U,
                                   .socket_want_bytes = 100U}};
    now += 15000U;
    service.service(now, true, clock_at(now));
    now = service.next_action_ms();
  }
  service.service(now, true, clock_at(now));
  mailbox.result = decode_response(fixture, mailbox.last_request, true, true);
  mailbox.result.transfer.complete = true;
  service.service(now + 100U, true, clock_at(now + 100U));
  const auto ready = service.snapshot(now + 100U);
  CHECK_EQ(ready.last_result, weather::ProviderResultStatus::success);
  CHECK_EQ(ready.startup_attempts.size(), 3U);
  if (ready.startup_attempts.size() != 3U) return;
  CHECK_EQ(ready.startup_attempts[0].transfer.body_bytes, 8192U);
  CHECK_EQ(ready.startup_attempts[1].transfer.body_bytes, 16384U);
  CHECK(ready.startup_attempts[2].transfer.complete);
  CHECK_FALSE(includes(web_response(ready), "startup_attempts"));
  const auto json = web_response(ready, true);
  CHECK(includes(json, R"("startup_attempts":[{"status":"timeout","http_status":200)"));
  CHECK(includes(json, R"("body_bytes":16384,"content_length":36065,"complete":false)"));
  CHECK(includes(json, R"("headers_complete_ms":440,"first_body_ms":450)"));
  CHECK(includes(json, R"("headers_complete_ms":null,"first_body_ms":null)"));
  CHECK(includes(json, R"("received_bytes":16684,"body_bytes":16384)"));
  CHECK(includes(json, R"("socket_bytes":17284,"socket_last_byte_ms":725)"));
  CHECK(includes(json,
                 R"("socket_bytes_since_http":480,"socket_waits":1399,"socket_want_bytes":100)"));
  CHECK(includes(json, R"("socket_bytes":null,"socket_last_byte_ms":null)"));
  CHECK(includes(json, R"("minimum_free_stack_bytes":2100)"));
  CHECK(includes(json, R"("max_poll_gap_ms":12,"read_waits":1400)"));
  CHECK(includes(json, R"("minimum_free_stack_bytes":null)"));
  CHECK_FALSE(includes(json, fixture.key));

  now = service.next_action_ms();
  service.service(now, true, clock_at(now));
  mailbox.result = {.status = weather::ProviderResultStatus::connection_failed,
                    .generation = mailbox.last_request.generation};
  service.service(now + 100U, true, clock_at(now + 100U));
  CHECK_EQ(service.snapshot(now + 100U).last_result,
           weather::ProviderResultStatus::connection_failed);
  CHECK_EQ(service.snapshot(now + 100U).startup_attempts[0].transfer.body_bytes, 8192U);
  ++configuration.location.latitude_e6;
  CHECK(service.apply_configuration(configuration, now + 200U));
  CHECK(includes(web_response(service.snapshot(now + 200U), true), R"("startup_attempts":[])"));
}

TEST_CASE("WTHR-007 WTHR-009 WTHR-014 equivalent weather responses retain meaning through Web") {
  using weather::WeatherField;
  using weather::WeatherFreshness;
  enum class Parts { both, current, forecast };
  for (const auto& fixture : kFixtures) {
    for (const auto parts : {Parts::both, Parts::current, Parts::forecast}) {
      CAPTURE(weather::to_string(fixture.provider));
      CAPTURE(static_cast<int>(parts));
      const bool current = parts != Parts::forecast;
      const bool forecast = parts != Parts::current;
      ForecastMailbox mailbox;
      weather::WeatherStorage storage;
      weather::WeatherService service{mailbox, storage};
      CHECK(service.apply_configuration(configuration_for(fixture), kStartMs));
      service.service(kStartMs, true, clock_at(kStartMs));
      CHECK_NE(mailbox.last_request.generation, 0U);
      mailbox.result = decode_response(fixture, mailbox.last_request, current, forecast);
      service.service(kCompletionMs, true, clock_at(kCompletionMs));
      const auto snapshot = service.snapshot(kCompletionMs);
      CHECK_EQ(snapshot.state, weather::WeatherServiceState::ready);
      CHECK(snapshot.profile != nullptr);
      if (snapshot.profile == nullptr) continue;
      CHECK_EQ(snapshot.acquired_utc_seconds, kReferenceUtc + 2);
      CHECK_EQ(snapshot.current_freshness,
               current ? WeatherFreshness::fresh : WeatherFreshness::unavailable);
      CHECK_EQ(snapshot.forecast_freshness,
               forecast ? WeatherFreshness::fresh : WeatherFreshness::unavailable);

      const auto json = web_response(snapshot);
      CHECK(includes(json, "\"relative_humidity_percent\":null"));
      CHECK(includes(json, "\"wind_gusts_kmh\":null"));
      CHECK(includes(json, "\"visibility_m\":null"));
      CHECK_FALSE(includes(json, "\"weather_code\""));
      CHECK(includes(json, snapshot.profile->attribution_url));
      CHECK(includes(json, snapshot.profile->name));
      if (!fixture.key.empty()) CHECK_FALSE(includes(json, fixture.key));

      if (parts == Parts::both) {
        const auto previous_generation = mailbox.last_request.generation;
        const auto refresh_ms = snapshot.next_action_ms;
        service.service(refresh_ms, true, clock_at(refresh_ms));
        CHECK_NE(mailbox.last_request.generation, previous_generation);
        mailbox.result = {.status = weather::ProviderResultStatus::timeout,
                          .generation = mailbox.last_request.generation};
        service.service(refresh_ms, true, clock_at(refresh_ms));
        const auto failed_refresh = service.snapshot(refresh_ms);
        CHECK_EQ(failed_refresh.last_result, weather::ProviderResultStatus::timeout);
        CHECK_EQ(failed_refresh.acquired_ms, kCompletionMs);
        CHECK_EQ(failed_refresh.current_expiry_ms, snapshot.current_expiry_ms);
        CHECK_EQ(failed_refresh.forecast_expiry_ms, snapshot.forecast_expiry_ms);
      }

      if (current) {
        CHECK_EQ(snapshot.data.current.utc_unix_seconds, kReferenceUtc);
        CHECK(weather::has_field(snapshot.data.current.fields, WeatherField::air_temperature));
        CHECK_EQ(snapshot.data.current.air_temperature_c, 0.0F);
        CHECK_EQ(snapshot.data.current.condition, weather::WeatherCondition::unknown);
        CHECK(includes(json, "\"condition\":\"unknown\""));
        CHECK(includes(json, "\"air_temperature_c\":0"));
        const auto expiry = snapshot.current_expiry_ms;
        CHECK_EQ(expiry - kCompletionMs,
                 std::min(weather::kCurrentExpiryMs, snapshot.profile->current_retention_ms));
        service.service(expiry, false, {});
        CHECK_NE(service.snapshot(expiry).current_freshness, WeatherFreshness::expired);
        service.service(expiry + 1U, false, {});
        CHECK_EQ(storage.data.current.fields, 0U);
        CHECK_EQ(service.snapshot(expiry + 1U).current_freshness, WeatherFreshness::expired);
        CHECK(includes(web_response(service.snapshot(expiry + 1U)), "\"air_temperature_c\":null"));
      } else {
        CHECK(includes(json, "\"air_temperature_c\":null"));
      }
      if (forecast) {
        CHECK_EQ(snapshot.data.forecast_count, 2U);
        CHECK_EQ(snapshot.data.forecast[0].utc_unix_seconds, kReferenceUtc + 3'600);
        CHECK_EQ(snapshot.data.forecast[0].air_temperature_c, 0.0F);
        CHECK_EQ(snapshot.data.forecast[1].utc_unix_seconds, kReferenceUtc + 10'800);
        CHECK(includes(json, "\"utc_unix_seconds\":1800003600"));
        CHECK_FALSE(includes(json, "\"utc_unix_seconds\":1800007200"));
        CHECK(includes(json, "\"utc_unix_seconds\":1800010800"));
        const auto expiry = snapshot.forecast_expiry_ms;
        CHECK_EQ(expiry - kCompletionMs,
                 std::min(weather::kForecastExpiryMs, snapshot.profile->forecast_retention_ms));
        service.service(expiry + 1U, false, {});
        CHECK_EQ(storage.data.forecast_count, 0U);
        CHECK_EQ(service.snapshot(expiry + 1U).forecast_freshness, WeatherFreshness::expired);
        CHECK(includes(web_response(service.snapshot(expiry + 1U)), "\"records\":[]"));
      } else {
        CHECK(includes(json, "\"records\":[]"));
      }
    }
  }
}

TEST_CASE("WTHR-018 a late decoded response cannot appear under another provider's attribution") {
  for (std::size_t index = 0; index < kFixtures.size(); ++index) {
    const auto& previous = kFixtures[index];
    const auto& selected = kFixtures[(index + 1U) % kFixtures.size()];
    CAPTURE(weather::to_string(previous.provider));
    CAPTURE(weather::to_string(selected.provider));
    ForecastMailbox mailbox;
    weather::WeatherStorage storage;
    weather::WeatherService service{mailbox, storage};
    CHECK(service.apply_configuration(configuration_for(previous), kStartMs));
    service.service(kStartMs, true, clock_at(kStartMs));
    CHECK_EQ(mailbox.last_request.provider, previous.provider);
    CHECK_EQ(mailbox.last_request.api_key.view(), previous.key);
    const auto late_result = decode_response(previous, mailbox.last_request, true, true);

    CHECK(service.apply_configuration(configuration_for(selected), kStartMs + 1U));
    CHECK_EQ(mailbox.cancellations, 1U);
    service.service(kStartMs + 1U, true, clock_at(kStartMs + 1U));
    CHECK_EQ(mailbox.last_request.provider, selected.provider);
    CHECK_EQ(mailbox.last_request.api_key.view(), selected.key);
    CHECK_NE(mailbox.last_request.generation, late_result.generation);
    mailbox.result = late_result;
    service.service(kStartMs + 2U, true, clock_at(kStartMs + 2U));
    const auto waiting = service.snapshot(kStartMs + 2U);
    CHECK_EQ(waiting.state, weather::WeatherServiceState::fetching);
    CHECK_EQ(waiting.provider_id, selected.provider);
    CHECK_EQ(waiting.data.current.fields, 0U);
    CHECK_EQ(waiting.data.forecast_count, 0U);
    CHECK(waiting.startup_attempts.empty());
    CHECK(includes(web_response(waiting), "\"records\":[]"));

    mailbox.result = decode_response(selected, mailbox.last_request, true, true);
    service.service(kCompletionMs, true, clock_at(kCompletionMs));
    const auto ready = service.snapshot(kCompletionMs);
    CHECK_EQ(ready.state, weather::WeatherServiceState::ready);
    CHECK(ready.profile != nullptr);
    if (ready.profile != nullptr) {
      CHECK_EQ(ready.profile->id, weather::to_string(selected.provider));
    }
    CHECK_EQ(ready.data.forecast_count, 2U);
  }
}
