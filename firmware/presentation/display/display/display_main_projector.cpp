#include "enenra/presentation/display_main_projector.h"

#include <algorithm>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <string_view>

#include "display_metric_format.h"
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
      return "Good";
    case core::ConditionLevel::fair:
      return "Fair";
    case core::ConditionLevel::poor:
      return "Poor";
    case core::ConditionLevel::very_poor:
      return "Very poor";
  }
  return "Waiting";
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

[[nodiscard]] DisplayQualityMark quality_mark(const core::Metric* const metric) noexcept {
  if (metric == nullptr) {
    return DisplayQualityMark::unavailable;
  }
  switch (metric->quality) {
    case core::MetricQuality::valid:
      return DisplayQualityMark::none;
    case core::MetricQuality::degraded:
      return quality_tone(metric) == DisplayTone::progress ? DisplayQualityMark::warming
                                                           : DisplayQualityMark::limited;
    case core::MetricQuality::stale:
      return DisplayQualityMark::stale;
    case core::MetricQuality::invalid:
      return DisplayQualityMark::invalid;
    case core::MetricQuality::unavailable:
      return DisplayQualityMark::unavailable;
  }
  return DisplayQualityMark::none;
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
  switch (choice.capability) {
    case core::CapabilityId::voc_index:
      copy_text(output.label, "VOC");
      break;
    case core::CapabilityId::nox_index:
      copy_text(output.label, "NOx");
      break;
    default:
      copy_text(output.label, presentation.label);
      break;
  }
  copy_text(output.unit, presentation.unit);
  copy_text(output.state, quality_text(choice.metric));
  if (choice.metric != nullptr && choice.metric->quality == core::MetricQuality::stale) {
    format_age(now_ms, choice.metric->timestamp_ms, output.state);
  } else if (choice.fallback && choice.metric != nullptr &&
             choice.metric->quality == core::MetricQuality::valid) {
    copy_text(output.state, "PROXY");
  }
  output.tone = quality_tone(choice.metric);
  output.quality_mark = quality_mark(choice.metric);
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
};

[[nodiscard]] bool reuse_trend(const DisplayTrendSeries& previous,
                               DisplayTrendSeries& trend) noexcept {
  if (!previous.visible || previous.capability != trend.capability) {
    return false;
  }
  trend.points = previous.points;
  trend.accuracy_limited = previous.accuracy_limited;
  if (trend.accuracy_limited) {
    trend.tone = DisplayTone::warning;
  }
  return true;
}

void project_trends(const history::TrendHistoryService& service,
                    const EnvironmentSummarySelection& selection, DisplayMainView& output,
                    const DisplayMainView* same_history_view) noexcept {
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
    trend.capability = choice.capability;
    trend.tone = output.metrics_for(group)[line].tone;
    trend.visible = true;
    if (same_history_view != nullptr &&
        reuse_trend(same_history_view->trends_for(group)[line], trend)) {
      continue;
    }
    trend.points.fill(DisplayTrendSeries::kGap);
    projections[projection_count++] = {
        .output = &trend, .metric_index = metric_index, .domain = trend_domain(choice.capability)};
  }
  if (projection_count == 0U) {
    return;
  }
  const auto snapshot = service.snapshot();
  const auto count = std::min(snapshot.bucket_count, DisplayTrendSeries::kPointCapacity);
  const auto first = snapshot.bucket_count - count;
  const auto left_gap = DisplayTrendSeries::kPointCapacity - count;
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
      trend.points[left_gap + point] = normalize_trend_value(aggregate.mean, projection.domain);
      if (aggregate.worst_quality == core::MetricQuality::degraded) {
        trend.accuracy_limited = true;
        trend.tone = DisplayTone::warning;
      }
    }
  }
}

[[nodiscard]] const char* group_title(const MetricGroup group) noexcept {
  switch (group) {
    case MetricGroup::gases:
      return "Gases";
    case MetricGroup::particles:
      return "Particles";
    case MetricGroup::microclimate:
      return "Microclimate";
    case MetricGroup::auxiliary:
      return "Other";
    case MetricGroup::count:
      break;
  }
  return "Other";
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
      return "";
    case core::FactorId::pm2_5:
      return "High PM2.5";
    case core::FactorId::pm10:
      return "High PM10";
    case core::FactorId::formaldehyde:
      return "High formaldehyde";
    case core::FactorId::carbon_dioxide:
      return "High CO2";
    case core::FactorId::nox_index:
      return "High NOx";
    case core::FactorId::voc_index:
      return "High VOC index";
    case core::FactorId::tvoc:
      return "High tVOC";
    case core::FactorId::humidity_high:
      return "High humidity";
    case core::FactorId::humidity_low:
      return "Low humidity";
    case core::FactorId::temperature_high:
      return "High temperature";
    case core::FactorId::temperature_low:
      return "Low temperature";
  }
  return "";
}

// Panel copy fits the two-line alert. Conditional ventilation stays visible for each such action.
[[nodiscard]] constexpr std::string_view panel_action(const core::ActionId action) noexcept {
  using core::ActionId;
  switch (action) {
    case ActionId::none:
      return {};
    case ActionId::improve_ventilation_if_outdoor_air_allows:
      return "Air out if outdoor\nair is OK.";
    case ActionId::reduce_particle_sources:
      return "Cut particle sources.";
    case ActionId::reduce_voc_sources_and_ventilate_if_outdoor_air_allows:
    case ActionId::reduce_combustion_sources_and_ventilate_if_outdoor_air_allows:
    case ActionId::reduce_formaldehyde_sources_and_ventilate_if_outdoor_air_allows:
      return "Cut sources. Air out\nif outdoor air is OK.";
    case ActionId::warm_room:
      return "Warm the room.";
    case ActionId::cool_room:
      return "Cool the room.";
    case ActionId::increase_humidity_cautiously:
      return "Humidify carefully.\nAvoid condensation.";
    case ActionId::reduce_humidity:
      return "Dry the air. Find\nmoisture sources.";
  }
  return {};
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
                                   DisplayMainView& output,
                                   const DisplayMainView* const same_history_view) noexcept {
  clear_view(output);

  if (snapshot == nullptr) {
    copy_text(output.overall, "Starting");
    copy_text(output.factor, "Waiting for data");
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
    auto& metric = output.metrics_for(group)[line];
    project_metric(choice, now_ms, metric);
    card.visible = true;
    const auto* assessment = reading_assessment(snapshot->attention, choice.capability);
    if (assessment != nullptr && assessment->has_level && core::is_current(assessment->quality) &&
        choice.metric != nullptr && core::is_current(choice.metric->quality)) {
      if (assessments[index] == nullptr || assessment->level > assessments[index]->level) {
        assessments[index] = assessment;
      }
      metric.attention = assessment->factor != core::FactorId::none &&
                         assessment->factor == snapshot->attention.dominant_factor;
      if (metric.quality_mark == DisplayQualityMark::none &&
          (assessment->reason == core::QualityReason::warming_up ||
           assessment->reason == core::QualityReason::warming_window)) {
        metric.quality_mark = DisplayQualityMark::warming;
        metric.tone = DisplayTone::progress;
      }
    }
  }
  for (std::size_t index = 0; index < output.cards.size(); ++index) {
    if (assessments[index] != nullptr) {
      copy_text(output.cards[index].condition, condition_text(assessments[index]->level));
      output.cards[index].tone = condition_tone(assessments[index]->level);
    }
  }

  if (history != nullptr) {
    project_trends(*history, selection, output, same_history_view);
  }

  if (snapshot->attention.overall.has_level &&
      core::is_current(snapshot->attention.overall.quality)) {
    copy_text(output.overall, condition_text(snapshot->attention.overall.level));
    output.overall_tone = condition_tone(snapshot->attention.overall.level);
  } else {
    copy_text(output.overall, "Unavailable");
    output.overall_tone = DisplayTone::warning;
  }
  if (snapshot->attention.dominant_factor != core::FactorId::none) {
    copy_text(output.factor, factor_text(snapshot->attention.dominant_factor));
  }
  if (snapshot->attention.primary_action != core::ActionId::none) {
    copy_text(output.action, panel_action(snapshot->attention.primary_action));
  }
  project_hardware(*snapshot, output);
}

}  // namespace enenra::presentation
