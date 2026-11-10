#include "enenra/core/metric.h"

#include <array>
#include <cmath>

namespace enenra::core {
namespace {

constexpr auto kCatalog = std::to_array<CapabilityDescriptor>({
    {CapabilityId::carbon_dioxide, ValueType::float32, CanonicalUnit::parts_per_million,
     "carbon_dioxide"},
    {CapabilityId::temperature, ValueType::float32, CanonicalUnit::degrees_celsius, "temperature"},
    {CapabilityId::relative_humidity, ValueType::float32, CanonicalUnit::relative_humidity_percent,
     "relative_humidity"},
    {CapabilityId::atmospheric_pressure, ValueType::float32, CanonicalUnit::hectopascals,
     "atmospheric_pressure"},
    {CapabilityId::pm_mass_concentration_1_0, ValueType::float32,
     CanonicalUnit::micrograms_per_cubic_metre, "pm_mass_concentration_1_0"},
    {CapabilityId::pm_mass_concentration_2_5, ValueType::float32,
     CanonicalUnit::micrograms_per_cubic_metre, "pm_mass_concentration_2_5"},
    {CapabilityId::pm_mass_concentration_4_0, ValueType::float32,
     CanonicalUnit::micrograms_per_cubic_metre, "pm_mass_concentration_4_0"},
    {CapabilityId::pm_mass_concentration_10, ValueType::float32,
     CanonicalUnit::micrograms_per_cubic_metre, "pm_mass_concentration_10"},
    {CapabilityId::pm_number_concentration_0_5, ValueType::float32,
     CanonicalUnit::particles_per_cubic_centimetre, "pm_number_concentration_0_5"},
    {CapabilityId::pm_number_concentration_1_0, ValueType::float32,
     CanonicalUnit::particles_per_cubic_centimetre, "pm_number_concentration_1_0"},
    {CapabilityId::pm_number_concentration_2_5, ValueType::float32,
     CanonicalUnit::particles_per_cubic_centimetre, "pm_number_concentration_2_5"},
    {CapabilityId::pm_number_concentration_4_0, ValueType::float32,
     CanonicalUnit::particles_per_cubic_centimetre, "pm_number_concentration_4_0"},
    {CapabilityId::pm_number_concentration_10, ValueType::float32,
     CanonicalUnit::particles_per_cubic_centimetre, "pm_number_concentration_10"},
    {CapabilityId::typical_particle_size, ValueType::float32, CanonicalUnit::micrometres,
     "typical_particle_size"},
    {CapabilityId::total_volatile_organic_compounds, ValueType::uint32,
     CanonicalUnit::parts_per_billion, "total_volatile_organic_compounds"},
    {CapabilityId::equivalent_carbon_dioxide, ValueType::uint32, CanonicalUnit::parts_per_million,
     "equivalent_carbon_dioxide"},
    {CapabilityId::absolute_humidity, ValueType::float32, CanonicalUnit::grams_per_cubic_metre,
     "absolute_humidity"},
    {CapabilityId::co2_condition, ValueType::condition_level, CanonicalUnit::none, "co2_condition"},
    {CapabilityId::particulate_condition, ValueType::condition_level, CanonicalUnit::none,
     "particulate_condition"},
    {CapabilityId::voc_condition, ValueType::condition_level, CanonicalUnit::none, "voc_condition"},
    {CapabilityId::comfort_condition, ValueType::condition_level, CanonicalUnit::none,
     "comfort_condition"},
    {CapabilityId::overall_attention, ValueType::condition_level, CanonicalUnit::none,
     "overall_attention"},
    {CapabilityId::dominant_factor, ValueType::factor_id, CanonicalUnit::none, "dominant_factor"},
    {CapabilityId::primary_action, ValueType::action_id, CanonicalUnit::none, "primary_action"},
    {CapabilityId::voc_index, ValueType::uint32, CanonicalUnit::index_points, "voc_index"},
    {CapabilityId::nox_index, ValueType::uint32, CanonicalUnit::index_points, "nox_index"},
    {CapabilityId::nox_condition, ValueType::condition_level, CanonicalUnit::none, "nox_condition"},
    {CapabilityId::formaldehyde, ValueType::float32, CanonicalUnit::parts_per_billion,
     "formaldehyde"},
    {CapabilityId::formaldehyde_condition, ValueType::condition_level, CanonicalUnit::none,
     "formaldehyde_condition"},
});

static_assert(kCatalog.size() == static_cast<std::size_t>(CapabilityId::count));

}  // namespace

const CapabilityDescriptor& capability_descriptor(const CapabilityId id) noexcept {
  const auto index = static_cast<std::size_t>(id);
  return index < kCatalog.size() ? kCatalog[index] : kCatalog[0];
}

bool is_known_capability(const CapabilityId id) noexcept {
  return static_cast<std::size_t>(id) < kCatalog.size();
}

bool metric_value_is_valid_for_capability(const CapabilityId capability,
                                          const MetricValue& value) noexcept {
  if (!is_known_capability(capability) ||
      value.type != capability_descriptor(capability).value_type) {
    return false;
  }

  switch (value.type) {
    case ValueType::float32: {
      const float numeric = value.float32_value;
      if (!std::isfinite(numeric)) {
        return false;
      }
      switch (capability) {
        case CapabilityId::temperature:
          return true;
        case CapabilityId::relative_humidity:
          return numeric >= 0.0F && numeric <= 100.0F;
        case CapabilityId::atmospheric_pressure:
          return numeric > 0.0F;
        case CapabilityId::carbon_dioxide:
        case CapabilityId::pm_mass_concentration_1_0:
        case CapabilityId::pm_mass_concentration_2_5:
        case CapabilityId::pm_mass_concentration_4_0:
        case CapabilityId::pm_mass_concentration_10:
        case CapabilityId::pm_number_concentration_0_5:
        case CapabilityId::pm_number_concentration_1_0:
        case CapabilityId::pm_number_concentration_2_5:
        case CapabilityId::pm_number_concentration_4_0:
        case CapabilityId::pm_number_concentration_10:
        case CapabilityId::typical_particle_size:
        case CapabilityId::absolute_humidity:
        case CapabilityId::formaldehyde:
          return numeric >= 0.0F;
        case CapabilityId::total_volatile_organic_compounds:
        case CapabilityId::equivalent_carbon_dioxide:
        case CapabilityId::voc_index:
        case CapabilityId::nox_index:
        case CapabilityId::co2_condition:
        case CapabilityId::particulate_condition:
        case CapabilityId::voc_condition:
        case CapabilityId::nox_condition:
        case CapabilityId::formaldehyde_condition:
        case CapabilityId::comfort_condition:
        case CapabilityId::overall_attention:
        case CapabilityId::dominant_factor:
        case CapabilityId::primary_action:
        case CapabilityId::count:
          return false;
      }
      return false;
    }
    case ValueType::uint32:
      if (capability == CapabilityId::voc_index || capability == CapabilityId::nox_index) {
        return value.uint32_value >= 1U && value.uint32_value <= 500U;
      }
      return capability == CapabilityId::total_volatile_organic_compounds ||
             capability == CapabilityId::equivalent_carbon_dioxide;
    case ValueType::condition_level:
      return static_cast<std::uint8_t>(value.condition_value) <=
             static_cast<std::uint8_t>(ConditionLevel::very_poor);
    case ValueType::factor_id:
      return static_cast<std::uint8_t>(value.factor_value) <=
             static_cast<std::uint8_t>(FactorId::temperature_low);
    case ValueType::action_id:
      return static_cast<std::uint8_t>(value.action_value) <=
             static_cast<std::uint8_t>(
                 ActionId::reduce_formaldehyde_sources_and_ventilate_if_outdoor_air_allows);
  }
  return false;
}

bool is_current(const MetricQuality quality) noexcept {
  return quality == MetricQuality::valid || quality == MetricQuality::degraded;
}

bool is_driver_eligible(const DriverState state) noexcept {
  return state == DriverState::operational || state == DriverState::degraded;
}

std::string_view to_string(const CapabilityId value) noexcept {
  return capability_descriptor(value).stable_id;
}

std::string_view to_string(const CanonicalUnit value) noexcept {
  constexpr auto names = std::to_array<std::string_view>({
      "none",
      "ppm",
      "degC",
      "percent_rh",
      "hPa",
      "ug_per_m3",
      "particles_per_cm3",
      "um",
      "ppb",
      "g_per_m3",
      "index_points",
  });
  const auto index = static_cast<std::size_t>(value);
  return index < names.size() ? names[index] : "none";
}

bool append_provenance_source(MetricProvenance& provenance,
                              const std::uint64_t source_instance_id) noexcept {
  if (source_instance_id == 0U) {
    return true;
  }
  if (provenance.source_instance_id == source_instance_id) {
    return true;
  }
  for (const std::uint64_t existing : provenance.additional_source_instance_ids) {
    if (existing == source_instance_id) {
      return true;
    }
  }
  if (provenance.source_instance_id == 0U) {
    provenance.source_instance_id = source_instance_id;
    return true;
  }
  for (std::uint64_t& existing : provenance.additional_source_instance_ids) {
    if (existing == 0U) {
      existing = source_instance_id;
      return true;
    }
  }
  return false;
}

bool merge_provenance(MetricProvenance& destination, const MetricProvenance& source) noexcept {
  destination.contributor_mask |= source.contributor_mask;
  bool complete = append_provenance_source(destination, source.source_instance_id);
  for (const std::uint64_t source_instance_id : source.additional_source_instance_ids) {
    complete = append_provenance_source(destination, source_instance_id) && complete;
  }
  return complete;
}

std::string_view to_string(const MetricQuality value) noexcept {
  constexpr auto names =
      std::to_array<std::string_view>({"valid", "degraded", "stale", "invalid", "unavailable"});
  const auto index = static_cast<std::size_t>(value);
  return index < names.size() ? names[index] : "unavailable";
}

std::string_view to_string(const QualityReason value) noexcept {
  constexpr auto names = std::to_array<std::string_view>({
      "none",
      "warming_up",
      "warming_window",
      "partial_inputs",
      "input_degraded",
      "input_stale",
      "input_invalid",
      "input_unavailable",
      "no_current_input",
      "transport_error",
      "crc_error",
      "accuracy_not_guaranteed",
  });
  const auto index = static_cast<std::size_t>(value);
  return index < names.size() ? names[index] : "input_unavailable";
}

std::string_view to_string(const DriverState value) noexcept {
  constexpr auto names = std::to_array<std::string_view>(
      {"detected", "initializing", "operational", "degraded", "failed", "unavailable"});
  const auto index = static_cast<std::size_t>(value);
  return index < names.size() ? names[index] : "unavailable";
}

std::string_view to_string(const ConditionLevel value) noexcept {
  constexpr auto names = std::to_array<std::string_view>({"good", "fair", "poor", "very_poor"});
  const auto index = static_cast<std::size_t>(value);
  return index < names.size() ? names[index] : "very_poor";
}

std::string_view to_string(const FactorId value) noexcept {
  constexpr auto names = std::to_array<std::string_view>({
      "none",
      "pm2_5",
      "pm10",
      "formaldehyde",
      "carbon_dioxide",
      "nox_index",
      "voc_index",
      "tvoc",
      "humidity_high",
      "humidity_low",
      "temperature_high",
      "temperature_low",
  });
  const auto index = static_cast<std::size_t>(value);
  return index < names.size() ? names[index] : "none";
}

std::string_view to_string(const ActionId value) noexcept {
  constexpr auto names = std::to_array<std::string_view>({
      "none",
      "improve_ventilation_if_outdoor_air_allows",
      "reduce_particle_sources",
      "reduce_voc_sources_and_ventilate_if_outdoor_air_allows",
      "warm_room",
      "cool_room",
      "increase_humidity_cautiously",
      "reduce_humidity",
      "reduce_combustion_sources_and_ventilate_if_outdoor_air_allows",
      "reduce_formaldehyde_sources_and_ventilate_if_outdoor_air_allows",
  });
  const auto index = static_cast<std::size_t>(value);
  return index < names.size() ? names[index] : "none";
}

std::string_view action_text(const ActionId value) noexcept {
  constexpr auto texts = std::to_array<std::string_view>({
      "No action needed.",
      "Increase ventilation if outdoor conditions allow.",
      "Reduce particle sources; check cooking, smoke, candles, and dust.",
      "Reduce solvent, fragrance, and cleaner sources; ventilate if outdoor conditions allow.",
      "Increase the room temperature.",
      "Reduce heat or cool the room.",
      "Increase humidity cautiously and avoid condensation.",
      "Reduce humidity and check moisture sources.",
      "Reduce combustion sources; ventilate if outdoor conditions allow.",
      "Reduce formaldehyde sources; check newly installed furniture, pressed wood, adhesives, "
      "coatings, smoke, and combustion; ventilate if outdoor conditions allow.",
  });
  const auto index = static_cast<std::size_t>(value);
  return index < texts.size() ? texts[index] : texts[0];
}

}  // namespace enenra::core
