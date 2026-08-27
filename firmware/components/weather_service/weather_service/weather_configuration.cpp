#include "enenra/weather/weather_configuration.h"

#include <array>
#include <span>
#include <string_view>

#include "enenra/core/utf8.h"
#include "enenra/time/time_configuration.h"

namespace enenra::weather {
namespace {

constexpr std::array<std::uint8_t, 1> kDisabled{0U};
constexpr std::array<std::uint8_t, 1> kDefaultRefresh{
    static_cast<std::uint8_t>(RefreshInterval::hour_1)};
constexpr std::array<std::uint8_t, 4> kZeroCoordinate{};
constexpr std::array<std::uint8_t, 0> kEmptyLabel{};
constexpr std::array<core::SettingOption, 4> kRefreshOptions{{
    {.value = static_cast<std::uint8_t>(RefreshInterval::minutes_15), .token = "15_minutes"},
    {.value = static_cast<std::uint8_t>(RefreshInterval::minutes_30), .token = "30_minutes"},
    {.value = static_cast<std::uint8_t>(RefreshInterval::hour_1), .token = "1_hour"},
    {.value = static_cast<std::uint8_t>(RefreshInterval::hours_3), .token = "3_hours"},
}};

[[nodiscard]] std::uint32_t decode_code_point(const std::span<const std::uint8_t> value,
                                              std::size_t& index) noexcept {
  const std::uint8_t first = value[index++];
  if (first <= 0x7FU) {
    return first;
  }
  std::size_t count = 3U;
  std::uint32_t mask = 0x07U;
  if (first <= 0xDFU) {
    count = 1U;
    mask = 0x1FU;
  } else if (first <= 0xEFU) {
    count = 2U;
    mask = 0x0FU;
  }
  std::uint32_t code_point = first & mask;
  for (std::size_t offset = 0U; offset < count; ++offset) {
    code_point = (code_point << 6U) | (value[index++] & 0x3FU);
  }
  return code_point;
}

[[nodiscard]] constexpr bool unicode_whitespace(const std::uint32_t value) noexcept {
  return (value >= 0x09U && value <= 0x0DU) || value == 0x20U || value == 0x85U || value == 0xA0U ||
         value == 0x1680U || (value >= 0x2000U && value <= 0x200AU) || value == 0x2028U ||
         value == 0x2029U || value == 0x202FU || value == 0x205FU || value == 0x3000U;
}

[[nodiscard]] bool valid_label(const std::span<const std::uint8_t> value) noexcept {
  if (!core::is_valid_utf8(value, core::Utf8NulPolicy::reject)) {
    return false;
  }
  bool visible = false;
  for (std::size_t index = 0U; index < value.size();) {
    const std::uint32_t code_point = decode_code_point(value, index);
    if (code_point < 0x20U || (code_point >= 0x7FU && code_point <= 0x9FU)) {
      return false;
    }
    visible = visible || !unicode_whitespace(code_point);
  }
  return value.empty() || visible;
}

[[nodiscard]] bool valid_latitude(const std::span<const std::uint8_t> value) noexcept {
  std::int32_t decoded{};
  return decode_coordinate(value, decoded) && decoded >= -90 * kCoordinateScale &&
         decoded <= 90 * kCoordinateScale;
}

[[nodiscard]] bool valid_longitude(const std::span<const std::uint8_t> value) noexcept {
  std::int32_t decoded{};
  return decode_coordinate(value, decoded) && decoded >= -180 * kCoordinateScale &&
         decoded <= 180 * kCoordinateScale;
}

constexpr core::SettingDescriptor kEnabledDescriptor{
    .id = core::SettingId::weather_enabled,
    .key = "weather.enabled",
    .type = core::SettingValueType::boolean,
    .default_value = kDisabled,
    .minimum_size = 1U,
    .maximum_size = 1U,
    .allowed_values = {},
    .mutability = core::SettingMutability::live,
    .sensitivity = core::SettingSensitivity::non_secret,
    .disclosure = core::SettingDisclosure::ordinary,
};

constexpr core::SettingDescriptor kLatitudeDescriptor{
    .id = core::SettingId::weather_latitude,
    .key = "weather.latitude",
    .type = core::SettingValueType::structured,
    .default_value = kZeroCoordinate,
    .minimum_size = 4U,
    .maximum_size = 4U,
    .allowed_values = {},
    .value_validator = valid_latitude,
    .mutability = core::SettingMutability::live,
    .sensitivity = core::SettingSensitivity::non_secret,
    .disclosure = core::SettingDisclosure::ordinary,
};

constexpr core::SettingDescriptor kLongitudeDescriptor{
    .id = core::SettingId::weather_longitude,
    .key = "weather.longitude",
    .type = core::SettingValueType::structured,
    .default_value = kZeroCoordinate,
    .minimum_size = 4U,
    .maximum_size = 4U,
    .allowed_values = {},
    .value_validator = valid_longitude,
    .mutability = core::SettingMutability::live,
    .sensitivity = core::SettingSensitivity::non_secret,
    .disclosure = core::SettingDisclosure::ordinary,
};

constexpr core::SettingDescriptor kLabelDescriptor{
    .id = core::SettingId::weather_location_label,
    .key = "weather.location_label",
    .type = core::SettingValueType::utf8_text,
    .default_value = kEmptyLabel,
    .minimum_size = 0U,
    .maximum_size = kMaximumLocationLabelBytes,
    .allowed_values = {},
    .value_validator = valid_label,
    .mutability = core::SettingMutability::live,
    .sensitivity = core::SettingSensitivity::non_secret,
    .disclosure = core::SettingDisclosure::ordinary,
};

constexpr core::SettingDescriptor kRefreshDescriptor{
    .id = core::SettingId::weather_refresh_interval,
    .key = "weather.refresh_interval",
    .type = core::SettingValueType::enumerated_u8,
    .default_value = kDefaultRefresh,
    .minimum_size = 1U,
    .maximum_size = 1U,
    .allowed_values = kRefreshOptions,
    .mutability = core::SettingMutability::live,
    .sensitivity = core::SettingSensitivity::non_secret,
    .disclosure = core::SettingDisclosure::expert,
};

[[nodiscard]] std::span<const std::uint8_t> value_for(const core::ConfigurationSnapshot& snapshot,
                                                      const core::SettingId id) noexcept {
  const core::ConfigurationEntry* const entry = core::find_configuration_entry(snapshot, id);
  return entry == nullptr ? std::span<const std::uint8_t>{} : snapshot.value(*entry);
}

[[nodiscard]] bool valid_complete_weather(const core::ConfigurationSnapshot& snapshot) noexcept {
  std::uint8_t enabled{};
  if (!core::read_configuration_u8(snapshot, core::SettingId::weather_enabled, enabled)) {
    return false;
  }
  const std::span<const std::uint8_t> label =
      value_for(snapshot, core::SettingId::weather_location_label);
  return enabled == 0U || !label.empty();
}

}  // namespace

bool encode_coordinate(const std::int32_t value, const std::span<std::uint8_t, 4> output) noexcept {
  const std::uint32_t encoded = static_cast<std::uint32_t>(value);
  for (std::size_t index = 0U; index < output.size(); ++index) {
    output[index] = static_cast<std::uint8_t>(encoded >> (index * 8U));
  }
  return true;
}

bool decode_coordinate(const std::span<const std::uint8_t> value, std::int32_t& output) noexcept {
  if (value.size() != 4U) {
    return false;
  }
  std::uint32_t decoded{};
  for (std::size_t index = 0U; index < value.size(); ++index) {
    decoded |= static_cast<std::uint32_t>(value[index]) << (index * 8U);
  }
  output = static_cast<std::int32_t>(decoded);
  return true;
}

std::string_view to_string(const RefreshInterval interval) noexcept {
  switch (interval) {
    case RefreshInterval::minutes_15:
      return "15_minutes";
    case RefreshInterval::minutes_30:
      return "30_minutes";
    case RefreshInterval::hour_1:
      return "1_hour";
    case RefreshInterval::hours_3:
      return "3_hours";
  }
  return "invalid";
}

core::ConfigurationRegistryStatus register_weather_configuration(
    core::ConfigurationRegistry& registry) noexcept {
  for (const core::SettingDescriptor* const descriptor :
       std::array{&kEnabledDescriptor, &kLatitudeDescriptor, &kLongitudeDescriptor,
                  &kLabelDescriptor, &kRefreshDescriptor}) {
    const core::ConfigurationRegistryStatus status = registry.register_setting(*descriptor);
    if (status != core::ConfigurationRegistryStatus::ok) {
      return status;
    }
  }
  return registry.register_cross_validator(valid_complete_weather);
}

bool read_weather_configuration(const core::ConfigurationSnapshot& snapshot,
                                WeatherConfiguration& output) noexcept {
  std::uint8_t enabled{};
  std::uint8_t refresh{};
  std::int32_t latitude{};
  std::int32_t longitude{};
  const std::span<const std::uint8_t> label =
      value_for(snapshot, core::SettingId::weather_location_label);
  time::TimeZoneName time_zone{};
  if (!core::read_configuration_u8(snapshot, core::SettingId::weather_enabled, enabled) ||
      !core::read_configuration_u8(snapshot, core::SettingId::weather_refresh_interval, refresh) ||
      enabled > 1U || refresh > static_cast<std::uint8_t>(RefreshInterval::hours_3) ||
      !decode_coordinate(value_for(snapshot, core::SettingId::weather_latitude), latitude) ||
      !decode_coordinate(value_for(snapshot, core::SettingId::weather_longitude), longitude) ||
      !valid_latitude(value_for(snapshot, core::SettingId::weather_latitude)) ||
      !valid_longitude(value_for(snapshot, core::SettingId::weather_longitude)) ||
      !valid_label(label) || (enabled != 0U && label.empty()) ||
      !time::read_configured_time_zone(snapshot, time_zone)) {
    return false;
  }
  WeatherConfiguration decoded{};
  decoded.enabled = enabled != 0U;
  decoded.latitude_e6 = latitude;
  decoded.longitude_e6 = longitude;
  decoded.refresh_interval = static_cast<RefreshInterval>(refresh);
  decoded.time_zone = time_zone;
  if (!decoded.location_label.assign({reinterpret_cast<const char*>(label.data()), label.size()})) {
    return false;
  }
  output = decoded;
  return true;
}

}  // namespace enenra::weather
