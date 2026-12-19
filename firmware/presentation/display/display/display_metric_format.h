#pragma once

/// @file
/// @brief Shared display labels, units and precision for physical metric formatting.

#include "enenra/core/metric.h"
#include "enenra/presentation/display_main_view.h"

namespace enenra::presentation {

[[nodiscard]] constexpr DisplayTone quality_tone(const core::Metric* const metric) noexcept {
  if (metric == nullptr) {
    return DisplayTone::neutral;
  }
  switch (metric->quality) {
    case core::MetricQuality::valid:
      return DisplayTone::neutral;
    case core::MetricQuality::degraded:
      return metric->reason == core::QualityReason::warming_up ||
                     metric->reason == core::QualityReason::warming_window
                 ? DisplayTone::progress
                 : DisplayTone::warning;
    case core::MetricQuality::stale:
      return DisplayTone::warning;
    case core::MetricQuality::invalid:
    case core::MetricQuality::unavailable:
      return DisplayTone::failure;
  }
  return DisplayTone::neutral;
}

struct MetricPresentation {
  const char* label;
  const char* unit;
  unsigned decimals;
};

[[nodiscard]] constexpr MetricPresentation metric_presentation(
    const core::CapabilityId capability) noexcept {
  switch (capability) {
    case core::CapabilityId::carbon_dioxide:
      return {"CO2", "ppm", 0U};
    case core::CapabilityId::equivalent_carbon_dioxide:
      return {"eCO2", "ppm", 0U};
    case core::CapabilityId::atmospheric_pressure:
      return {"PRESSURE", "hPa", 1U};
    case core::CapabilityId::absolute_humidity:
      return {"ABS HUMIDITY", "g/m3", 1U};
    case core::CapabilityId::formaldehyde:
      return {"HCHO", "ppb", 1U};
    case core::CapabilityId::pm_mass_concentration_1_0:
      return {"PM1.0", "ug/m3", 1U};
    case core::CapabilityId::pm_mass_concentration_4_0:
      return {"PM4.0", "ug/m3", 1U};
    case core::CapabilityId::pm_number_concentration_0_5:
      return {"NC0.5", "#/cm3", 1U};
    case core::CapabilityId::pm_number_concentration_1_0:
      return {"NC1.0", "#/cm3", 1U};
    case core::CapabilityId::pm_number_concentration_2_5:
      return {"NC2.5", "#/cm3", 1U};
    case core::CapabilityId::pm_number_concentration_4_0:
      return {"NC4.0", "#/cm3", 1U};
    case core::CapabilityId::pm_number_concentration_10:
      return {"NC10", "#/cm3", 1U};
    case core::CapabilityId::typical_particle_size:
      return {"PARTICLE SIZE", "um", 1U};
    case core::CapabilityId::pm_mass_concentration_2_5:
      return {"PM2.5", "ug/m3", 1U};
    case core::CapabilityId::pm_mass_concentration_10:
      return {"PM10", "ug/m3", 1U};
    case core::CapabilityId::voc_index:
      return {"VOC INDEX", "index", 0U};
    case core::CapabilityId::total_volatile_organic_compounds:
      return {"tVOC", "ppb", 0U};
    case core::CapabilityId::nox_index:
      return {"NOx INDEX", "index", 0U};
    case core::CapabilityId::temperature:
      return {"TEMP", "C", 1U};
    case core::CapabilityId::relative_humidity:
      return {"HUMIDITY", "%", 1U};
    default:
      return {"VALUE", "", 1U};
  }
}

}  // namespace enenra::presentation
