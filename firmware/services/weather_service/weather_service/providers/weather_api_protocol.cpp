#include <algorithm>
#include <array>
#include <cstdio>
#include <ctime>
#include <limits>

#include "forecast_json.h"
#include "protocols.h"

namespace enenra::weather {
namespace {

using forecast_json::coordinate;
using forecast_json::parse_object;
using forecast_json::read_array;
using forecast_json::read_float;
using forecast_json::read_utc;
using forecast_json::valid_reference;

constexpr char kHost[]{"api.weatherapi.com"};
constexpr core::MonotonicTimeMs kHourMs{3'600'000U};
constexpr WeatherProfile kWeatherApiProfile{
    .id = "weatherapi",
    .access_profile = "free",
    .name = "WeatherAPI.com",
    .attribution_url = "https://www.weatherapi.com/",
    .minimum_refresh_ms = kHourMs / 4U,
    .current_retention_ms = kHourMs,
    .forecast_retention_ms = 24U * kHourMs,
    .forecast_resolution_seconds = kWeatherHourSeconds,
    .forecast_horizon_hours = kForecastHourCount,
    .maximum_requests = 1U,
    .current_fields =
        field_bit(WeatherField::condition) | field_bit(WeatherField::air_temperature) |
        field_bit(WeatherField::apparent_temperature) | field_bit(WeatherField::relative_humidity) |
        field_bit(WeatherField::dew_point) | field_bit(WeatherField::wind_speed) |
        field_bit(WeatherField::wind_direction) | field_bit(WeatherField::wind_gusts) |
        field_bit(WeatherField::visibility),
    .forecast_fields =
        field_bit(WeatherField::condition) | field_bit(WeatherField::air_temperature) |
        field_bit(WeatherField::precipitation_amount) | field_bit(WeatherField::rain_probability) |
        field_bit(WeatherField::snow_probability),
    .requires_key = true,
};

[[nodiscard]] ForecastCodecStatus build_weather_api_url(const ForecastQuery& query,
                                                        ForecastUrl& output) noexcept {
  output.size = 0U;
  if (!forecast_json::valid_query(query)) {
    return ForecastCodecStatus::invalid_request;
  }
  const auto latitude = coordinate(query.latitude_e6);
  const auto longitude = coordinate(query.longitude_e6);
  const int size = std::snprintf(
      output.bytes.data(), output.bytes.size(),
      "https://%s/v1/forecast.json?q=%s%lu.%06lu,%s%lu.%06lu&days=2&aqi=no&alerts=no&pollen=no"
      "&current_fields=last_updated_epoch,temp_c,feelslike_c,humidity,dewpoint_c,wind_kph,wind_"
      "degree,gust_kph,vis_km,condition"
      "&hour_fields=time_epoch,temp_c,condition,precip_mm,chance_of_rain,chance_of_snow&day_fields="
      "maxtemp_c",
      kHost, latitude.sign, latitude.whole, latitude.fractional, longitude.sign, longitude.whole,
      longitude.fractional);
  if (size <= 0 || static_cast<std::size_t>(size) >= output.bytes.size()) {
    return ForecastCodecStatus::capacity_exceeded;
  }
  output.size = static_cast<std::uint16_t>(size);
  return ForecastCodecStatus::ok;
}

[[nodiscard]] WeatherCondition condition_for(const std::uint64_t code) noexcept {
  switch (code) {
    case 1000:
      return WeatherCondition::clear;
    case 1003:
      return WeatherCondition::partly_cloudy;
    case 1006:
      return WeatherCondition::cloudy;
    case 1009:
      return WeatherCondition::overcast;
    case 1012:
      return WeatherCondition::haze;
    case 1015:
    case 1018:
    case 1021:
    case 1045:
    case 1048:
      return WeatherCondition::dust;
    case 1024:
    case 1027:
      return WeatherCondition::sandstorm;
    case 1033:
    case 1036:
      return WeatherCondition::smoke;
    case 1039:
    case 1042:
      return WeatherCondition::smog;
    case 1030:
    case 1135:
    case 1147:
      return WeatherCondition::fog;
    case 1150:
    case 1153:
      return WeatherCondition::drizzle;
    case 1072:
    case 1168:
    case 1171:
    case 1198:
    case 1201:
      return WeatherCondition::freezing_rain;
    case 1063:
    case 1180:
    case 1183:
    case 1186:
    case 1189:
    case 1192:
    case 1195:
      return WeatherCondition::rain;
    case 1240:
    case 1243:
    case 1246:
      return WeatherCondition::showers;
    case 1066:
    case 1114:
    case 1117:
    case 1210:
    case 1213:
    case 1216:
    case 1219:
    case 1222:
    case 1225:
      return WeatherCondition::snow;
    case 1255:
    case 1258:
      return WeatherCondition::snow_showers;
    case 1069:
    case 1204:
    case 1207:
    case 1237:
    case 1249:
    case 1252:
    case 1261:
    case 1264:
      return WeatherCondition::sleet;
    case 1087:
    case 1273:
    case 1276:
    case 1279:
    case 1282:
      return WeatherCondition::thunderstorm;
    default:
      return WeatherCondition::unknown;
  }
}

[[nodiscard]] bool read_condition(json::Reader& reader, WeatherCondition& condition,
                                  WeatherFields& fields) noexcept {
  return parse_object(reader, [&](const std::string_view key) {
    if (key != "code") {
      return reader.skip_value();
    }
    std::uint64_t code{};
    if (!reader.unsigned_value(code)) {
      return reader.skip_value();
    }
    condition = condition_for(code);
    fields |= field_bit(WeatherField::condition);
    return true;
  });
}

struct CurrentField {
  std::string_view key;
  WeatherField field;
  float CurrentWeather::* value;
  forecast_json::NumericRange range;
};

constexpr std::array kCurrentFields{
    CurrentField{
        "temp_c", WeatherField::air_temperature, &CurrentWeather::air_temperature_c, {-150, 100}},
    CurrentField{"feelslike_c",
                 WeatherField::apparent_temperature,
                 &CurrentWeather::apparent_temperature_c,
                 {-150, 100}},
    CurrentField{"humidity",
                 WeatherField::relative_humidity,
                 &CurrentWeather::relative_humidity_percent,
                 {0, 100}},
    CurrentField{"dewpoint_c", WeatherField::dew_point, &CurrentWeather::dew_point_c, {-150, 100}},
    CurrentField{"wind_kph", WeatherField::wind_speed, &CurrentWeather::wind_speed_kmh, {0, 500}},
    CurrentField{"wind_degree",
                 WeatherField::wind_direction,
                 &CurrentWeather::wind_direction_degrees,
                 {0, 360}},
    CurrentField{"gust_kph", WeatherField::wind_gusts, &CurrentWeather::wind_gusts_kmh, {0, 500}},
    CurrentField{"vis_km", WeatherField::visibility, &CurrentWeather::visibility_m, {0, 200}},
};

[[nodiscard]] bool read_current(json::Reader& reader, CurrentWeather& output) noexcept {
  output = {};
  const bool parsed = parse_object(reader, [&](const std::string_view key) {
    if (key == "last_updated_epoch") {
      return read_utc(reader, output.utc_unix_seconds);
    }
    if (key == "condition") {
      return read_condition(reader, output.condition, output.fields);
    }
    for (const auto& field : kCurrentFields) {
      if (field.key == key) {
        return read_float(reader, field.range, output.*field.value, field.field, output.fields);
      }
    }
    return reader.skip_value();
  });
  output.visibility_m *= 1'000.0F;
  if (output.utc_unix_seconds == 0) {
    output = {};
  }
  return parsed;
}

[[nodiscard]] bool read_probability(json::Reader& reader, std::uint8_t& output,
                                    const WeatherField field, WeatherFields& fields) noexcept {
  std::uint64_t value{};
  if (!reader.unsigned_value(value)) {
    return reader.skip_value();
  }
  if (value <= 100U) {
    output = static_cast<std::uint8_t>(value);
    fields |= field_bit(field);
  }
  return true;
}

[[nodiscard]] bool read_hour_field(json::Reader& reader, const std::string_view key,
                                   ForecastWeather& record) noexcept {
  if (key == "time_epoch") {
    return read_utc(reader, record.utc_unix_seconds);
  }
  if (key == "condition") {
    return read_condition(reader, record.condition, record.fields);
  }
  if (key == "temp_c") {
    return read_float(reader, {-150, 100}, record.air_temperature_c, WeatherField::air_temperature,
                      record.fields);
  }
  if (key == "precip_mm") {
    return read_float(reader, {0, 1'000}, record.precipitation_mm,
                      WeatherField::precipitation_amount, record.fields);
  }
  if (key == "chance_of_rain") {
    return read_probability(reader, record.rain_probability_percent, WeatherField::rain_probability,
                            record.fields);
  }
  if (key == "chance_of_snow") {
    return read_probability(reader, record.snow_probability_percent, WeatherField::snow_probability,
                            record.fields);
  }
  return reader.skip_value();
}

[[nodiscard]] bool read_hour(json::Reader& reader, WeatherData& output) noexcept {
  ForecastWeather record{};
  if (!parse_object(reader, [&](const std::string_view key) {
        return read_hour_field(reader, key, record);
      })) {
    return false;
  }

  record.period = {record.utc_unix_seconds, record.utc_unix_seconds + kWeatherHourSeconds};
  forecast_json::store_hour(output, record);
  return true;
}

[[nodiscard]] bool read_day(json::Reader& reader, WeatherData& output) noexcept {
  return parse_object(reader, [&](const std::string_view key) {
    return key == "hour" ? read_array(reader, [&] { return read_hour(reader, output); })
                         : reader.skip_value();
  });
}

[[nodiscard]] bool read_forecast(json::Reader& reader, WeatherData& output) noexcept {
  return parse_object(reader, [&](const std::string_view key) {
    return key == "forecastday" ? read_array(reader, [&] { return read_day(reader, output); })
                                : reader.skip_value();
  });
}

[[nodiscard]] bool read_error(json::Reader& reader, std::uint64_t& code) noexcept {
  return parse_object(reader, [&](const std::string_view key) {
    return key == "code" ? reader.unsigned_value(code) || reader.skip_value() : reader.skip_value();
  });
}

[[nodiscard]] ForecastCodecStatus decode_weather_api(const std::span<std::uint8_t> payload,
                                                     const ForecastQuery& query,
                                                     WeatherData& output) noexcept {
  if (!valid_reference(query)) {
    return ForecastCodecStatus::invalid_request;
  }
  if (payload.size() > kMaximumForecastPayloadBytes) {
    return ForecastCodecStatus::capacity_exceeded;
  }

  json::Reader reader{payload};
  output = {};
  output.forecast_start_utc_seconds = forecast_start(query.reference_utc_seconds);
  std::uint64_t error_code{};
  const bool parsed = reader.next_is('{') && parse_object(reader, [&](const std::string_view key) {
                        if (key == "current") {
                          return read_current(reader, output.current);
                        }
                        if (key == "forecast") {
                          return read_forecast(reader, output);
                        }
                        if (key == "error") {
                          return read_error(reader, error_code);
                        }
                        return reader.skip_value();
                      });
  if (!parsed || !reader.complete()) {
    return ForecastCodecStatus::malformed_json;
  }
  if (error_code != 0U) {
    return ForecastCodecStatus::provider_error;
  }

  forecast_json::compact_hours(output);
  return has_usable_weather(output) ? ForecastCodecStatus::ok : ForecastCodecStatus::missing_field;
}

[[nodiscard]] std::uint32_t seconds_until_quota_reset(const std::int64_t utc) noexcept {
  if (utc < 0 || utc > std::numeric_limits<std::time_t>::max()) {
    return 0U;
  }
  const auto stamp = static_cast<std::time_t>(utc);
  std::tm calendar{};
  if (gmtime_r(&stamp, &calendar) == nullptr || calendar.tm_mon < 0 || calendar.tm_mon >= 12) {
    return 0U;
  }
  const int year = calendar.tm_year + 1'900;
  const bool leap = year % 4 == 0 && (year % 100 != 0 || year % 400 == 0);
  constexpr std::array days{31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
  const int month_days =
      days[static_cast<std::size_t>(calendar.tm_mon)] + (calendar.tm_mon == 1 && leap ? 1 : 0);
  constexpr std::uint32_t kDaySeconds{86'400U};
  const auto remaining_days = static_cast<std::uint32_t>(month_days + 1 - calendar.tm_mday);
  const auto seconds_today = static_cast<std::uint32_t>(utc % kDaySeconds);
  return (remaining_days * kDaySeconds) - seconds_today;
}

void classify_weather_api_error(const std::span<std::uint8_t> payload, const ForecastQuery& query,
                                ProviderResult& result) noexcept {
  json::Reader reader{payload};
  std::uint64_t code{};
  if (!parse_object(reader,
                    [&](const std::string_view key) {
                      return key == "error" ? read_error(reader, code) : reader.skip_value();
                    }) ||
      !reader.complete() || code == 0U || code > 9'999U) {
    return;
  }

  result.detail = static_cast<std::uint32_t>(code);
  switch (code) {
    case 1'002U:
    case 2'006U:
    case 2'008U:
      result.status = ProviderResultStatus::authentication_failed;
      break;
    case 2'007U:
      result.status = ProviderResultStatus::quota_exhausted;
      result.retry_after_seconds = std::max(result.retry_after_seconds,
                                            seconds_until_quota_reset(query.reference_utc_seconds));
      break;
    case 2'009U:
      result.status = ProviderResultStatus::unsupported_profile;
      break;
    case 1'006U:
      result.status = ProviderResultStatus::location_unavailable;
      break;
    default:
      break;
  }
}

class WeatherApiProtocol final : public IForecastProtocol {
 public:
  [[nodiscard]] const WeatherProfile& profile() const noexcept override {
    return kWeatherApiProfile;
  }
  [[nodiscard]] std::string_view host() const noexcept override { return kHost; }
  [[nodiscard]] std::size_t payload_capacity() const noexcept override {
    return kMaximumForecastPayloadBytes;
  }
  [[nodiscard]] ForecastAuthentication authentication() const noexcept override {
    return {ForecastKeyLocation::query, "key"};
  }

  [[nodiscard]] ForecastCodecStatus build_url(const ForecastQuery& query,
                                              ForecastUrl& output) const noexcept override {
    return build_weather_api_url(query, output);
  }
  [[nodiscard]] ForecastCodecStatus decode(const std::span<std::uint8_t> payload,
                                           const ForecastQuery& query,
                                           WeatherData& output) const noexcept override {
    return decode_weather_api(payload, query, output);
  }
  void classify_http_error(const std::span<std::uint8_t> payload, const ForecastQuery& query,
                           ProviderResult& result) const noexcept override {
    classify_weather_api_error(payload, query, result);
  }
};

constinit const WeatherApiProtocol kWeatherApiProtocol{};

}  // namespace

const IForecastProtocol& providers::weather_api_protocol() noexcept { return kWeatherApiProtocol; }

}  // namespace enenra::weather
