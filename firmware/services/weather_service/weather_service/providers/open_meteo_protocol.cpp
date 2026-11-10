#include <algorithm>
#include <array>
#include <cstdio>
#include <ctime>
#include <limits>
#include <span>
#include <string_view>

#include "forecast_json.h"
#include "protocols.h"

namespace enenra::weather {
namespace {

constexpr WeatherProfile kOpenMeteoProfile{
    .id = "open_meteo",
    .access_profile = "free_noncommercial",
    .name = "Open-Meteo.com",
    .attribution_url = "https://open-meteo.com/",
    .minimum_refresh_ms = core::MonotonicTimeMs{15U} * 60U * 1'000U,
    .forecast_resolution_seconds = kWeatherHourSeconds,
    .forecast_horizon_hours = kForecastHourCount,
    .maximum_requests = 1U,
    .current_fields =
        field_bit(WeatherField::condition) | field_bit(WeatherField::air_temperature) |
        field_bit(WeatherField::apparent_temperature) | field_bit(WeatherField::relative_humidity) |
        field_bit(WeatherField::dew_point) | field_bit(WeatherField::precipitation_amount) |
        field_bit(WeatherField::wind_speed) | field_bit(WeatherField::wind_direction) |
        field_bit(WeatherField::wind_gusts) | field_bit(WeatherField::visibility),
    .forecast_fields =
        field_bit(WeatherField::condition) | field_bit(WeatherField::air_temperature) |
        field_bit(WeatherField::precipitation_amount) | field_bit(WeatherField::any_probability),
};

[[nodiscard]] bool format_utc_hour(const std::int64_t seconds,
                                   std::array<char, 17>& output) noexcept {
  if (seconds < 0 || seconds > std::numeric_limits<std::time_t>::max()) {
    return false;
  }
  const auto timestamp = static_cast<std::time_t>(seconds);
  std::tm calendar{};
  return gmtime_r(&timestamp, &calendar) != nullptr &&
         std::strftime(output.data(), output.size(), "%Y-%m-%dT%H:%M", &calendar) == 16U;
}

using forecast_json::parse_object;
using forecast_json::read_float;
using forecast_json::read_utc;
using forecast_json::valid_reference;

[[nodiscard]] WeatherCondition condition_for(const std::uint64_t code) noexcept {
  switch (code) {
    case 0U:
    case 1U:
      return WeatherCondition::clear;
    case 2U:
      return WeatherCondition::partly_cloudy;
    case 3U:
      return WeatherCondition::overcast;
    case 45U:
    case 48U:
      return WeatherCondition::fog;
    case 51U:
    case 53U:
    case 55U:
      return WeatherCondition::drizzle;
    case 56U:
    case 57U:
    case 66U:
    case 67U:
      return WeatherCondition::freezing_rain;
    case 61U:
    case 63U:
    case 65U:
      return WeatherCondition::rain;
    case 71U:
    case 73U:
    case 75U:
    case 77U:
      return WeatherCondition::snow;
    case 80U:
    case 81U:
    case 82U:
      return WeatherCondition::showers;
    case 85U:
    case 86U:
      return WeatherCondition::snow_showers;
    case 95U:
    case 96U:
    case 97U:
    case 99U:
      return WeatherCondition::thunderstorm;
    default:
      return WeatherCondition::unknown;
  }
}

[[nodiscard]] bool read_condition(json::Reader& reader, WeatherCondition& condition,
                                  WeatherFields& fields) noexcept {
  std::uint64_t code{};
  if (!reader.unsigned_value(code)) {
    return reader.skip_value();
  }
  condition = condition_for(code);
  fields |= field_bit(WeatherField::condition);
  return true;
}

struct CurrentField {
  std::string_view key;
  WeatherField field;
  float CurrentWeather::* value;
  double minimum;
  double maximum;
};

constexpr std::array kCurrentFields{
    CurrentField{"temperature_2m", WeatherField::air_temperature,
                 &CurrentWeather::air_temperature_c, -150, 100},
    CurrentField{"apparent_temperature", WeatherField::apparent_temperature,
                 &CurrentWeather::apparent_temperature_c, -150, 100},
    CurrentField{"relative_humidity_2m", WeatherField::relative_humidity,
                 &CurrentWeather::relative_humidity_percent, 0, 100},
    CurrentField{"dew_point_2m", WeatherField::dew_point, &CurrentWeather::dew_point_c, -150, 100},
    CurrentField{"precipitation", WeatherField::precipitation_amount,
                 &CurrentWeather::precipitation_mm, 0, 1'000},
    CurrentField{"wind_speed_10m", WeatherField::wind_speed, &CurrentWeather::wind_speed_kmh, 0,
                 500},
    CurrentField{"wind_direction_10m", WeatherField::wind_direction,
                 &CurrentWeather::wind_direction_degrees, 0, 360},
    CurrentField{"wind_gusts_10m", WeatherField::wind_gusts, &CurrentWeather::wind_gusts_kmh, 0,
                 500},
    CurrentField{"visibility", WeatherField::visibility, &CurrentWeather::visibility_m, 0,
                 1'000'000},
};
constexpr WeatherFields kSeenTime = 0x8000U;
constexpr WeatherFields kSeenInterval = 0x4000U;

[[nodiscard]] bool mark_once(WeatherFields& seen, const WeatherFields bit) noexcept {
  if ((seen & bit) != 0U) {
    return false;
  }
  seen |= bit;
  return true;
}

[[nodiscard]] bool read_interval(json::Reader& reader, std::uint32_t& seconds) noexcept {
  std::uint64_t value{};
  if (!reader.unsigned_value(value)) {
    return reader.skip_value();
  }
  if (value > 0U && value <= kWeatherHourSeconds) {
    seconds = static_cast<std::uint32_t>(value);
  }
  return true;
}

[[nodiscard]] bool parse_current(json::Reader& reader, CurrentWeather& output) noexcept {
  WeatherFields seen{};
  const bool valid = parse_object(reader, [&](const std::string_view key) {
    if (key == "time") {
      return mark_once(seen, kSeenTime) && read_utc(reader, output.utc_unix_seconds);
    }
    if (key == "interval") {
      return mark_once(seen, kSeenInterval) && read_interval(reader, output.resolution_seconds);
    }
    if (key == "weather_code") {
      return mark_once(seen, field_bit(WeatherField::condition)) &&
             read_condition(reader, output.condition, output.fields);
    }
    const auto* const entry = std::ranges::find(kCurrentFields, key, &CurrentField::key);
    return entry == kCurrentFields.end()
               ? reader.skip_value()
               : mark_once(seen, field_bit(entry->field)) &&
                     read_float(reader, {entry->minimum, entry->maximum}, output.*(entry->value),
                                entry->field, output.fields);
  });
  if (output.utc_unix_seconds == 0 || output.fields == 0U) {
    output = {};
    return valid;
  }
  output.origin = WeatherOrigin::model;
  if (output.resolution_seconds != 0U && output.utc_unix_seconds > output.resolution_seconds) {
    output.period = {output.utc_unix_seconds - output.resolution_seconds, output.utc_unix_seconds};
  } else {
    output.fields &= static_cast<WeatherFields>(
        ~(field_bit(WeatherField::precipitation_amount) | field_bit(WeatherField::wind_gusts)));
  }
  if (output.fields == 0U) {
    output = {};
  }
  return valid;
}

enum class ForecastColumn : std::uint8_t { time, temperature, probability, amount, condition };

constexpr std::array<std::string_view, 5> kForecastColumns{
    "time", "temperature_2m", "precipitation_probability", "precipitation", "weather_code",
};
constexpr std::array<WeatherFields, kForecastColumns.size()> kForecastColumnFields{
    kSeenTime,
    field_bit(WeatherField::air_temperature),
    field_bit(WeatherField::any_probability),
    field_bit(WeatherField::precipitation_amount),
    field_bit(WeatherField::condition),
};

[[nodiscard]] bool read_probability(json::Reader& reader, ForecastWeather& output) noexcept {
  std::uint64_t value{};
  if (!reader.unsigned_value(value)) {
    return reader.skip_value();
  }
  if (value <= 100U) {
    output.any_probability_percent = static_cast<std::uint8_t>(value);
    output.fields |= field_bit(WeatherField::any_probability);
  }
  return true;
}

[[nodiscard]] bool read_forecast_field(json::Reader& reader, const ForecastColumn column,
                                       ForecastWeather& output) noexcept {
  switch (column) {
    case ForecastColumn::time:
      return read_utc(reader, output.utc_unix_seconds);
    case ForecastColumn::temperature:
      return read_float(reader, {-150, 100}, output.air_temperature_c,
                        WeatherField::air_temperature, output.fields);
    case ForecastColumn::probability:
      return read_probability(reader, output);
    case ForecastColumn::amount:
      return read_float(reader, {0, 1'000}, output.precipitation_mm,
                        WeatherField::precipitation_amount, output.fields);
    case ForecastColumn::condition:
      return read_condition(reader, output.condition, output.fields);
  }
  return false;
}

[[nodiscard]] bool parse_column(json::Reader& reader, const ForecastColumn column,
                                std::array<ForecastWeather, kForecastHourCount>& records,
                                std::size_t& count) noexcept {
  if (!reader.consume('[')) {
    return reader.skip_value();
  }
  if (reader.consume(']')) {
    return true;
  }
  do {
    if (count >= records.size() || !read_forecast_field(reader, column, records[count])) {
      return false;
    }
    ++count;
    if (reader.consume(']')) {
      return true;
    }
  } while (reader.consume(','));
  return false;
}

[[nodiscard]] bool parse_hourly(json::Reader& reader, WeatherData& output) noexcept {
  std::array<std::size_t, kForecastColumns.size()> counts{};
  WeatherFields seen{};
  if (!parse_object(reader, [&](const std::string_view key) {
        const auto* const entry = std::ranges::find(kForecastColumns, key);
        if (entry == kForecastColumns.end()) {
          return reader.skip_value();
        }
        const auto column = static_cast<std::size_t>(entry - kForecastColumns.begin());
        return mark_once(seen, kForecastColumnFields[column]) &&
               parse_column(reader, static_cast<ForecastColumn>(column), output.forecast,
                            counts[column]);
      })) {
    return false;
  }

  WeatherFields aligned{};
  for (std::size_t column = 1U; column < counts.size(); ++column) {
    if (counts[column] == counts[0]) {
      aligned |= kForecastColumnFields[column];
    }
  }
  const auto first = output.forecast_start_utc_seconds;
  for (std::size_t index = 0U; index < counts[0]; ++index) {
    ForecastWeather record = output.forecast[index];
    const auto offset = record.utc_unix_seconds - first;
    record.fields &= aligned;
    if (record.fields == 0U || offset < 0 || offset >= kForecastWindowSeconds ||
        offset % kWeatherHourSeconds != 0 ||
        (output.forecast_count != 0U &&
         record.utc_unix_seconds <= output.forecast[output.forecast_count - 1U].utc_unix_seconds)) {
      continue;
    }
    record.origin = WeatherOrigin::model;
    record.resolution_seconds = kWeatherHourSeconds;
    record.period = {record.utc_unix_seconds - kWeatherHourSeconds, record.utc_unix_seconds};
    output.forecast[output.forecast_count++] = record;
  }
  std::fill(output.forecast.begin() + output.forecast_count, output.forecast.end(),
            ForecastWeather{});
  return true;
}

[[nodiscard]] ForecastCodecStatus build_open_meteo_url(const ForecastQuery& request,
                                                       ForecastUrl& output) noexcept {
  if (request.latitude_e6 < -90 * location::kCoordinateScale ||
      request.latitude_e6 > 90 * location::kCoordinateScale ||
      request.longitude_e6 < -180 * location::kCoordinateScale ||
      request.longitude_e6 > 180 * location::kCoordinateScale || !valid_reference(request)) {
    return ForecastCodecStatus::invalid_request;
  }
  output = {};
  const std::int64_t first_hour = forecast_start(request.reference_utc_seconds);
  std::array<char, 17> start_hour{};
  std::array<char, 17> end_hour{};
  if (!format_utc_hour(first_hour, start_hour) ||
      !format_utc_hour(first_hour + kForecastWindowSeconds - kWeatherHourSeconds, end_hour)) {
    return ForecastCodecStatus::invalid_request;
  }
  constexpr char format[] =
      "https://api.open-meteo.com/v1/forecast?latitude=%s%lld.%06lld&longitude=%s%lld.%06lld"
      "&current=temperature_2m,relative_humidity_2m,dew_point_2m,apparent_temperature,"
      "precipitation,weather_"
      "code,wind_speed_10m,wind_direction_10m,wind_gusts_10m,visibility"
      "&hourly=temperature_2m,precipitation_probability,precipitation,weather_code"
      "&temperature_unit=celsius"
      "&wind_speed_unit=kmh&precipitation_unit=mm&timeformat=unixtime"
      "&start_hour=%s&end_hour=%s";
  const auto absolute = [](const std::int32_t value) {
    return value < 0 ? -static_cast<std::int64_t>(value) : static_cast<std::int64_t>(value);
  };
  const std::int64_t latitude = absolute(request.latitude_e6);
  const std::int64_t longitude = absolute(request.longitude_e6);
  const int written = std::snprintf(output.bytes.data(), output.bytes.size(), format,
                                    request.latitude_e6 < 0 ? "-" : "",
                                    static_cast<long long>(latitude / location::kCoordinateScale),
                                    static_cast<long long>(latitude % location::kCoordinateScale),
                                    request.longitude_e6 < 0 ? "-" : "",
                                    static_cast<long long>(longitude / location::kCoordinateScale),
                                    static_cast<long long>(longitude % location::kCoordinateScale),
                                    start_hour.data(), end_hour.data());
  if (written <= 0 || static_cast<std::size_t>(written) >= output.bytes.size()) {
    return ForecastCodecStatus::capacity_exceeded;
  }
  output.size = static_cast<std::uint16_t>(written);
  return ForecastCodecStatus::ok;
}

[[nodiscard]] ForecastCodecStatus decode_open_meteo(const std::span<std::uint8_t> payload,
                                                    const ForecastQuery& request,
                                                    WeatherData& output) noexcept {
  output = {};
  if (!valid_reference(request)) {
    return ForecastCodecStatus::invalid_request;
  }
  if (payload.size() > kCompactForecastPayloadBytes) {
    return ForecastCodecStatus::capacity_exceeded;
  }
  output.forecast_start_utc_seconds = forecast_start(request.reference_utc_seconds);
  json::Reader reader{payload};
  WeatherFields seen{};
  bool provider_error{};
  if (!reader.next_is('{') ||
      !parse_object(reader,
                    [&](const std::string_view key) {
                      if (key == "current") {
                        return mark_once(seen, 1U) && parse_current(reader, output.current);
                      }
                      if (key == "hourly") {
                        return mark_once(seen, 2U) && parse_hourly(reader, output);
                      }
                      if (key == "error") {
                        return mark_once(seen, 4U) &&
                               (reader.boolean(provider_error) || reader.skip_value());
                      }
                      return reader.skip_value();
                    }) ||
      !reader.complete()) {
    return ForecastCodecStatus::malformed_json;
  }
  if (provider_error) {
    return ForecastCodecStatus::provider_error;
  }
  return has_usable_weather(output) ? ForecastCodecStatus::ok : ForecastCodecStatus::missing_field;
}

class OpenMeteoProtocol final : public IForecastProtocol {
 public:
  [[nodiscard]] const WeatherProfile& profile() const noexcept override {
    return kOpenMeteoProfile;
  }
  [[nodiscard]] std::string_view host() const noexcept override { return "api.open-meteo.com"; }
  [[nodiscard]] ForecastCodecStatus build_url(const ForecastQuery& query,
                                              ForecastUrl& output) const noexcept override {
    return build_open_meteo_url(query, output);
  }
  [[nodiscard]] ForecastCodecStatus decode(const std::span<std::uint8_t> payload,
                                           const ForecastQuery& query,
                                           WeatherData& output) const noexcept override {
    return decode_open_meteo(payload, query, output);
  }
};

constinit const OpenMeteoProtocol kOpenMeteoProtocol{};

}  // namespace

const IForecastProtocol& providers::open_meteo_protocol() noexcept { return kOpenMeteoProtocol; }

}  // namespace enenra::weather
