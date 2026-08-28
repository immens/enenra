#include "enenra/web/weather_api.h"

#include <array>
#include <cstdio>
#include <limits>

#include "enenra/json/json.h"

namespace enenra::web {
namespace {

using JsonWriter = json::Writer;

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

[[nodiscard]] bool append_current(JsonWriter& writer,
                                  const weather::WeatherSnapshot& snapshot) noexcept {
  const bool visible = snapshot.current_freshness == weather::WeatherFreshness::fresh ||
                       snapshot.current_freshness == weather::WeatherFreshness::stale;
  const weather::CurrentWeather& current = snapshot.data.current;
  return writer.append("{\"freshness\":") &&
         writer.quoted(weather::to_string(snapshot.current_freshness)) &&
         writer.append(",\"utc_unix_seconds\":") &&
         nullable_time(writer, visible, current.utc_unix_seconds) &&
         writer.append(",\"air_temperature_c\":") &&
         nullable_float(writer, visible, current.air_temperature_c) &&
         writer.append(",\"apparent_temperature_c\":") &&
         nullable_float(writer, visible, current.apparent_temperature_c) &&
         writer.append(",\"relative_humidity_percent\":") &&
         nullable_float(writer, visible, current.relative_humidity_percent) &&
         writer.append(",\"dew_point_c\":") &&
         nullable_float(writer, visible, current.dew_point_c) &&
         writer.append(",\"precipitation_mm\":") &&
         nullable_float(writer, visible, current.precipitation_mm) &&
         writer.append(",\"wind_speed_kmh\":") &&
         nullable_float(writer, visible, current.wind_speed_kmh) &&
         writer.append(",\"wind_direction_degrees\":") &&
         nullable_float(writer, visible, current.wind_direction_degrees) &&
         writer.append(",\"wind_gusts_kmh\":") &&
         nullable_float(writer, visible, current.wind_gusts_kmh) &&
         writer.append(",\"visibility_m\":") &&
         nullable_float(writer, visible, current.visibility_m) &&
         writer.append(",\"weather_code\":") &&
         nullable_unsigned(writer, visible, current.weather_code) && writer.append("}");
}

[[nodiscard]] bool append_hourly(JsonWriter& writer,
                                 const weather::WeatherSnapshot& snapshot) noexcept {
  const bool visible = snapshot.forecast_freshness == weather::WeatherFreshness::fresh ||
                       snapshot.forecast_freshness == weather::WeatherFreshness::stale;
  if (!writer.append("[")) {
    return false;
  }
  const std::size_t count = visible ? snapshot.data.hourly_count : 0U;
  for (std::size_t index = 0U; index < count; ++index) {
    const weather::HourlyWeather& hour = snapshot.data.hourly[index];
    if ((index != 0U && !writer.append(",")) || !writer.append("{\"utc_unix_seconds\":") ||
        !writer.signed_value(hour.utc_unix_seconds) || !writer.append(",\"air_temperature_c\":") ||
        !writer.float_value(hour.air_temperature_c) ||
        !writer.append(",\"precipitation_probability_percent\":") ||
        !writer.unsigned_value(hour.precipitation_probability_percent) ||
        !writer.append(",\"precipitation_mm\":") || !writer.float_value(hour.precipitation_mm) ||
        !writer.append(",\"weather_code\":") || !writer.unsigned_value(hour.weather_code) ||
        !writer.append("}")) {
      return false;
    }
  }
  return writer.append("]");
}

}  // namespace

WebStatusApiStatus stream_weather_json(const weather::WeatherSnapshot& snapshot,
                                       const JsonChunkSink sink) noexcept {
  JsonWriter writer{sink};
  const bool acquired = snapshot.acquired_utc_seconds > 0;
  const bool encoded =
      writer.append("{\"provider\":{\"id\":") && writer.quoted(weather::kProviderId) &&
      writer.append(",\"name\":") && writer.quoted(weather::kProviderName) &&
      writer.append(",\"attribution_url\":") && writer.quoted(weather::kProviderAttributionUrl) &&
      writer.append("},\"state\":") && writer.quoted(weather::to_string(snapshot.state)) &&
      writer.append(",\"location\":{") && writer.append("\"label\":") &&
      writer.quoted(snapshot.location_label.view()) && writer.append(",\"latitude\":") &&
      coordinate(writer, snapshot.latitude_e6) && writer.append(",\"longitude\":") &&
      coordinate(writer, snapshot.longitude_e6) && writer.append(",\"time_zone\":") &&
      writer.quoted(snapshot.time_zone.view()) && writer.append("},\"refresh_interval\":") &&
      writer.quoted(weather::to_string(snapshot.refresh_interval)) &&
      writer.append(",\"revision\":") && writer.unsigned_value(snapshot.revision) &&
      writer.append(",\"captured_ms\":") && writer.unsigned_value(snapshot.captured_ms) &&
      writer.append(",\"acquisition\":{\"utc_unix_seconds\":") &&
      nullable_time(writer, acquired, snapshot.acquired_utc_seconds) &&
      writer.append(",\"monotonic_ms\":") &&
      nullable_monotonic(writer, acquired, snapshot.acquired_ms) && writer.append(",\"age_ms\":") &&
      nullable_monotonic(writer, acquired, snapshot.age_ms) &&
      writer.append("},\"result\":{\"status\":") &&
      writer.quoted(weather::to_string(snapshot.last_result)) && writer.append(",\"detail\":") &&
      writer.unsigned_value(snapshot.last_detail) && writer.append(",\"http_status\":") &&
      writer.unsigned_value(snapshot.last_http_status) &&
      writer.append(",\"retry_after_seconds\":") &&
      writer.unsigned_value(snapshot.retry_after_seconds) &&
      writer.append(",\"consecutive_failures\":") &&
      writer.unsigned_value(snapshot.consecutive_failures) &&
      writer.append(",\"next_action_ms\":") &&
      nullable_monotonic(
          writer, snapshot.next_action_ms != std::numeric_limits<core::MonotonicTimeMs>::max(),
          snapshot.next_action_ms) &&
      writer.append("},\"current\":") && append_current(writer, snapshot) &&
      writer.append(",\"forecast\":{\"freshness\":") &&
      writer.quoted(weather::to_string(snapshot.forecast_freshness)) &&
      writer.append(",\"hourly\":") && append_hourly(writer, snapshot) && writer.append("}}") &&
      writer.finish();
  return encoded ? WebStatusApiStatus::ok : WebStatusApiStatus::write_failed;
}

}  // namespace enenra::web
