#include "station/source_preferences.h"

#include <doctest/doctest.h>

#include <array>
#include <initializer_list>
#include <string_view>

namespace {

using enenra::core::CapabilityId;
using enenra::station::profile::source_preference_rank;
using enenra::station::profile::source_preferences_are_valid;
using enenra::station::profile::SourcePreferenceEntry;

constexpr auto kDuplicateSource = std::to_array<SourcePreferenceEntry>({
    {CapabilityId::temperature, "duplicate", false},
    {CapabilityId::relative_humidity, "duplicate", false},
});
constexpr auto kSplitCapability = std::to_array<SourcePreferenceEntry>({
    {CapabilityId::temperature, "temperature.first", false},
    {CapabilityId::relative_humidity, "humidity", false},
    {CapabilityId::temperature, "temperature.second", false},
});
constexpr auto kInvalidTierStart = std::to_array<SourcePreferenceEntry>({
    {CapabilityId::temperature, "temperature", true},
});

static_assert(!source_preferences_are_valid(kDuplicateSource));
static_assert(!source_preferences_are_valid(kSplitCapability));
static_assert(!source_preferences_are_valid(kInvalidTierStart));

struct ExpectedSource {
  std::string_view id;
  unsigned rank;
};

TEST_CASE("TEST-015 every configured source has its specified tier, type and unit") {
  using enenra::core::CanonicalUnit;
  using enenra::core::ValueType;
  using enenra::station::profile::kSourcePreferences;
  CHECK(source_preferences_are_valid(kSourcePreferences));

  std::size_t count = 0;
  auto check = [&](CapabilityId id, ValueType type, CanonicalUnit unit,
                   std::initializer_list<ExpectedSource> sources) {
    const auto& descriptor = capability_descriptor(id);
    CHECK_EQ(descriptor.id, id);
    CHECK_EQ(descriptor.value_type, type);
    CHECK_EQ(descriptor.unit, unit);
    for (const auto& source : sources) {
      INFO(source.id);
      CHECK_EQ(source_preference_rank(id, source.id), source.rank);
      CHECK_EQ(source.id.substr(source.id.find('.') + 1), descriptor.stable_id);
      ++count;
    }
  };

#if defined(ENENRA_SOURCE_PREFERENCE_SUBSET_TEST)
  CHECK_FALSE(
      source_preference_rank(CapabilityId::carbon_dioxide, "scd30.carbon_dioxide").has_value());
  check(CapabilityId::carbon_dioxide, ValueType::float32, CanonicalUnit::parts_per_million,
        {{"scd43.carbon_dioxide", 0},
         {"scd41.carbon_dioxide", 1},
         {"scd42.carbon_dioxide", 2},
         {"scd40.carbon_dioxide", 3}});
  check(CapabilityId::temperature, ValueType::float32, CanonicalUnit::degrees_celsius,
        {{"bme280.temperature", 0},
         {"bmp280.temperature", 1},
         {"scd40.temperature", 2},
         {"scd41.temperature", 2},
         {"scd42.temperature", 2},
         {"scd43.temperature", 2}});
  check(CapabilityId::relative_humidity, ValueType::float32,
        CanonicalUnit::relative_humidity_percent,
        {{"bme280.relative_humidity", 0},
         {"scd40.relative_humidity", 1},
         {"scd41.relative_humidity", 1},
         {"scd42.relative_humidity", 1},
         {"scd43.relative_humidity", 1}});
  check(CapabilityId::atmospheric_pressure, ValueType::float32, CanonicalUnit::hectopascals,
        {{"bmp280.atmospheric_pressure", 0}, {"bme280.atmospheric_pressure", 1}});
#else
  check(CapabilityId::carbon_dioxide, ValueType::float32, CanonicalUnit::parts_per_million,
        {{"scd30.carbon_dioxide", 0},
         {"scd43.carbon_dioxide", 1},
         {"scd41.carbon_dioxide", 2},
         {"scd42.carbon_dioxide", 3},
         {"scd40.carbon_dioxide", 4}});
  check(CapabilityId::temperature, ValueType::float32, CanonicalUnit::degrees_celsius,
        {{"sht4x.temperature", 0},
         {"bme280.temperature", 1},
         {"scd30.temperature", 2},
         {"bmp280.temperature", 3},
         {"scd40.temperature", 4},
         {"scd41.temperature", 4},
         {"scd42.temperature", 4},
         {"scd43.temperature", 4},
         {"bmp58x.temperature", 5}});
  check(CapabilityId::relative_humidity, ValueType::float32,
        CanonicalUnit::relative_humidity_percent,
        {{"sht4x.relative_humidity", 0},
         {"bme280.relative_humidity", 1},
         {"scd30.relative_humidity", 2},
         {"scd40.relative_humidity", 3},
         {"scd41.relative_humidity", 3},
         {"scd42.relative_humidity", 3},
         {"scd43.relative_humidity", 3}});
  check(CapabilityId::atmospheric_pressure, ValueType::float32, CanonicalUnit::hectopascals,
        {{"bmp58x.atmospheric_pressure", 0},
         {"bmp280.atmospheric_pressure", 1},
         {"bme280.atmospheric_pressure", 2}});
  check(CapabilityId::formaldehyde, ValueType::float32, CanonicalUnit::parts_per_billion,
        {{"sfa40.formaldehyde", 0}});
  check(CapabilityId::voc_index, ValueType::uint32, CanonicalUnit::index_points,
        {{"sgp40.voc_index", 0}, {"sgp41.voc_index", 0}});
  check(CapabilityId::nox_index, ValueType::uint32, CanonicalUnit::index_points,
        {{"sgp41.nox_index", 0}});
  check(CapabilityId::total_volatile_organic_compounds, ValueType::uint32,
        CanonicalUnit::parts_per_billion, {{"sgp30.total_volatile_organic_compounds", 0}});
  check(CapabilityId::equivalent_carbon_dioxide, ValueType::uint32,
        CanonicalUnit::parts_per_million, {{"sgp30.equivalent_carbon_dioxide", 0}});
  check(CapabilityId::pm_mass_concentration_1_0, ValueType::float32,
        CanonicalUnit::micrograms_per_cubic_metre, {{"sps30.pm_mass_concentration_1_0", 0}});
  check(CapabilityId::pm_mass_concentration_2_5, ValueType::float32,
        CanonicalUnit::micrograms_per_cubic_metre, {{"sps30.pm_mass_concentration_2_5", 0}});
  check(CapabilityId::pm_mass_concentration_4_0, ValueType::float32,
        CanonicalUnit::micrograms_per_cubic_metre, {{"sps30.pm_mass_concentration_4_0", 0}});
  check(CapabilityId::pm_mass_concentration_10, ValueType::float32,
        CanonicalUnit::micrograms_per_cubic_metre, {{"sps30.pm_mass_concentration_10", 0}});
  check(CapabilityId::pm_number_concentration_0_5, ValueType::float32,
        CanonicalUnit::particles_per_cubic_centimetre, {{"sps30.pm_number_concentration_0_5", 0}});
  check(CapabilityId::pm_number_concentration_1_0, ValueType::float32,
        CanonicalUnit::particles_per_cubic_centimetre, {{"sps30.pm_number_concentration_1_0", 0}});
  check(CapabilityId::pm_number_concentration_2_5, ValueType::float32,
        CanonicalUnit::particles_per_cubic_centimetre, {{"sps30.pm_number_concentration_2_5", 0}});
  check(CapabilityId::pm_number_concentration_4_0, ValueType::float32,
        CanonicalUnit::particles_per_cubic_centimetre, {{"sps30.pm_number_concentration_4_0", 0}});
  check(CapabilityId::pm_number_concentration_10, ValueType::float32,
        CanonicalUnit::particles_per_cubic_centimetre, {{"sps30.pm_number_concentration_10", 0}});
  check(CapabilityId::typical_particle_size, ValueType::float32, CanonicalUnit::micrometres,
        {{"sps30.typical_particle_size", 0}});
#endif
  CHECK_EQ(count, kSourcePreferences.size());
  CHECK_FALSE(source_preference_rank(CapabilityId::temperature, "unknown.temperature").has_value());
  CHECK_FALSE(source_preference_rank(CapabilityId::count, "scd30.temperature").has_value());
}

}  // namespace
