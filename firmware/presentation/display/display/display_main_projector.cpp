#include "enenra/presentation/display_main_projector.h"

#include <algorithm>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <string_view>

#include "enenra/presentation/environment_summary.h"

namespace enenra::presentation {
namespace {

template <std::size_t Capacity>
void copy_text(DisplayText<Capacity>& target, const std::string_view source) noexcept {
  static_assert(Capacity > 0U);
  const std::size_t length = std::min(source.size(), Capacity - 1U);
  std::copy_n(source.begin(), length, target.begin());
  target[length] = '\0';
}

template <std::size_t Capacity>
void format_text(DisplayText<Capacity>& target, const char* const format, ...) noexcept {
  va_list arguments;
  va_start(arguments, format);
  static_cast<void>(std::vsnprintf(target.data(), target.size(), format, arguments));
  va_end(arguments);
  target.back() = '\0';
}

[[nodiscard]] constexpr DisplayTone condition_tone(const core::ConditionLevel level) noexcept {
  switch (level) {
    case core::ConditionLevel::good:
      return DisplayTone::good;
    case core::ConditionLevel::fair:
      return DisplayTone::fair;
    case core::ConditionLevel::poor:
      return DisplayTone::poor;
    case core::ConditionLevel::very_poor:
      return DisplayTone::very_poor;
  }
  return DisplayTone::neutral;
}

[[nodiscard]] constexpr const char* condition_text(const core::ConditionLevel level) noexcept {
  switch (level) {
    case core::ConditionLevel::good:
      return "GOOD";
    case core::ConditionLevel::fair:
      return "FAIR";
    case core::ConditionLevel::poor:
      return "POOR";
    case core::ConditionLevel::very_poor:
      return "VERY POOR";
  }
  return "WAITING";
}

[[nodiscard]] DisplayTone quality_tone(const core::Metric* const metric) noexcept {
  if (metric == nullptr) {
    return DisplayTone::neutral;
  }
  switch (metric->quality) {
    case core::MetricQuality::valid:
      return DisplayTone::good;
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

[[nodiscard]] constexpr const char* quality_text(const core::Metric* const metric) noexcept {
  if (metric == nullptr) {
    return "WAITING";
  }
  switch (metric->quality) {
    case core::MetricQuality::valid:
      return "LIVE";
    case core::MetricQuality::degraded:
      if (metric->reason == core::QualityReason::warming_up ||
          metric->reason == core::QualityReason::warming_window) {
        return "WARMING";
      }
      if (metric->reason == core::QualityReason::accuracy_not_guaranteed) {
        return "LIMITED";
      }
      return "DEGRADED";
    case core::MetricQuality::stale:
      return "STALE";
    case core::MetricQuality::invalid:
      return "INVALID";
    case core::MetricQuality::unavailable:
      return "UNAVAILABLE";
  }
  return "WAITING";
}

[[nodiscard]] bool numeric_value(const core::Metric& metric, double& output) noexcept {
  if (!metric.has_value || !core::is_current(metric.quality)) {
    return false;
  }
  switch (metric.value.type) {
    case core::ValueType::float32:
      output = static_cast<double>(metric.value.float32_value);
      return std::isfinite(output);
    case core::ValueType::uint32:
      output = static_cast<double>(metric.value.uint32_value);
      return true;
    case core::ValueType::condition_level:
    case core::ValueType::factor_id:
    case core::ValueType::action_id:
      return false;
  }
  return false;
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

void format_age(const core::MonotonicTimeMs now_ms, const core::MonotonicTimeMs timestamp_ms,
                DisplayText<16>& output) noexcept {
  constexpr core::MonotonicTimeMs kSecondsPerMinute = 60U;
  constexpr core::MonotonicTimeMs kSecondsPerHour = 60U * kSecondsPerMinute;
  const core::MonotonicTimeMs age_seconds = core::monotonic_elapsed(now_ms, timestamp_ms) / 1'000U;
  if (age_seconds < kSecondsPerMinute) {
    format_text(output, "STALE %llus", static_cast<unsigned long long>(age_seconds));
  } else if (age_seconds < kSecondsPerHour) {
    format_text(output, "STALE %llum",
                static_cast<unsigned long long>(age_seconds / kSecondsPerMinute));
  } else {
    format_text(output, "STALE %lluh",
                static_cast<unsigned long long>(age_seconds / kSecondsPerHour));
  }
}

void project_metric(const SummaryMetricChoice& choice, const core::MonotonicTimeMs now_ms,
                    DisplayMetricLine& output) noexcept {
  output = {};
  if (!choice.selected()) {
    return;
  }
  const MetricPresentation presentation = metric_presentation(choice.capability);
  copy_text(output.label, presentation.label);
  copy_text(output.unit, presentation.unit);
  copy_text(output.state, quality_text(choice.metric));
  if (choice.metric != nullptr && choice.metric->quality == core::MetricQuality::stale) {
    format_age(now_ms, choice.metric->timestamp_ms, output.state);
  } else if (choice.fallback && choice.metric != nullptr &&
             core::is_current(choice.metric->quality)) {
    copy_text(output.state, "PROXY");
  }
  output.tone = quality_tone(choice.metric);
  output.visible = true;

  double value{};
  if (choice.metric == nullptr || !numeric_value(*choice.metric, value)) {
    copy_text(output.value, "--");
  } else if (presentation.decimals == 0U) {
    format_text(output.value, "%.0f", value);
  } else {
    format_text(output.value, "%.1f", value);
  }
}

struct TrendDomain {
  float minimum;
  float maximum;
};

[[nodiscard]] constexpr TrendDomain trend_domain(const core::CapabilityId capability) noexcept {
  switch (capability) {
    case core::CapabilityId::carbon_dioxide:
      return {400.0F, 2'000.0F};
    case core::CapabilityId::pm_mass_concentration_1_0:
    case core::CapabilityId::pm_mass_concentration_2_5:
    case core::CapabilityId::pm_mass_concentration_4_0:
    case core::CapabilityId::pm_mass_concentration_10:
      return {0.0F, 300.0F};
    case core::CapabilityId::voc_index:
    case core::CapabilityId::nox_index:
      return {0.0F, 500.0F};
    case core::CapabilityId::total_volatile_organic_compounds:
      return {0.0F, 1'000.0F};
    case core::CapabilityId::formaldehyde:
      return {0.0F, 100.0F};
    default:
      return {0.0F, 1.0F};
  }
}

[[nodiscard]] constexpr std::size_t trend_metric_index(
    const core::CapabilityId capability) noexcept {
  for (std::size_t index = 0U; index < history::kTrendCapabilities.size(); ++index) {
    if (history::kTrendCapabilities[index] == capability) {
      return index;
    }
  }
  return history::kTrendMetricCount;
}

[[nodiscard]] std::int16_t normalize_trend_value(const float value,
                                                 const TrendDomain domain) noexcept {
  if (!std::isfinite(value) || domain.maximum <= domain.minimum) {
    return DisplayTrendSeries::kGap;
  }
  const float normalized =
      std::clamp((value - domain.minimum) / (domain.maximum - domain.minimum), 0.0F, 1.0F);
  return static_cast<std::int16_t>(normalized * 1'000.0F);
}

struct TrendProjection {
  DisplayTrendSeries* output{};
  std::size_t metric_index{};
  TrendDomain domain{};
  std::size_t sample_count{};
};

void project_trends(const history::TrendHistoryService& service,
                    const EnvironmentSummarySelection& selection,
                    DisplayMainView& output) noexcept {
  std::array<TrendProjection, kSummaryMetricCapacity> projections{};
  std::array<std::size_t, static_cast<std::size_t>(MetricGroup::count)> lines{};
  std::size_t projection_count{};
  for (const auto& choice : selection.readings.values()) {
    const auto group = metric_presentation_descriptor(choice.capability).group;
    const auto line = lines[static_cast<std::size_t>(group)]++;
    if (group != MetricGroup::gases && group != MetricGroup::particles) {
      continue;
    }
    const auto metric_index = trend_metric_index(choice.capability);
    if (metric_index == history::kTrendMetricCount) {
      continue;
    }
    auto& trend = output.trends_for(group)[line];
    trend.points.fill(DisplayTrendSeries::kGap);
    trend.tone = output.metrics_for(group)[line].tone;
    projections[projection_count++] = {
        .output = &trend, .metric_index = metric_index, .domain = trend_domain(choice.capability)};
  }
  const auto snapshot = service.snapshot();
  if (projection_count == 0U || snapshot.bucket_count == 0U) {
    return;
  }
  const auto count = std::min(snapshot.bucket_count, DisplayTrendSeries::kPointCapacity);
  const auto first = snapshot.bucket_count - count;
  history::TrendBucket bucket{};
  // Read/copy each PSRAM bucket once for all lines, not once per selected pollutant.
  for (std::size_t point = 0U; point < count; ++point) {
    if (service.read_bucket(snapshot, first + point, bucket) != history::TrendHistoryStatus::ok) {
      return;
    }
    for (std::size_t index = 0U; index < projection_count; ++index) {
      auto& projection = projections[index];
      const auto& aggregate = bucket.metrics[projection.metric_index];
      if (!aggregate.has_samples) {
        continue;
      }
      auto& trend = *projection.output;
      trend.points[point] = normalize_trend_value(aggregate.mean, projection.domain);
      trend.accuracy_limited =
          trend.accuracy_limited || aggregate.worst_quality == core::MetricQuality::degraded;
      ++projection.sample_count;
    }
  }
  for (std::size_t index = 0U; index < projection_count; ++index) {
    auto& projection = projections[index];
    auto& trend = *projection.output;
    trend.point_count = count;
    if (trend.accuracy_limited) {
      trend.tone = DisplayTone::warning;
    }
    trend.visible = projection.sample_count >= 2U;
  }
}

[[nodiscard]] const char* group_title(const MetricGroup group) noexcept {
  switch (group) {
    case MetricGroup::gases:
      return "GASES";
    case MetricGroup::particles:
      return "PARTICLES";
    case MetricGroup::microclimate:
      return "MICROCLIMATE";
    case MetricGroup::auxiliary:
      return "OTHER";
    case MetricGroup::count:
      break;
  }
  return "OTHER";
}

[[nodiscard]] constexpr unsigned driver_state_rank(const core::DriverState state) noexcept {
  switch (state) {
    case core::DriverState::operational:
      return 0U;
    case core::DriverState::detected:
      return 1U;
    case core::DriverState::initializing:
      return 2U;
    case core::DriverState::degraded:
      return 3U;
    case core::DriverState::failed:
    case core::DriverState::unavailable:
      return 4U;
  }
  return 4U;
}

void project_hardware(const core::StationSnapshot& snapshot, DisplayMainView& output) noexcept {
  const core::StationDeviceSnapshot* worst{};
  unsigned worst_rank{};
  for (const core::StationDeviceSnapshot& device : snapshot.devices.values()) {
    const bool device_fault =
        device.health.device_status.available && device.health.device_status.fault_mask != 0U;
    const unsigned rank = device_fault ? 5U : driver_state_rank(device.health.state);
    if (rank > worst_rank) {
      worst = &device;
      worst_rank = rank;
    }
  }
  if (worst == nullptr || worst_rank < 3U) {
    return;
  }
  output.has_hardware_alert = true;
  const int model_length =
      static_cast<int>(std::min<std::size_t>(worst->identity.model.size(), 24U));
  if (worst->health.device_status.available && worst->health.device_status.fault_mask != 0U) {
    format_text(output.hardware, "! %.*s hardware fault", model_length,
                worst->identity.model.data());  // NOLINT(bugprone-suspicious-stringview-data-usage)
    return;
  }
  const std::string_view state = core::to_string(worst->health.state);
  format_text(output.hardware, "! %.*s %.*s", model_length,
              worst->identity.model.data(),  // NOLINT(bugprone-suspicious-stringview-data-usage)
              static_cast<int>(state.size()), state.data());
}

[[nodiscard]] constexpr const char* factor_text(const core::FactorId factor) noexcept {
  switch (factor) {
    case core::FactorId::none:
      return "NO DOMINANT FACTOR";
    case core::FactorId::pm2_5:
      return "PM2.5 HIGH";
    case core::FactorId::pm10:
      return "PM10 HIGH";
    case core::FactorId::formaldehyde:
      return "FORMALDEHYDE HIGH";
    case core::FactorId::carbon_dioxide:
      return "CO2 HIGH";
    case core::FactorId::nox_index:
      return "NOx HIGH";
    case core::FactorId::voc_index:
      return "VOC INDEX HIGH";
    case core::FactorId::tvoc:
      return "tVOC HIGH";
    case core::FactorId::humidity_high:
      return "HUMIDITY HIGH";
    case core::FactorId::humidity_low:
      return "HUMIDITY LOW";
    case core::FactorId::temperature_high:
      return "TEMPERATURE HIGH";
    case core::FactorId::temperature_low:
      return "TEMPERATURE LOW";
  }
  return "NO DOMINANT FACTOR";
}

void clear_view(DisplayMainView& output) noexcept {
  output.overall.fill('\0');
  output.factor.fill('\0');
  output.action.fill('\0');
  output.hardware.fill('\0');
  output.overall_tone = DisplayTone::neutral;
  output.has_model = false;
  output.has_hardware_alert = false;
  for (std::size_t index = 0; index < output.cards.size(); ++index) {
    auto& card = output.cards[index];
    card.group = static_cast<MetricGroup>(index);
    copy_text(card.title, group_title(card.group));
    card.condition.fill('\0');
    card.tone = DisplayTone::neutral;
    card.visible = false;
    card.attention = false;
  }
  for (auto& metric : output.metric_lines) {
    metric = {};
  }
  for (auto& trend : output.trend_series) {
    trend = {};
  }
}

}  // namespace

void DisplayMainProjector::project(const core::StationSnapshot* const snapshot,
                                   const core::MonotonicTimeMs now_ms,
                                   const history::TrendHistoryService* const history,
                                   DisplayMainView& output) noexcept {
  clear_view(output);

  if (snapshot == nullptr) {
    copy_text(output.overall, "STARTING");
    copy_text(output.factor, "WAITING FOR SENSOR DATA");
    copy_text(output.action, "Preparing the first complete reading.");
    output.overall_tone = DisplayTone::progress;
    return;
  }

  output.has_model = true;
  const auto selection = EnvironmentSummarySelector::select(*snapshot);
  std::array<std::size_t, static_cast<std::size_t>(MetricGroup::count)> counts{};
  std::array<const core::ConditionResult*, static_cast<std::size_t>(MetricGroup::count)>
      assessments{};
  for (const auto& choice : selection.readings.values()) {
    const auto group = metric_presentation_descriptor(choice.capability).group;
    const auto index = static_cast<std::size_t>(group);
    auto& card = output.cards[index];
    const auto line = counts[index]++;
    project_metric(choice, now_ms, output.metrics_for(group)[line]);
    card.visible = true;
    const auto* assessment = reading_assessment(snapshot->attention, choice.capability);
    if (assessment != nullptr && assessment->has_level && core::is_current(assessment->quality) &&
        choice.metric != nullptr && core::is_current(choice.metric->quality)) {
      if (assessments[index] == nullptr || assessment->level > assessments[index]->level) {
        assessments[index] = assessment;
      }
      card.attention =
          card.attention || (assessment->factor != core::FactorId::none &&
                             assessment->factor == snapshot->attention.dominant_factor);
    }
  }
  for (std::size_t index = 0; index < output.cards.size(); ++index) {
    if (assessments[index] != nullptr) {
      copy_text(output.cards[index].condition, condition_text(assessments[index]->level));
      output.cards[index].tone = condition_tone(assessments[index]->level);
    }
  }

  if (history != nullptr) {
    project_trends(*history, selection, output);
  }

  if (snapshot->attention.overall.has_level &&
      core::is_current(snapshot->attention.overall.quality)) {
    copy_text(output.overall, condition_text(snapshot->attention.overall.level));
    output.overall_tone = condition_tone(snapshot->attention.overall.level);
  } else {
    copy_text(output.overall, "UNAVAILABLE");
    output.overall_tone = DisplayTone::warning;
  }
  if (snapshot->attention.dominant_factor != core::FactorId::none) {
    copy_text(output.factor, factor_text(snapshot->attention.dominant_factor));
  }
  if (snapshot->attention.primary_action != core::ActionId::none) {
    copy_text(output.action, core::action_text(snapshot->attention.primary_action));
  }
  project_hardware(*snapshot, output);
}

}  // namespace enenra::presentation
