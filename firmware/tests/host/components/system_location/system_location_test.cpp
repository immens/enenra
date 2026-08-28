#include <doctest/doctest.h>

#include <array>
#include <cstdint>

#include "enenra/location/location_configuration.h"

namespace {

using namespace enenra;

TEST_CASE("system location owns bounded defaults and round-trips coordinates") {
  core::ConfigurationRegistry registry;
  CHECK_EQ(location::register_location_configuration(registry),
           core::ConfigurationRegistryStatus::ok);
  CHECK_EQ(registry.descriptors().size(), 3U);

  core::ConfigurationSnapshot defaults;
  CHECK_EQ(registry.defaults(defaults), core::ConfigurationValidationStatus::ok);
  location::LocationConfiguration decoded{};
  CHECK(location::read_location_configuration(defaults, decoded));
  CHECK_EQ(decoded.latitude_e6, 0);
  CHECK_EQ(decoded.longitude_e6, 0);
  CHECK(decoded.label.view().empty());

  constexpr std::int32_t coordinate = -55'755'800;
  std::array<std::uint8_t, 4> encoded{};
  CHECK(location::encode_coordinate(coordinate, encoded));
  std::int32_t round_trip{};
  CHECK(location::decode_coordinate(encoded, round_trip));
  CHECK_EQ(round_trip, coordinate);
}

TEST_CASE("system location rejects an out-of-range coordinate and control text") {
  core::ConfigurationRegistry registry;
  CHECK_EQ(location::register_location_configuration(registry),
           core::ConfigurationRegistryStatus::ok);
  core::ConfigurationSnapshot defaults;
  CHECK_EQ(registry.defaults(defaults), core::ConfigurationValidationStatus::ok);

  std::array<std::uint8_t, 4> latitude{};
  CHECK(location::encode_coordinate(91 * location::kCoordinateScale, latitude));
  core::ConfigurationSnapshot invalid_coordinate;
  for (const core::ConfigurationEntry& entry : defaults.entries.values()) {
    const auto value = entry.id == core::SettingId::system_location_latitude
                           ? std::span<const std::uint8_t>{latitude}
                           : defaults.value(entry);
    CHECK(invalid_coordinate.append(entry.id, entry.type, value));
  }
  CHECK_EQ(registry.validate(invalid_coordinate),
           core::ConfigurationValidationStatus::invalid_value);

  constexpr std::array<std::uint8_t, 3> control_label{'A', '\n', 'B'};
  core::ConfigurationSnapshot invalid_label;
  for (const core::ConfigurationEntry& entry : defaults.entries.values()) {
    const auto value = entry.id == core::SettingId::system_location_label
                           ? std::span<const std::uint8_t>{control_label}
                           : defaults.value(entry);
    CHECK(invalid_label.append(entry.id, entry.type, value));
  }
  CHECK_EQ(registry.validate(invalid_label), core::ConfigurationValidationStatus::invalid_value);
}

}  // namespace
