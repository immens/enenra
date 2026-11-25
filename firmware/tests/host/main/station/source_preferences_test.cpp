#include "station/source_preferences.h"

#include <doctest/doctest.h>

#include <array>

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

TEST_CASE("source preference catalogue is ordered per capability") {
  CHECK(source_preferences_are_valid(enenra::station::profile::kSourcePreferences));

#if defined(ENENRA_SOURCE_PREFERENCE_SUBSET_TEST)
  CHECK_EQ(enenra::station::profile::kSourcePreferences.size(), 17U);
  CHECK_FALSE(
      source_preference_rank(CapabilityId::carbon_dioxide, "scd30.carbon_dioxide").has_value());
  CHECK_EQ(*source_preference_rank(CapabilityId::carbon_dioxide, "scd43.carbon_dioxide"), 0U);
  CHECK_EQ(*source_preference_rank(CapabilityId::carbon_dioxide, "scd41.carbon_dioxide"), 1U);
  CHECK_EQ(*source_preference_rank(CapabilityId::temperature, "bme280.temperature"), 0U);
  CHECK_EQ(*source_preference_rank(CapabilityId::temperature, "bmp280.temperature"), 1U);
  CHECK_EQ(*source_preference_rank(CapabilityId::temperature, "scd40.temperature"), 2U);
#else
  CHECK_EQ(enenra::station::profile::kSourcePreferences.size(), 40U);
  CHECK_EQ(*source_preference_rank(CapabilityId::formaldehyde, "sfa40.formaldehyde"), 0U);
  CHECK_EQ(*source_preference_rank(CapabilityId::voc_index, "sgp40.voc_index"), 0U);
  CHECK_EQ(*source_preference_rank(CapabilityId::voc_index, "sgp41.voc_index"), 0U);
  CHECK_EQ(*source_preference_rank(CapabilityId::nox_index, "sgp41.nox_index"), 0U);
  CHECK_EQ(*source_preference_rank(CapabilityId::carbon_dioxide, "scd30.carbon_dioxide"), 0U);
  CHECK_EQ(*source_preference_rank(CapabilityId::carbon_dioxide, "scd43.carbon_dioxide"), 1U);
  CHECK_EQ(*source_preference_rank(CapabilityId::carbon_dioxide, "scd41.carbon_dioxide"), 2U);
  CHECK_EQ(*source_preference_rank(CapabilityId::carbon_dioxide, "scd42.carbon_dioxide"), 3U);
  CHECK_EQ(*source_preference_rank(CapabilityId::carbon_dioxide, "scd40.carbon_dioxide"), 4U);
  CHECK_EQ(*source_preference_rank(CapabilityId::temperature, "sht4x.temperature"), 0U);
  CHECK_EQ(*source_preference_rank(CapabilityId::temperature, "bme280.temperature"), 1U);
  CHECK_EQ(*source_preference_rank(CapabilityId::temperature, "scd30.temperature"), 2U);
  CHECK_EQ(*source_preference_rank(CapabilityId::temperature, "bmp280.temperature"), 3U);
  CHECK_EQ(*source_preference_rank(CapabilityId::temperature, "scd40.temperature"), 4U);
  CHECK_EQ(*source_preference_rank(CapabilityId::temperature, "scd43.temperature"), 4U);
  CHECK_EQ(*source_preference_rank(CapabilityId::temperature, "bmp58x.temperature"), 5U);
  CHECK_EQ(*source_preference_rank(CapabilityId::relative_humidity, "sht4x.relative_humidity"), 0U);
  CHECK_EQ(*source_preference_rank(CapabilityId::relative_humidity, "bme280.relative_humidity"),
           1U);
  CHECK_EQ(*source_preference_rank(CapabilityId::relative_humidity, "scd30.relative_humidity"), 2U);
  CHECK_EQ(*source_preference_rank(CapabilityId::relative_humidity, "scd41.relative_humidity"), 3U);
  CHECK_EQ(
      *source_preference_rank(CapabilityId::atmospheric_pressure, "bmp58x.atmospheric_pressure"),
      0U);
  CHECK_EQ(
      *source_preference_rank(CapabilityId::atmospheric_pressure, "bmp280.atmospheric_pressure"),
      1U);
  CHECK_EQ(
      *source_preference_rank(CapabilityId::atmospheric_pressure, "bme280.atmospheric_pressure"),
      2U);
#endif

  CHECK_FALSE(source_preference_rank(CapabilityId::temperature, "unknown.temperature").has_value());
  CHECK_FALSE(source_preference_rank(CapabilityId::count, "scd30.temperature").has_value());
}

}  // namespace
