#include "enenra/web/weather_api.h"

#include <array>
#include <cstdio>
#include <limits>

#include "enenra/json/json.h"
#include "enenra/weather/forecast_protocol.h"

namespace enenra::web {
namespace {

using JsonWriter = json::Writer;

[[nodiscard]] bool append_provider_choices(JsonWriter& writer) noexcept {
  if (!writer.append("[")) {
    return false;
  }
  bool first = true;
  for (const auto& choice : weather::weather_provider_choices()) {
    const auto* protocol = weather::find_weather_protocol(choice.id);
    const auto* profile = protocol == nullptr ? nullptr : &protocol->profile();
    if ((!first && !writer.append(",")) || !writer.append("{\"id\":") ||
        !writer.quoted(weather::to_string(choice.id)) || !writer.append(",\"name\":") ||
        !writer.quoted(choice.name) || !writer.append(",\"available\":") ||
        !writer.append(profile != nullptr ? "true" : "false") ||
        !writer.append(",\"credential_key\":") ||
        !(choice.credential_key.empty() ? writer.append("null")
                                        : writer.quoted(choice.credential_key)) ||
        !writer.append(",\"fixed_refresh_ms\":") ||
        !(profile != nullptr && profile->fixed_refresh_interval
              ? writer.unsigned_value(profile->minimum_refresh_ms)
              : writer.append("null")) ||
        !writer.append("}")) {
      return false;
    }
    first = false;
  }
  return writer.append("]");
}

[[nodiscard]] bool coordinate(JsonWriter& writer, const std::int32_t value) noexcept {
  std::array<char, 24> encoded{};
  const std::int64_t wide = value;
  const std::uint64_t magnitude =
      wide < 0 ? static_cast<std::uint64_t>(-wide) : static_cast<std::uint64_t>(wide);
  const int size =
      std::snprintf(encoded.data(), encoded.size(), "%s%llu.%06llu", value < 0 ? "-" : "",
                    static_cast<unsigned long long>(magnitude / location::kCoordinateScale),
                    static_cast<unsigned long long>(magnitude % location::kCoordinateScale));
  return size > 0 && static_cast<std::size_t>(size) < encoded.size() &&
         writer.append({encoded.data(), static_cast<std::size_t>(size)});
}

[[nodiscard]] bool nullable_time(JsonWriter& writer, const bool present,
                                 const std::int64_t value) noexcept {
  return present && value >= 0 ? writer.signed_value(value) : writer.append("null");
}

[[nodiscard]] bool nullable_monotonic(JsonWriter& writer, const bool present,
                                      const core::MonotonicTimeMs value) noexcept {
  return present ? writer.unsigned_value(value) : writer.append("null");
}

[[nodiscard]] bool nullable_float(JsonWriter& writer, const bool present,
                                  const float value) noexcept {
  return present ? writer.float_value(value) : writer.append("null");
}

[[nodiscard]] bool nullable_unsigned(JsonWriter& writer, const bool present,
                                     const std::uint64_t value) noexcept {
  return present ? writer.unsigned_value(value) : writer.append("null");
}

bool append_attempt(JsonWriter& writer, const weather::StartupAttempt& attempt) noexcept {
  const auto& t = attempt.transfer;
  const auto optional = [&writer](auto value) {
    return nullable_unsigned(writer, value != std::numeric_limits<decltype(value)>::max(), value);
  };
  return writer.append("{\"status\":") && writer.quoted(weather::to_string(attempt.status)) &&
         writer.append(",\"http_status\":") && writer.unsigned_value(attempt.http_status) &&
         writer.append(",\"elapsed_ms\":") && optional(t.elapsed_ms) &&
         writer.append(",\"sent_ms\":") && optional(t.sent_ms) &&
         writer.append(",\"first_byte_ms\":") && optional(t.first_byte_ms) &&
         writer.append(",\"headers_complete_ms\":") && optional(t.headers_complete_ms) &&
         writer.append(",\"first_body_ms\":") && optional(t.first_body_ms) &&
         writer.append(",\"last_byte_ms\":") && optional(t.last_byte_ms) &&
         writer.append(",\"socket_bytes\":") && optional(t.socket_bytes) &&
         writer.append(",\"socket_last_byte_ms\":") && optional(t.socket_last_byte_ms) &&
         writer.append(",\"socket_bytes_since_http\":") &&
         writer.unsigned_value(t.socket_bytes_since_http) && writer.append(",\"socket_waits\":") &&
         writer.unsigned_value(t.socket_waits) && writer.append(",\"socket_want_bytes\":") &&
         writer.unsigned_value(t.socket_want_bytes) && writer.append(",\"max_poll_gap_ms\":") &&
         writer.unsigned_value(t.max_poll_gap_ms) && writer.append(",\"read_waits\":") &&
         writer.unsigned_value(t.read_waits) && writer.append(",\"received_bytes\":") &&
         writer.unsigned_value(t.received_bytes) && writer.append(",\"body_bytes\":") &&
         writer.unsigned_value(t.body_bytes) && writer.append(",\"content_length\":") &&
         optional(t.content_length) && writer.append(",\"complete\":") &&
         writer.append(t.complete ? "true" : "false") &&
         writer.append(",\"minimum_free_stack_bytes\":") && optional(t.minimum_free_stack_bytes) &&
         writer.append("}");
}

bool append_startup(JsonWriter& writer, const weather::StartupAttempts& attempts) noexcept {
  if (!writer.append(",\"startup_attempts\":[")) {
    return false;
  }
  for (std::size_t i = 0; i < attempts.size(); ++i) {
    if ((i != 0 && !writer.append(",")) || !append_attempt(writer, attempts[i])) {
      return false;
    }
  }
  return writer.append("]");
}

[[nodiscard]] bool append_fields(JsonWriter& writer, const weather::WeatherFields fields) noexcept {
  if (!writer.append("[")) {
    return false;
  }
  bool comma = false;
  for (unsigned index = 0U; index <= static_cast<unsigned>(weather::WeatherField::snow_probability);
       ++index) {
    const auto field = static_cast<weather::WeatherField>(index);
    if (weather::has_field(fields, field)) {
      if ((comma && !writer.append(",")) || !writer.quoted(weather::to_string(field))) {
        return false;
      }
      comma = true;
    }
  }
  return writer.append("]");
}

[[nodiscard]] bool append_provider(JsonWriter& writer,
                                   const weather::WeatherProfile* const profile) noexcept {
  if (profile == nullptr) {
    return writer.append("null");
  }
  return writer.append("{\"id\":") && writer.quoted(profile->id) &&
         writer.append(",\"access_profile\":") && writer.quoted(profile->access_profile) &&
         writer.append(",\"name\":") && writer.quoted(profile->name) &&
         writer.append(",\"attribution_url\":") && writer.quoted(profile->attribution_url) &&
         writer.append(",\"current_fields\":") && append_fields(writer, profile->current_fields) &&
         writer.append(",\"forecast_fields\":") &&
         append_fields(writer, profile->forecast_fields) &&
         writer.append(",\"forecast_resolution_seconds\":") &&
         writer.unsigned_value(profile->forecast_resolution_seconds) &&
         writer.append(",\"forecast_horizon_hours\":") &&
         writer.unsigned_value(profile->forecast_horizon_hours) &&
         writer.append(",\"maximum_requests\":") &&
         writer.unsigned_value(profile->maximum_requests) && writer.append(",\"requires_key\":") &&
         writer.append(profile->requires_key ? "true" : "false") &&
         writer.append(",\"minimum_refresh_ms\":") &&
         writer.unsigned_value(profile->minimum_refresh_ms) &&
         writer.append(",\"current_retention_ms\":") &&
         writer.unsigned_value(profile->current_retention_ms) &&
         writer.append(",\"forecast_retention_ms\":") &&
         writer.unsigned_value(profile->forecast_retention_ms) && writer.append("}");
}

[[nodiscard]] bool visible(const weather::WeatherFreshness freshness) noexcept {
  return freshness == weather::WeatherFreshness::fresh ||
         freshness == weather::WeatherFreshness::stale;
}

template <typename Record>
[[nodiscard]] bool append_record_metadata(JsonWriter& writer, const Record& record,
                                          const bool present) noexcept {
  using weather::WeatherField;
  return writer.append("\"utc_unix_seconds\":") &&
         nullable_time(writer, present && record.utc_unix_seconds > 0, record.utc_unix_seconds) &&
         writer.append(",\"origin\":") &&
         (present ? writer.quoted(weather::to_string(record.origin)) : writer.append("null")) &&
         writer.append(",\"resolution_seconds\":") &&
         nullable_unsigned(writer, present && record.resolution_seconds != 0U,
                           record.resolution_seconds) &&
         writer.append(",\"period\":") &&
         ((present && record.period.end_utc_seconds > record.period.start_utc_seconds)
              ? (writer.append("{\"start_utc_seconds\":") &&
                 writer.signed_value(record.period.start_utc_seconds) &&
                 writer.append(",\"end_utc_seconds\":") &&
                 writer.signed_value(record.period.end_utc_seconds) && writer.append("}"))
              : writer.append("null")) &&
         writer.append(",\"condition\":") &&
         (present && weather::has_field(record.fields, WeatherField::condition)
              ? writer.quoted(weather::to_string(record.condition))
              : writer.append("null"));
}

[[nodiscard]] bool append_current(JsonWriter& writer,
                                  const weather::WeatherSnapshot& snapshot) noexcept {
  using weather::WeatherField;
  const auto& current = snapshot.data.current;
  const bool present = visible(snapshot.current_freshness);
  const auto field = [&](const WeatherField value) {
    return present && weather::has_field(current.fields, value);
  };
  return writer.append("{\"freshness\":") &&
         writer.quoted(weather::to_string(snapshot.current_freshness)) &&
         writer.append(",\"expiry_ms\":") &&
         nullable_monotonic(writer, snapshot.current_expiry_ms != 0U, snapshot.current_expiry_ms) &&
         writer.append(",") && append_record_metadata(writer, current, present) &&
         writer.append(",\"air_temperature_c\":") &&
         nullable_float(writer, field(WeatherField::air_temperature), current.air_temperature_c) &&
         writer.append(",\"apparent_temperature_c\":") &&
         nullable_float(writer, field(WeatherField::apparent_temperature),
                        current.apparent_temperature_c) &&
         writer.append(",\"relative_humidity_percent\":") &&
         nullable_float(writer, field(WeatherField::relative_humidity),
                        current.relative_humidity_percent) &&
         writer.append(",\"dew_point_c\":") &&
         nullable_float(writer, field(WeatherField::dew_point), current.dew_point_c) &&
         writer.append(",\"precipitation_mm\":") &&
         nullable_float(writer, field(WeatherField::precipitation_amount),
                        current.precipitation_mm) &&
         writer.append(",\"wind_speed_kmh\":") &&
         nullable_float(writer, field(WeatherField::wind_speed), current.wind_speed_kmh) &&
         writer.append(",\"wind_direction_degrees\":") &&
         nullable_float(writer, field(WeatherField::wind_direction),
                        current.wind_direction_degrees) &&
         writer.append(",\"wind_gusts_kmh\":") &&
         nullable_float(writer, field(WeatherField::wind_gusts), current.wind_gusts_kmh) &&
         writer.append(",\"visibility_m\":") &&
         nullable_float(writer, field(WeatherField::visibility), current.visibility_m) &&
         writer.append("}");
}

[[nodiscard]] bool append_forecast_record(JsonWriter& writer,
                                          const weather::ForecastWeather& record) noexcept {
  using weather::WeatherField;
  const auto field = [&](const WeatherField value) {
    return weather::has_field(record.fields, value);
  };
  return writer.append("{") && append_record_metadata(writer, record, true) &&
         writer.append(",\"air_temperature_c\":") &&
         nullable_float(writer, field(WeatherField::air_temperature), record.air_temperature_c) &&
         writer.append(",\"precipitation_mm\":") &&
         nullable_float(writer, field(WeatherField::precipitation_amount),
                        record.precipitation_mm) &&
         writer.append(",\"any_probability_percent\":") &&
         nullable_unsigned(writer, field(WeatherField::any_probability),
                           record.any_probability_percent) &&
         writer.append(",\"rain_probability_percent\":") &&
         nullable_unsigned(writer, field(WeatherField::rain_probability),
                           record.rain_probability_percent) &&
         writer.append(",\"snow_probability_percent\":") &&
         nullable_unsigned(writer, field(WeatherField::snow_probability),
                           record.snow_probability_percent) &&
         writer.append("}");
}

[[nodiscard]] bool append_forecast(JsonWriter& writer,
                                   const weather::WeatherSnapshot& snapshot) noexcept {
  const auto start = snapshot.data.forecast_start_utc_seconds;
  if (!writer.append("{\"freshness\":") ||
      !writer.quoted(weather::to_string(snapshot.forecast_freshness)) ||
      !writer.append(",\"expiry_ms\":") ||
      !nullable_monotonic(writer, snapshot.forecast_expiry_ms != 0U, snapshot.forecast_expiry_ms) ||
      !writer.append(",\"window_start_utc_seconds\":") ||
      !nullable_time(writer, start > 0, start) || !writer.append(",\"window_end_utc_seconds\":") ||
      !nullable_time(writer, start > 0, start + weather::kForecastWindowSeconds) ||
      !writer.append(",\"records\":[")) {
    return false;
  }
  const std::size_t count =
      visible(snapshot.forecast_freshness) ? snapshot.data.forecast_count : 0U;
  if (count > snapshot.data.forecast.size()) {
    return false;
  }
  for (std::size_t index = 0U; index < count; ++index) {
    if ((index != 0U && !writer.append(",")) ||
        !append_forecast_record(writer, snapshot.data.forecast[index])) {
      return false;
    }
  }
  return writer.append("]}");
}

}  // namespace

WebStatusApiStatus stream_weather_json(const weather::WeatherSnapshot& snapshot,
                                       const JsonChunkSink sink,
                                       const bool include_startup) noexcept {
  JsonWriter writer{sink};
  const bool acquired = snapshot.acquired_utc_seconds > 0;
  const bool encoded =
      writer.append("{\"provider\":") && append_provider(writer, snapshot.profile) &&
      writer.append(",\"provider_id\":") &&
      writer.quoted(weather::to_string(snapshot.provider_id)) && writer.append(",\"providers\":") &&
      append_provider_choices(writer) && writer.append(",\"state\":") &&
      writer.quoted(weather::to_string(snapshot.state)) && writer.append(",\"location\":{") &&
      writer.append("\"latitude\":") &&
      (snapshot.location.configured ? coordinate(writer, snapshot.location.latitude_e6)
                                    : writer.append("null")) &&
      writer.append(",\"longitude\":") &&
      (snapshot.location.configured ? coordinate(writer, snapshot.location.longitude_e6)
                                    : writer.append("null")) &&
      writer.append(",\"time_zone\":") && writer.quoted(snapshot.time_zone.view()) &&
      writer.append("},\"refresh_interval\":") &&
      writer.quoted(weather::to_string(snapshot.refresh_interval)) &&
      writer.append(",\"effective_refresh_ms\":") &&
      writer.unsigned_value(snapshot.effective_refresh_ms) && writer.append(",\"revision\":") &&
      writer.unsigned_value(snapshot.revision) && writer.append(",\"captured_ms\":") &&
      writer.unsigned_value(snapshot.captured_ms) &&
      writer.append(",\"provider_issued_utc_seconds\":") &&
      nullable_time(writer, snapshot.data.provider_issued_utc_seconds > 0,
                    snapshot.data.provider_issued_utc_seconds) &&
      writer.append(",\"acquisition\":{\"utc_unix_seconds\":") &&
      nullable_time(writer, acquired, snapshot.acquired_utc_seconds) &&
      writer.append(",\"monotonic_ms\":") &&
      nullable_monotonic(writer, acquired, snapshot.acquired_ms) && writer.append(",\"age_ms\":") &&
      nullable_monotonic(writer, acquired, snapshot.age_ms) &&
      writer.append("},\"result\":{\"status\":") &&
      writer.quoted(weather::to_string(snapshot.last_result)) && writer.append(",\"detail\":") &&
      writer.unsigned_value(snapshot.last_detail) &&
      writer.append(",\"transport_error\":{\"tls_code\":") &&
      writer.signed_value(snapshot.transport_error.tls_code) &&
      writer.append(",\"certificate_flags\":") &&
      writer.unsigned_value(snapshot.transport_error.certificate_flags) &&
      writer.append(",\"socket_errno\":") &&
      writer.signed_value(snapshot.transport_error.socket_errno) &&
      writer.append("},\"http_status\":") && writer.unsigned_value(snapshot.last_http_status) &&
      writer.append(",\"retry_after_seconds\":") &&
      writer.unsigned_value(snapshot.retry_after_seconds) &&
      writer.append(",\"consecutive_failures\":") &&
      writer.unsigned_value(snapshot.consecutive_failures) &&
      writer.append(",\"next_action_ms\":") &&
      nullable_monotonic(
          writer, snapshot.next_action_ms != std::numeric_limits<core::MonotonicTimeMs>::max(),
          snapshot.next_action_ms) &&
      writer.append("},\"current\":") && append_current(writer, snapshot) &&
      writer.append(",\"forecast\":") && append_forecast(writer, snapshot) &&
      (!include_startup || append_startup(writer, snapshot.startup_attempts)) &&
      writer.append("}") && writer.finish();
  return encoded ? WebStatusApiStatus::ok : WebStatusApiStatus::write_failed;
}

}  // namespace enenra::web
