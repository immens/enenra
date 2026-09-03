#include "enenra/weather/open_meteo_codec.h"

#include <array>
#include <cmath>
#include <cstdio>
#include <ctime>
#include <limits>
#include <span>
#include <string_view>

#include "enenra/json/json.h"

namespace enenra::weather {
namespace {

constexpr std::size_t kMaximumFieldNameBytes = 40U;
constexpr std::int64_t kHourSeconds = 3'600;
constexpr std::int64_t kForecastSpanSeconds =
    static_cast<std::int64_t>(kForecastHourCount) * kHourSeconds;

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

[[nodiscard]] bool field_name(json::Reader& reader,
                              std::array<std::uint8_t, kMaximumFieldNameBytes>& storage,
                              std::string_view& output) noexcept {
  std::size_t size{};
  if (reader.string(storage, storage.size(), size) != json::ReadStatus::ok ||
      !reader.consume(':')) {
    return false;
  }
  output = {reinterpret_cast<const char*>(storage.data()), size};
  return true;
}

[[nodiscard]] bool valid_temperature(const double value) noexcept {
  return std::isfinite(value) && value >= -150.0 && value <= 100.0;
}

[[nodiscard]] bool valid_nonnegative(const double value, const double maximum) noexcept {
  return std::isfinite(value) && value >= 0.0 && value <= maximum;
}

// The fixed provider schema stays in one auditable field loop; breaking each branch into a
// callback table would add indirection and storage to this allocation-free boundary codec.
// NOLINTNEXTLINE(readability-function-cognitive-complexity)
[[nodiscard]] bool parse_current(json::Reader& reader, CurrentWeather& output) noexcept {
  if (!reader.consume('{') || reader.consume('}')) {
    return false;
  }
  std::array<std::uint8_t, kMaximumFieldNameBytes> key_storage{};
  std::uint16_t fields{};
  while (true) {
    std::string_view key;
    if (!field_name(reader, key_storage, key)) {
      return false;
    }
    if (key == "time") {
      fields |= 1U << 0U;
      if (!reader.signed_value(output.utc_unix_seconds)) {
        return false;
      }
    } else if (key == "temperature_2m") {
      double value{};
      fields |= 1U << 1U;
      if (!reader.number(value) || !valid_temperature(value)) {
        return false;
      }
      output.air_temperature_c = static_cast<float>(value);
    } else if (key == "relative_humidity_2m") {
      double value{};
      fields |= 1U << 2U;
      if (!reader.number(value) || !valid_nonnegative(value, 100.0)) {
        return false;
      }
      output.relative_humidity_percent = static_cast<float>(value);
    } else if (key == "apparent_temperature") {
      double value{};
      fields |= 1U << 3U;
      if (!reader.number(value) || !valid_temperature(value)) {
        return false;
      }
      output.apparent_temperature_c = static_cast<float>(value);
    } else if (key == "dew_point_2m") {
      double value{};
      fields |= 1U << 10U;
      if (!reader.number(value) || !valid_temperature(value)) {
        return false;
      }
      output.dew_point_c = static_cast<float>(value);
    } else if (key == "precipitation") {
      double value{};
      fields |= 1U << 4U;
      if (!reader.number(value) || !valid_nonnegative(value, 1'000.0)) {
        return false;
      }
      output.precipitation_mm = static_cast<float>(value);
    } else if (key == "weather_code") {
      std::uint64_t value{};
      fields |= 1U << 5U;
      if (!reader.unsigned_value(value) || value > 99U) {
        return false;
      }
      output.weather_code = static_cast<std::uint16_t>(value);
    } else if (key == "wind_speed_10m") {
      double value{};
      fields |= 1U << 6U;
      if (!reader.number(value) || !valid_nonnegative(value, 500.0)) {
        return false;
      }
      output.wind_speed_kmh = static_cast<float>(value);
    } else if (key == "wind_direction_10m") {
      double value{};
      fields |= 1U << 7U;
      if (!reader.number(value) || !valid_nonnegative(value, 360.0)) {
        return false;
      }
      output.wind_direction_degrees = static_cast<float>(value);
    } else if (key == "wind_gusts_10m") {
      double value{};
      fields |= 1U << 8U;
      if (!reader.number(value) || !valid_nonnegative(value, 500.0)) {
        return false;
      }
      output.wind_gusts_kmh = static_cast<float>(value);
    } else if (key == "visibility") {
      double value{};
      fields |= 1U << 9U;
      if (!reader.number(value) || !valid_nonnegative(value, 1'000'000.0)) {
        return false;
      }
      output.visibility_m = static_cast<float>(value);
    } else if (!reader.skip_value()) {
      return false;
    }
    if (reader.consume('}')) {
      break;
    }
    if (!reader.consume(',')) {
      return false;
    }
  }
  return fields == 0x07FFU;
}

template <typename Consumer>
[[nodiscard]] bool parse_array(json::Reader& reader, std::size_t& count,
                               Consumer consume_value) noexcept {
  count = 0U;
  if (!reader.consume('[')) {
    return false;
  }
  if (reader.consume(']')) {
    return true;
  }
  while (true) {
    if (count >= kForecastHourCount || !consume_value(count)) {
      return false;
    }
    ++count;
    if (reader.consume(']')) {
      return true;
    }
    if (!reader.consume(',')) {
      return false;
    }
  }
}

// The field and parallel-array checks deliberately remain co-located at the provider boundary.
// NOLINTNEXTLINE(readability-function-cognitive-complexity)
[[nodiscard]] bool parse_hourly(json::Reader& reader, WeatherData& output) noexcept {
  if (!reader.consume('{') || reader.consume('}')) {
    return false;
  }
  std::array<std::uint8_t, kMaximumFieldNameBytes> key_storage{};
  std::array<std::size_t, 5> counts{};
  std::uint8_t fields{};
  while (true) {
    std::string_view key;
    if (!field_name(reader, key_storage, key)) {
      return false;
    }
    bool parsed = true;
    if (key == "time") {
      fields |= 1U << 0U;
      parsed = parse_array(reader, counts[0], [&reader, &output](const std::size_t index) {
        return reader.signed_value(output.hourly[index].utc_unix_seconds);
      });
    } else if (key == "temperature_2m") {
      fields |= 1U << 1U;
      parsed = parse_array(reader, counts[1], [&reader, &output](const std::size_t index) {
        double value{};
        if (!reader.number(value) || !valid_temperature(value)) {
          return false;
        }
        output.hourly[index].air_temperature_c = static_cast<float>(value);
        return true;
      });
    } else if (key == "precipitation_probability") {
      fields |= 1U << 2U;
      parsed = parse_array(reader, counts[2], [&reader, &output](const std::size_t index) {
        std::uint64_t value{};
        if (!reader.unsigned_value(value) || value > 100U) {
          return false;
        }
        output.hourly[index].precipitation_probability_percent = static_cast<std::uint8_t>(value);
        return true;
      });
    } else if (key == "precipitation") {
      fields |= 1U << 3U;
      parsed = parse_array(reader, counts[3], [&reader, &output](const std::size_t index) {
        double value{};
        if (!reader.number(value) || !valid_nonnegative(value, 1'000.0)) {
          return false;
        }
        output.hourly[index].precipitation_mm = static_cast<float>(value);
        return true;
      });
    } else if (key == "weather_code") {
      fields |= 1U << 4U;
      parsed = parse_array(reader, counts[4], [&reader, &output](const std::size_t index) {
        std::uint64_t value{};
        if (!reader.unsigned_value(value) || value > 99U) {
          return false;
        }
        output.hourly[index].weather_code = static_cast<std::uint16_t>(value);
        return true;
      });
    } else {
      parsed = reader.skip_value();
    }
    if (!parsed) {
      return false;
    }
    if (reader.consume('}')) {
      break;
    }
    if (!reader.consume(',')) {
      return false;
    }
  }
  if (fields != 0x1FU || counts[0] == 0U || counts[0] != kForecastHourCount) {
    return false;
  }
  for (const std::size_t count : counts) {
    if (count != counts[0]) {
      return false;
    }
  }
  output.hourly_count = static_cast<std::uint8_t>(counts[0]);
  return true;
}

}  // namespace

OpenMeteoCodecStatus build_open_meteo_forecast_url(const ForecastRequest& request,
                                                   ForecastUrl& output) noexcept {
  if (request.latitude_e6 < -90 * location::kCoordinateScale ||
      request.latitude_e6 > 90 * location::kCoordinateScale ||
      request.longitude_e6 < -180 * location::kCoordinateScale ||
      request.longitude_e6 > 180 * location::kCoordinateScale ||
      request.reference_utc_seconds < 0 ||
      request.reference_utc_seconds >
          std::numeric_limits<std::int64_t>::max() - kForecastSpanSeconds) {
    return OpenMeteoCodecStatus::invalid_request;
  }
  output = {};
  const std::int64_t first_hour = (request.reference_utc_seconds / kHourSeconds + 1) * kHourSeconds;
  std::array<char, 17> start_hour{};
  std::array<char, 17> end_hour{};
  if (!format_utc_hour(first_hour, start_hour) ||
      !format_utc_hour(first_hour + kForecastSpanSeconds - kHourSeconds, end_hour)) {
    return OpenMeteoCodecStatus::invalid_request;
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
    return OpenMeteoCodecStatus::capacity_exceeded;
  }
  output.size = static_cast<std::uint16_t>(written);
  return OpenMeteoCodecStatus::ok;
}

// The top-level schema parser owns duplicate-field and completeness tracking in one bounded loop.
// NOLINTNEXTLINE(readability-function-cognitive-complexity)
OpenMeteoCodecStatus parse_open_meteo_forecast(const std::span<std::uint8_t> payload,
                                               WeatherData& output) noexcept {
  output = {};
  json::Reader reader{payload};
  if (!reader.consume('{') || reader.consume('}')) {
    return OpenMeteoCodecStatus::malformed_json;
  }
  std::array<std::uint8_t, kMaximumFieldNameBytes> key_storage{};
  std::uint8_t fields{};
  while (true) {
    std::string_view key;
    if (!field_name(reader, key_storage, key)) {
      return OpenMeteoCodecStatus::malformed_json;
    }
    bool parsed = true;
    if (key == "current") {
      if ((fields & (1U << 0U)) != 0U) {
        return OpenMeteoCodecStatus::malformed_json;
      }
      fields |= 1U << 0U;
      parsed = parse_current(reader, output.current);
      output.current_present = parsed;
    } else if (key == "hourly") {
      if ((fields & (1U << 1U)) != 0U) {
        return OpenMeteoCodecStatus::malformed_json;
      }
      fields |= 1U << 1U;
      parsed = parse_hourly(reader, output);
    } else {
      parsed = reader.skip_value();
    }
    if (!parsed) {
      return OpenMeteoCodecStatus::invalid_value;
    }
    if (reader.consume('}')) {
      break;
    }
    if (!reader.consume(',')) {
      return OpenMeteoCodecStatus::malformed_json;
    }
  }
  if (!reader.complete()) {
    return OpenMeteoCodecStatus::malformed_json;
  }
  return fields == 0x03U ? OpenMeteoCodecStatus::ok : OpenMeteoCodecStatus::missing_field;
}

std::string_view to_string(const OpenMeteoCodecStatus status) noexcept {
  switch (status) {
    case OpenMeteoCodecStatus::ok:
      return "ok";
    case OpenMeteoCodecStatus::invalid_request:
      return "invalid_request";
    case OpenMeteoCodecStatus::capacity_exceeded:
      return "capacity_exceeded";
    case OpenMeteoCodecStatus::malformed_json:
      return "malformed_json";
    case OpenMeteoCodecStatus::missing_field:
      return "missing_field";
    case OpenMeteoCodecStatus::invalid_value:
      return "invalid_value";
    case OpenMeteoCodecStatus::inconsistent_arrays:
      return "inconsistent_arrays";
  }
  return "invalid";
}

}  // namespace enenra::weather
