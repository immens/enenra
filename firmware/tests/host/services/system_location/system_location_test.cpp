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
  CHECK_EQ(registry.descriptors().size(), 2U);

  core::ConfigurationSnapshot defaults;
  CHECK_EQ(registry.defaults(defaults), core::ConfigurationValidationStatus::ok);
  location::LocationConfiguration decoded{};
  CHECK(location::read_location_configuration(defaults, decoded));
  CHECK_FALSE(decoded.configured);
  CHECK_EQ(registry.validate(defaults), core::ConfigurationValidationStatus::ok);

  constexpr std::int32_t coordinate = -55'755'800;
  std::array<std::uint8_t, 4> encoded{};
  CHECK(location::encode_coordinate(coordinate, encoded));
  std::int32_t round_trip{};
  CHECK(location::decode_coordinate(encoded, round_trip));
  CHECK_EQ(round_trip, coordinate);
}

TEST_CASE("system location requires both bounded coordinates and accepts explicit zeroes") {
  core::ConfigurationRegistry registry;
  CHECK_EQ(location::register_location_configuration(registry),
           core::ConfigurationRegistryStatus::ok);
  const auto with_coordinates = [](const std::int32_t latitude, const bool longitude_present) {
    std::array<std::uint8_t, 4> encoded_latitude{};
    CHECK(location::encode_coordinate(latitude, encoded_latitude));
    constexpr std::array<std::uint8_t, 4> zero{};
    core::ConfigurationSnapshot snapshot;
    CHECK(snapshot.append(core::SettingId::system_location_latitude,
                          core::SettingValueType::structured, encoded_latitude));
    const auto longitude =
        longitude_present ? std::span<const std::uint8_t>{zero} : std::span<const std::uint8_t>{};
    CHECK(snapshot.append(core::SettingId::system_location_longitude,
                          core::SettingValueType::structured, longitude));
    return snapshot;
  };
  CHECK_EQ(registry.validate(with_coordinates(91 * location::kCoordinateScale, true)),
           core::ConfigurationValidationStatus::invalid_value);
  CHECK_EQ(registry.validate(with_coordinates(0, false)),
           core::ConfigurationValidationStatus::invalid_value);
  const auto zero_location = with_coordinates(0, true);
  CHECK_EQ(registry.validate(zero_location), core::ConfigurationValidationStatus::ok);
  location::LocationConfiguration decoded{};
  CHECK(location::read_location_configuration(zero_location, decoded));
  CHECK(decoded.configured);
  CHECK_EQ(decoded.latitude_e6, 0);
  CHECK_EQ(decoded.longitude_e6, 0);
}

}  // namespace
