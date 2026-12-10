#include "enenra/location/location_configuration.h"

#include <array>
#include <span>

namespace enenra::location {
namespace {

constexpr std::int32_t kLatitudeLimit = 90 * kCoordinateScale;
constexpr std::int32_t kLongitudeLimit = 180 * kCoordinateScale;

[[nodiscard]] bool decode_bounded_coordinate(const std::span<const std::uint8_t> value,
                                             const std::int32_t limit,
                                             std::int32_t& output) noexcept {
  return decode_coordinate(value, output) && output >= -limit && output <= limit;
}

[[nodiscard]] bool valid_latitude(const std::span<const std::uint8_t> value) noexcept {
  std::int32_t unused{};
  return value.empty() || decode_bounded_coordinate(value, kLatitudeLimit, unused);
}

[[nodiscard]] bool valid_longitude(const std::span<const std::uint8_t> value) noexcept {
  std::int32_t unused{};
  return value.empty() || decode_bounded_coordinate(value, kLongitudeLimit, unused);
}

constexpr core::SettingDescriptor kLatitudeDescriptor{
    .id = core::SettingId::system_location_latitude,
    .key = "system.location.latitude",
    .type = core::SettingValueType::structured,
    .default_value = {},
    .minimum_size = 0U,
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
    .default_value = {},
    .minimum_size = 0U,
    .maximum_size = 4U,
    .allowed_values = {},
    .value_validator = valid_longitude,
    .mutability = core::SettingMutability::live,
    .sensitivity = core::SettingSensitivity::non_secret,
    .disclosure = core::SettingDisclosure::ordinary,
};

[[nodiscard]] bool valid_location(const core::ConfigurationSnapshot& snapshot) noexcept {
  LocationConfiguration location{};
  return read_location_configuration(snapshot, location);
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
       std::array{&kLatitudeDescriptor, &kLongitudeDescriptor}) {
    const core::ConfigurationRegistryStatus status = registry.register_setting(*descriptor);
    if (status != core::ConfigurationRegistryStatus::ok) {
      return status;
    }
  }
  return registry.register_cross_validator(valid_location);
}

bool read_location_configuration(const core::ConfigurationSnapshot& snapshot,
                                 LocationConfiguration& output) noexcept {
  const auto* latitude_entry =
      core::find_configuration_entry(snapshot, core::SettingId::system_location_latitude);
  const auto* longitude_entry =
      core::find_configuration_entry(snapshot, core::SettingId::system_location_longitude);
  if (latitude_entry == nullptr || longitude_entry == nullptr) {
    return false;
  }
  const auto latitude = snapshot.value(*latitude_entry);
  const auto longitude = snapshot.value(*longitude_entry);
  LocationConfiguration decoded{};
  decoded.configured = !latitude.empty();
  if (latitude.empty() != longitude.empty() ||
      (decoded.configured &&
       (!decode_bounded_coordinate(latitude, kLatitudeLimit, decoded.latitude_e6) ||
        !decode_bounded_coordinate(longitude, kLongitudeLimit, decoded.longitude_e6)))) {
    return false;
  }
  output = decoded;
  return true;
}

}  // namespace enenra::location
