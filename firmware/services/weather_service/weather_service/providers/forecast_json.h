#pragma once

/// @file
/// @brief Shared lexical operations for the fixed-capacity provider response codecs.

#include <algorithm>

#include "enenra/json/json.h"
#include "enenra/weather/forecast_protocol.h"

namespace enenra::weather::forecast_json {

struct DecimalCoordinate {
  const char* sign;
  unsigned long whole;
  unsigned long fractional;
};

[[nodiscard]] inline DecimalCoordinate coordinate(const std::int32_t value) noexcept {
  const auto magnitude =
      static_cast<unsigned long>(value < 0 ? -static_cast<std::int64_t>(value) : value);
  return {value < 0 ? "-" : "", magnitude / location::kCoordinateScale,
          magnitude % location::kCoordinateScale};
}

[[nodiscard]] inline bool valid_reference(const ForecastQuery& request) noexcept {
  return request.reference_utc_seconds >= 0 &&
         request.reference_utc_seconds <=
             time::kMaximumManualUtcUnixSeconds - kForecastWindowSeconds;
}

[[nodiscard]] inline bool valid_query(const ForecastQuery& request) noexcept {
  return valid_reference(request) && request.latitude_e6 >= -90'000'000 &&
         request.latitude_e6 <= 90'000'000 && request.longitude_e6 >= -180'000'000 &&
         request.longitude_e6 <= 180'000'000;
}

template <typename Consumer>
[[nodiscard]] bool read_array(json::Reader& reader, Consumer consume_item) noexcept {
  if (!reader.consume('[')) {
    return reader.skip_value();
  }
  if (reader.consume(']')) {
    return true;
  }
  do {
    if (!consume_item()) {
      return false;
    }
    if (reader.consume(']')) {
      return true;
    }
  } while (reader.consume(','));
  return false;
}

template <typename Consumer>
[[nodiscard]] bool parse_object(json::Reader& reader, Consumer consume_field) noexcept {
  if (!reader.consume('{')) {
    return reader.skip_value();
  }
  if (reader.consume('}')) {
    return true;
  }
  do {
    std::span<const std::uint8_t> key{};
    if (reader.in_place_string(kMaximumForecastPayloadBytes, key) != json::ReadStatus::ok ||
        !reader.consume(':') ||
        !consume_field(std::string_view{reinterpret_cast<const char*>(key.data()), key.size()})) {
      return false;
    }
    if (reader.consume('}')) {
      return true;
    }
  } while (reader.consume(','));
  return false;
}

[[nodiscard]] inline bool read_utc(json::Reader& reader, std::int64_t& output) noexcept {
  std::int64_t value{};
  if (!reader.signed_value(value)) {
    return reader.skip_value();
  }
  if (value > 0 && value <= time::kMaximumManualUtcUnixSeconds) {
    output = value;
  }
  return true;
}

struct NumericRange {
  double minimum;
  double maximum;
};

[[nodiscard]] inline bool read_float(json::Reader& reader, const NumericRange range, float& output,
                                     const WeatherField field, WeatherFields& fields) noexcept {
  double value{};
  if (!reader.number(value)) {
    return reader.skip_value();
  }
  if (value >= range.minimum && value <= range.maximum) {
    output = static_cast<float>(value);
    fields |= field_bit(field);
  }
  return true;
}

inline void store_hour(WeatherData& output, ForecastWeather record) noexcept {
  const auto offset = record.utc_unix_seconds - output.forecast_start_utc_seconds;
  if (offset < 0 || offset >= kForecastWindowSeconds || record.fields == 0U) {
    return;
  }
  auto& slot = output.forecast[static_cast<std::size_t>(offset / kWeatherHourSeconds)];
  if (slot.fields == 0U || record.utc_unix_seconds < slot.utc_unix_seconds) {
    record.origin = WeatherOrigin::model;
    record.resolution_seconds = kWeatherHourSeconds;
    slot = record;
  }
}

inline void compact_hours(WeatherData& output) noexcept {
  const auto empty = std::ranges::remove_if(
      output.forecast, [](const ForecastWeather& record) { return record.fields == 0U; });
  output.forecast_count = static_cast<std::uint8_t>(output.forecast.size() - empty.size());
  std::ranges::fill(empty, ForecastWeather{});
}

}  // namespace enenra::weather::forecast_json
