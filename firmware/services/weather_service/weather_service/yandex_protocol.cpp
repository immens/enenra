#include <array>
#include <chrono>
#include <cstdio>
#include <limits>
#include <utility>

#include "forecast_json.h"

namespace enenra::weather {
namespace {

using forecast_json::parse_object;
using forecast_json::read_array;
using forecast_json::read_float;

constexpr std::string_view kHost{"api.weather.yandex.ru"};
constexpr std::string_view kUrl{"https://api.weather.yandex.ru/graphql/query"};
constexpr std::size_t kYandexResponseBytes{8U * 1'024U};
constexpr core::MonotonicTimeMs kHourMs{3'600'000U};
constexpr WeatherProfile kYandexProfile{
    .id = "yandex",
    .access_profile = "smart_home_personal",
    .name = "Yandex Weather",
    .attribution_url = "https://yandex.ru/pogoda",
    .credit = "Данные предоставлены сервисом Яндекс Погода",
    .minimum_refresh_ms = kHourMs,
    .current_retention_ms = kHourMs,
    .forecast_retention_ms = kHourMs,
    .forecast_resolution_seconds = kWeatherHourSeconds,
    .forecast_horizon_hours = kForecastHourCount,
    .maximum_requests = 1U,
    .current_fields =
        field_bit(WeatherField::condition) | field_bit(WeatherField::air_temperature) |
        field_bit(WeatherField::apparent_temperature) | field_bit(WeatherField::wind_speed),
    .forecast_fields =
        field_bit(WeatherField::condition) | field_bit(WeatherField::air_temperature),
    .requires_key = true,
    .minimum_attempt_interval_ms = kHourMs,
    .usage_notice = {},
};

[[nodiscard]] ForecastCodecStatus build_yandex_body(const ForecastQuery& query,
                                                    const std::span<char> output,
                                                    std::size_t& size) noexcept {
  size = 0U;
  if (!forecast_json::valid_query(query)) {
    return ForecastCodecStatus::invalid_request;
  }
  if (output.empty()) {
    return ForecastCodecStatus::capacity_exceeded;
  }
  const auto latitude = forecast_json::coordinate(query.latitude_e6);
  const auto longitude = forecast_json::coordinate(query.longitude_e6);
  const int written = std::snprintf(
      output.data(), output.size(),
      "{\"query\":\"{serverTime weatherByPoint(request:{lat:%s%lu.%06lu,lon:%s%lu.%06lu})"
      "{now{temperature feelsLike windSpeed condition} forecast{days{hours{time temperature "
      "condition}}}}}\"}",
      latitude.sign, latitude.whole, latitude.fractional, longitude.sign, longitude.whole,
      longitude.fractional);
  if (written <= 0 || static_cast<std::size_t>(written) >= output.size()) {
    return ForecastCodecStatus::capacity_exceeded;
  }
  size = static_cast<std::size_t>(written);
  return ForecastCodecStatus::ok;
}

[[nodiscard]] unsigned decimal(const std::string_view digits) noexcept {
  unsigned value{};
  for (const char digit : digits) {
    if (digit < '0' || digit > '9') {
      return std::numeric_limits<unsigned>::max();
    }
    value = (value * 10U) + static_cast<unsigned>(digit - '0');
  }
  return value;
}

[[nodiscard]] bool read_offset(const std::string_view suffix, int& offset_minutes) noexcept {
  if (suffix == "Z") {
    offset_minutes = 0;
    return true;
  }
  if (suffix.size() != 6U || (suffix.front() != '+' && suffix.front() != '-') || suffix[3] != ':') {
    return false;
  }
  const auto hour = decimal(suffix.substr(1U, 2U));
  const auto minute = decimal(suffix.substr(4U, 2U));
  if (hour > 23U || minute > 59U) {
    return false;
  }
  offset_minutes = static_cast<int>((hour * 60U) + minute) * (suffix.front() == '-' ? -1 : 1);
  return true;
}

[[nodiscard]] bool read_time_suffix(const std::string_view text, int& offset_minutes) noexcept {
  constexpr std::size_t kOffsetWithoutFraction{19U};
  if (text[kOffsetWithoutFraction] != '.') {
    return read_offset(text.substr(kOffsetWithoutFraction), offset_minutes);
  }
  constexpr auto kFirstFractionDigit = kOffsetWithoutFraction + 1U;
  const auto suffix = text.find_first_not_of("0123456789", kFirstFractionDigit);
  if (suffix == std::string_view::npos || suffix == kFirstFractionDigit ||
      suffix - kFirstFractionDigit > 9U) {
    return false;
  }
  return read_offset(text.substr(suffix), offset_minutes);
}

[[nodiscard]] std::int64_t utc_seconds(const std::string_view text) noexcept {
  using namespace std::chrono;
  if (text.size() < 20U || text.size() > 35U || text[4] != '-' || text[7] != '-' ||
      text[10] != 'T' || text[13] != ':' || text[16] != ':') {
    return 0;
  }
  const auto year_value = decimal(text.substr(0U, 4U));
  const auto month_value = decimal(text.substr(5U, 2U));
  const auto day_value = decimal(text.substr(8U, 2U));
  const auto hour = decimal(text.substr(11U, 2U));
  const auto minute = decimal(text.substr(14U, 2U));
  const auto second = decimal(text.substr(17U, 2U));
  if (year_value < 1'970U || year_value > 9'999U || month_value > 12U || day_value > 31U ||
      hour > 23U || minute > 59U || second > 59U) {
    return 0;
  }
  const auto date = year{static_cast<int>(year_value)} / month{month_value} / day{day_value};
  int offset_minutes{};
  if (!date.ok() || !read_time_suffix(text, offset_minutes)) {
    return 0;
  }
  const auto stamp =
      sys_days{date} + hours{hour} + minutes{minute} + seconds{second} - minutes{offset_minutes};
  const auto epoch = stamp.time_since_epoch().count();
  return epoch > 0 && epoch <= time::kMaximumManualUtcUnixSeconds ? epoch : 0;
}

[[nodiscard]] bool read_string(json::Reader& reader, std::string_view& output) noexcept {
  if (!reader.next_is('"')) {
    return reader.skip_value();
  }
  std::span<const std::uint8_t> value{};
  if (reader.in_place_string(kMaximumForecastPayloadBytes, value) != json::ReadStatus::ok) {
    return false;
  }
  output = {reinterpret_cast<const char*>(value.data()), value.size()};
  return true;
}

[[nodiscard]] bool read_time(json::Reader& reader, std::int64_t& output) noexcept {
  std::string_view value;
  if (!read_string(reader, value)) {
    return false;
  }
  output = utc_seconds(value);
  return true;
}

[[nodiscard]] bool read_condition(json::Reader& reader, WeatherCondition& condition,
                                  WeatherFields& fields) noexcept {
  using Condition = WeatherCondition;
  using Entry = std::pair<std::string_view, Condition>;
  constexpr std::array mapping{
      Entry{"CLEAR", Condition::clear},
      Entry{"PARTLY_CLOUDY", Condition::partly_cloudy},
      Entry{"CLOUDY", Condition::cloudy},
      Entry{"OVERCAST", Condition::overcast},
      Entry{"LIGHT_RAIN", Condition::rain},
      Entry{"RAIN", Condition::rain},
      Entry{"HEAVY_RAIN", Condition::rain},
      Entry{"SHOWERS", Condition::showers},
      Entry{"SLEET", Condition::sleet},
      Entry{"LIGHT_SNOW", Condition::snow},
      Entry{"SNOW", Condition::snow},
      Entry{"SNOWFALL", Condition::snow},
      Entry{"HAIL", Condition::hail},
      Entry{"THUNDERSTORM", Condition::thunderstorm},
      Entry{"THUNDERSTORM_WITH_RAIN", Condition::thunderstorm},
      Entry{"THUNDERSTORM_WITH_HAIL", Condition::thunderstorm},
  };
  std::string_view value;
  if (!read_string(reader, value)) {
    return false;
  }
  if (!value.empty()) {
    const auto* const entry = std::ranges::find(mapping, value, &Entry::first);
    condition = entry != mapping.end() ? entry->second : Condition::unknown;
    fields |= field_bit(WeatherField::condition);
  }
  return true;
}

[[nodiscard]] bool read_current(json::Reader& reader, CurrentWeather& current) noexcept {
  const bool parsed = parse_object(reader, [&](const std::string_view key) {
    if (key == "condition") {
      return read_condition(reader, current.condition, current.fields);
    }
    if (key == "temperature") {
      return read_float(reader, {-150, 100}, current.air_temperature_c,
                        WeatherField::air_temperature, current.fields);
    }
    if (key == "feelsLike") {
      return read_float(reader, {-150, 100}, current.apparent_temperature_c,
                        WeatherField::apparent_temperature, current.fields);
    }
    if (key == "windSpeed") {
      return read_float(reader, {0, 140}, current.wind_speed_kmh, WeatherField::wind_speed,
                        current.fields);
    }
    return reader.skip_value();
  });
  current.wind_speed_kmh *= 3.6F;
  return parsed;
}

[[nodiscard]] bool read_hour(json::Reader& reader, WeatherData& data) noexcept {
  ForecastWeather record{};
  const bool parsed = parse_object(reader, [&](const std::string_view key) {
    if (key == "time") {
      return read_time(reader, record.utc_unix_seconds);
    }
    if (key == "condition") {
      return read_condition(reader, record.condition, record.fields);
    }
    if (key == "temperature") {
      return read_float(reader, {-150, 100}, record.air_temperature_c,
                        WeatherField::air_temperature, record.fields);
    }
    return reader.skip_value();
  });
  if (parsed) {
    forecast_json::store_hour(data, record);
  }
  return parsed;
}

[[nodiscard]] bool read_day(json::Reader& reader, WeatherData& data) noexcept {
  return parse_object(reader, [&](const std::string_view key) {
    return key == "hours" ? read_array(reader, [&] { return read_hour(reader, data); })
                          : reader.skip_value();
  });
}

[[nodiscard]] bool read_forecast(json::Reader& reader, WeatherData& data) noexcept {
  return parse_object(reader, [&](const std::string_view key) {
    return key == "days" ? read_array(reader, [&] { return read_day(reader, data); })
                         : reader.skip_value();
  });
}

struct ResponseMetadata {
  std::int64_t server_time{};
  bool location_unavailable{};
  bool errors{};
};

[[nodiscard]] bool read_point(json::Reader& reader, WeatherData& data,
                              ResponseMetadata& metadata) noexcept {
  if (reader.null_value()) {
    metadata.location_unavailable = true;
    return true;
  }
  return parse_object(reader, [&](const std::string_view key) {
    if (key == "now") {
      return read_current(reader, data.current);
    }
    if (key == "forecast") {
      return read_forecast(reader, data);
    }
    return reader.skip_value();
  });
}

[[nodiscard]] bool read_data(json::Reader& reader, WeatherData& data,
                             ResponseMetadata& metadata) noexcept {
  return parse_object(reader, [&](const std::string_view key) {
    if (key == "serverTime") {
      return read_time(reader, metadata.server_time);
    }
    if (key == "weatherByPoint") {
      return read_point(reader, data, metadata);
    }
    return reader.skip_value();
  });
}

[[nodiscard]] ForecastCodecStatus decode_yandex(const std::span<std::uint8_t> payload,
                                                const ForecastQuery& query,
                                                WeatherData& output) noexcept {
  if (!forecast_json::valid_reference(query)) {
    return ForecastCodecStatus::invalid_request;
  }
  if (payload.size() > kYandexResponseBytes) {
    return ForecastCodecStatus::capacity_exceeded;
  }
  output = {};
  output.forecast_start_utc_seconds = forecast_start(query.reference_utc_seconds);
  json::Reader reader{payload};
  ResponseMetadata metadata{};
  const bool parsed = reader.next_is('{') && parse_object(reader, [&](const std::string_view key) {
                        if (key == "data") {
                          return read_data(reader, output, metadata);
                        }
                        if (key == "errors") {
                          return read_array(reader, [&] {
                            metadata.errors = true;
                            return reader.skip_value();
                          });
                        }
                        return reader.skip_value();
                      });
  if (!parsed || !reader.complete()) {
    return ForecastCodecStatus::malformed_json;
  }
  if (metadata.server_time != 0 && output.current.fields != 0U) {
    output.current.utc_unix_seconds = metadata.server_time;
  } else {
    output.current = {};
  }
  forecast_json::compact_hours(output);
  if (has_usable_weather(output)) {
    return ForecastCodecStatus::ok;
  }
  if (metadata.errors) {
    return ForecastCodecStatus::provider_error;
  }
  return metadata.location_unavailable ? ForecastCodecStatus::location_unavailable
                                       : ForecastCodecStatus::missing_field;
}

class YandexProtocol final : public IForecastProtocol {
 public:
  [[nodiscard]] const WeatherProfile& profile() const noexcept override { return kYandexProfile; }
  [[nodiscard]] std::string_view host() const noexcept override { return kHost; }
  [[nodiscard]] std::size_t payload_capacity() const noexcept override {
    return kYandexResponseBytes;
  }
  [[nodiscard]] ForecastAuthentication authentication() const noexcept override {
    return {ForecastKeyLocation::header, "X-Yandex-Weather-Key"};
  }
  [[nodiscard]] ForecastCodecStatus build_url(const ForecastQuery& query,
                                              ForecastUrl& output) const noexcept override {
    output.size = 0U;
    if (!forecast_json::valid_query(query)) {
      return ForecastCodecStatus::invalid_request;
    }
    static_assert(kUrl.size() < kMaximumForecastUrlBytes);
    std::ranges::copy(kUrl, output.bytes.begin());
    output.size = static_cast<std::uint16_t>(kUrl.size());
    return ForecastCodecStatus::ok;
  }
  [[nodiscard]] ForecastCodecStatus build_json_body(const ForecastQuery& query,
                                                    std::span<char> output,
                                                    std::size_t& size) const noexcept override {
    return build_yandex_body(query, output, size);
  }
  [[nodiscard]] ForecastCodecStatus decode(std::span<std::uint8_t> payload,
                                           const ForecastQuery& query,
                                           WeatherData& output) const noexcept override {
    return decode_yandex(payload, query, output);
  }
};

constinit const YandexProtocol kYandexProtocol{};

}  // namespace

const IForecastProtocol& yandex_protocol() noexcept { return kYandexProtocol; }

}  // namespace enenra::weather
