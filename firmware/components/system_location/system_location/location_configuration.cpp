#include "enenra/location/location_configuration.h"

#include <array>
#include <span>

#include "enenra/core/utf8.h"

namespace enenra::location {
namespace {

constexpr std::array<std::uint8_t, 4> kZeroCoordinate{};
constexpr std::array<std::uint8_t, 0> kEmptyLabel{};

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

constexpr core::SettingDescriptor kLatitudeDescriptor{
    .id = core::SettingId::system_location_latitude,
    .key = "system.location.latitude",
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
    .id = core::SettingId::system_location_longitude,
    .key = "system.location.longitude",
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
    .id = core::SettingId::system_location_label,
    .key = "system.location.label",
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

[[nodiscard]] std::span<const std::uint8_t> value_for(const core::ConfigurationSnapshot& snapshot,
                                                      const core::SettingId id) noexcept {
  const core::ConfigurationEntry* const entry = core::find_configuration_entry(snapshot, id);
  return entry == nullptr ? std::span<const std::uint8_t>{} : snapshot.value(*entry);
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

core::ConfigurationRegistryStatus register_location_configuration(
    core::ConfigurationRegistry& registry) noexcept {
  for (const core::SettingDescriptor* const descriptor :
       std::array{&kLatitudeDescriptor, &kLongitudeDescriptor, &kLabelDescriptor}) {
    const core::ConfigurationRegistryStatus status = registry.register_setting(*descriptor);
    if (status != core::ConfigurationRegistryStatus::ok) {
      return status;
    }
  }
  return core::ConfigurationRegistryStatus::ok;
}

bool read_location_configuration(const core::ConfigurationSnapshot& snapshot,
                                 LocationConfiguration& output) noexcept {
  const std::span<const std::uint8_t> latitude =
      value_for(snapshot, core::SettingId::system_location_latitude);
  const std::span<const std::uint8_t> longitude =
      value_for(snapshot, core::SettingId::system_location_longitude);
  const std::span<const std::uint8_t> label =
      value_for(snapshot, core::SettingId::system_location_label);
  LocationConfiguration decoded{};
  if (!valid_latitude(latitude) || !valid_longitude(longitude) || !valid_label(label) ||
      !decode_coordinate(latitude, decoded.latitude_e6) ||
      !decode_coordinate(longitude, decoded.longitude_e6) ||
      !decoded.label.assign({reinterpret_cast<const char*>(label.data()), label.size()})) {
    return false;
  }
  output = decoded;
  return true;
}

}  // namespace enenra::location
