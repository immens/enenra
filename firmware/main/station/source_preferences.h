#pragma once

/// @file
/// @brief Ordered product-composition preference for canonical sensor sources.

#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <string_view>

#include "enenra/core/aggregator.h"
#include "enenra/core/metric.h"
#if defined(ESP_PLATFORM)
#include "sdkconfig.h"
#endif

namespace enenra::station::profile {

struct SourcePreferenceEntry {
  core::CapabilityId capability;
  std::string_view source_id;
  bool same_tier_as_previous;
};

inline constexpr std::size_t kSourcePreferenceEntryCount =
#if CONFIG_ENENRA_DRIVER_SCD4X
    12U +
#endif
#if CONFIG_ENENRA_DRIVER_SCD30
    3U +
#endif
#if CONFIG_ENENRA_DRIVER_SHT4X
    2U +
#endif
#if CONFIG_ENENRA_DRIVER_BME280_BMP280
    5U +
#endif
#if CONFIG_ENENRA_DRIVER_BMP58X
    2U +
#endif
#if CONFIG_ENENRA_DRIVER_SGP30
    2U +
#endif
#if CONFIG_ENENRA_DRIVER_SGP4X
    3U +
#endif
#if CONFIG_ENENRA_DRIVER_SFA4X
    1U +
#endif
#if CONFIG_ENENRA_DRIVER_SPS30
    10U +
#endif
    0U;

/// Sources are grouped by capability and listed from most to least preferred.
/// `same_tier_as_previous` is reserved for mutually exclusive alternatives with
/// the same product preference, such as SCD4x variants on the fixed 0x62 endpoint.
inline constexpr std::array<SourcePreferenceEntry, kSourcePreferenceEntryCount> kSourcePreferences{{
#if CONFIG_ENENRA_DRIVER_SCD30
    {core::CapabilityId::carbon_dioxide, "scd30.carbon_dioxide", false},
#endif
#if CONFIG_ENENRA_DRIVER_SCD4X
    {core::CapabilityId::carbon_dioxide, "scd43.carbon_dioxide", false},
    {core::CapabilityId::carbon_dioxide, "scd41.carbon_dioxide", false},
    {core::CapabilityId::carbon_dioxide, "scd42.carbon_dioxide", false},
    {core::CapabilityId::carbon_dioxide, "scd40.carbon_dioxide", false},
#endif
#if CONFIG_ENENRA_DRIVER_SHT4X
    {core::CapabilityId::temperature, "sht4x.temperature", false},
#endif
#if CONFIG_ENENRA_DRIVER_BME280_BMP280
    {core::CapabilityId::temperature, "bme280.temperature", false},
#endif
#if CONFIG_ENENRA_DRIVER_SCD30
    {core::CapabilityId::temperature, "scd30.temperature", false},
#endif
#if CONFIG_ENENRA_DRIVER_BME280_BMP280
    {core::CapabilityId::temperature, "bmp280.temperature", false},
#endif
#if CONFIG_ENENRA_DRIVER_SCD4X
    {core::CapabilityId::temperature, "scd40.temperature", false},
    {core::CapabilityId::temperature, "scd41.temperature", true},
    {core::CapabilityId::temperature, "scd42.temperature", true},
    {core::CapabilityId::temperature, "scd43.temperature", true},
#endif
#if CONFIG_ENENRA_DRIVER_BMP58X
    {core::CapabilityId::temperature, "bmp58x.temperature", false},
#endif
#if CONFIG_ENENRA_DRIVER_SHT4X
    {core::CapabilityId::relative_humidity, "sht4x.relative_humidity", false},
#endif
#if CONFIG_ENENRA_DRIVER_BME280_BMP280
    {core::CapabilityId::relative_humidity, "bme280.relative_humidity", false},
#endif
#if CONFIG_ENENRA_DRIVER_SCD30
    {core::CapabilityId::relative_humidity, "scd30.relative_humidity", false},
#endif
#if CONFIG_ENENRA_DRIVER_SCD4X
    {core::CapabilityId::relative_humidity, "scd40.relative_humidity", false},
    {core::CapabilityId::relative_humidity, "scd41.relative_humidity", true},
    {core::CapabilityId::relative_humidity, "scd42.relative_humidity", true},
    {core::CapabilityId::relative_humidity, "scd43.relative_humidity", true},
#endif
#if CONFIG_ENENRA_DRIVER_BMP58X
    {core::CapabilityId::atmospheric_pressure, "bmp58x.atmospheric_pressure", false},
#endif
#if CONFIG_ENENRA_DRIVER_BME280_BMP280
    {core::CapabilityId::atmospheric_pressure, "bmp280.atmospheric_pressure", false},
    {core::CapabilityId::atmospheric_pressure, "bme280.atmospheric_pressure", false},
#endif
#if CONFIG_ENENRA_DRIVER_SGP30
    {core::CapabilityId::total_volatile_organic_compounds, "sgp30.total_volatile_organic_compounds",
     false},
    {core::CapabilityId::equivalent_carbon_dioxide, "sgp30.equivalent_carbon_dioxide", false},
#endif
#if CONFIG_ENENRA_DRIVER_SPS30
    {core::CapabilityId::pm_mass_concentration_1_0, "sps30.pm_mass_concentration_1_0", false},
    {core::CapabilityId::pm_mass_concentration_2_5, "sps30.pm_mass_concentration_2_5", false},
    {core::CapabilityId::pm_mass_concentration_4_0, "sps30.pm_mass_concentration_4_0", false},
    {core::CapabilityId::pm_mass_concentration_10, "sps30.pm_mass_concentration_10", false},
    {core::CapabilityId::pm_number_concentration_0_5, "sps30.pm_number_concentration_0_5", false},
    {core::CapabilityId::pm_number_concentration_1_0, "sps30.pm_number_concentration_1_0", false},
    {core::CapabilityId::pm_number_concentration_2_5, "sps30.pm_number_concentration_2_5", false},
    {core::CapabilityId::pm_number_concentration_4_0, "sps30.pm_number_concentration_4_0", false},
    {core::CapabilityId::pm_number_concentration_10, "sps30.pm_number_concentration_10", false},
    {core::CapabilityId::typical_particle_size, "sps30.typical_particle_size", false},
#endif
#if CONFIG_ENENRA_DRIVER_SGP4X
    {core::CapabilityId::voc_index, "sgp40.voc_index", false},
    {core::CapabilityId::voc_index, "sgp41.voc_index", true},
    {core::CapabilityId::nox_index, "sgp41.nox_index", false},
#endif
#if CONFIG_ENENRA_DRIVER_SFA4X
    {core::CapabilityId::formaldehyde, "sfa40.formaldehyde", false},
#endif
}};

template <std::size_t EntryCount>
[[nodiscard]] consteval bool source_preferences_are_valid(
    const std::array<SourcePreferenceEntry, EntryCount>& entries) noexcept {
  std::array<bool, static_cast<std::size_t>(core::CapabilityId::count)> closed{};
  core::CapabilityId previous_capability{core::CapabilityId::count};

  for (std::size_t index = 0; index < entries.size(); ++index) {
    const SourcePreferenceEntry& entry = entries[index];
    if (static_cast<std::size_t>(entry.capability) >=
            static_cast<std::size_t>(core::CapabilityId::count) ||
        entry.source_id.empty()) {
      return false;
    }
    if (entry.capability != previous_capability) {
      const std::size_t capability_index = static_cast<std::size_t>(entry.capability);
      if (closed[capability_index] || entry.same_tier_as_previous) {
        return false;
      }
      if (static_cast<std::size_t>(previous_capability) <
          static_cast<std::size_t>(core::CapabilityId::count)) {
        closed[static_cast<std::size_t>(previous_capability)] = true;
      }
      previous_capability = entry.capability;
    }
    for (std::size_t earlier = 0; earlier < index; ++earlier) {
      if (entries[earlier].source_id == entry.source_id) {
        return false;
      }
    }
  }
  return entries.size() <=
         static_cast<std::size_t>(std::numeric_limits<core::SourcePreferenceRank>::max()) + 1U;
}

static_assert(source_preferences_are_valid(kSourcePreferences));

[[nodiscard]] constexpr std::optional<core::SourcePreferenceRank> source_preference_rank(
    const core::CapabilityId capability, const std::string_view source_id) noexcept {
  core::SourcePreferenceRank rank{};
  bool found_capability{};
  for (const SourcePreferenceEntry& entry : kSourcePreferences) {
    if (entry.capability != capability) {
      continue;
    }
    if (found_capability && !entry.same_tier_as_previous) {
      ++rank;
    }
    found_capability = true;
    if (entry.source_id == source_id) {
      return rank;
    }
  }
  return std::nullopt;
}

}  // namespace enenra::station::profile
