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
  output.fallback = choice.fallback;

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
    case core::CapabilityId::pm_mass_concentration_2_5:
    case core::CapabilityId::pm_mass_concentration_10:
      return {0.0F, 300.0F};
    case core::CapabilityId::voc_index:
    case core::CapabilityId::nox_index:
      return {0.0F, 500.0F};
    case core::CapabilityId::total_volatile_organic_compounds:
      return {0.0F, 1'000.0F};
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

void project_trend(const history::TrendHistoryService& service,
                   const history::TrendHistorySnapshot& snapshot,
                   const core::CapabilityId capability, const DisplayTone tone,
                   DisplayTrendSeries& output) noexcept {
  output = {};
  output.points.fill(DisplayTrendSeries::kGap);
  const std::size_t metric_index = trend_metric_index(capability);
  if (metric_index == history::kTrendMetricCount || snapshot.bucket_count == 0U) {
    return;
  }

  const std::size_t count = std::min(snapshot.bucket_count, output.points.size());
  const std::size_t first = snapshot.bucket_count - count;
  const TrendDomain domain = trend_domain(capability);
  std::size_t sample_count{};
  for (std::size_t point = 0U; point < count; ++point) {
    history::TrendBucket bucket{};
    if (service.read_bucket(snapshot, first + point, bucket) != history::TrendHistoryStatus::ok) {
      return;
    }
    const history::TrendMetricAggregate& aggregate = bucket.metrics[metric_index];
    if (!aggregate.has_samples) {
      continue;
    }
    output.points[point] = normalize_trend_value(aggregate.mean, domain);
    output.accuracy_limited =
        output.accuracy_limited || aggregate.worst_quality == core::MetricQuality::degraded;
    ++sample_count;
  }
  output.point_count = count;
  output.tone = output.accuracy_limited ? DisplayTone::warning : tone;
  output.visible = sample_count >= 2U;
}

void project_trends(const history::TrendHistoryService* const service,
                    const EnvironmentSummarySelection& selection,
                    DisplayMainView& output) noexcept {
  if (service == nullptr) {
    return;
  }
  const history::TrendHistorySnapshot snapshot = service->snapshot();
  if (snapshot.bucket_count == 0U) {
    return;
  }
  if (selection.co2.selected()) {
    project_trend(*service, snapshot, selection.co2.capability, output.cards[0].metrics[0].tone,
                  output.cards[0].trends[0]);
  }
  if (selection.pm2_5.selected()) {
    project_trend(*service, snapshot, selection.pm2_5.capability, output.cards[1].metrics[0].tone,
                  output.cards[1].trends[0]);
  }
  if (selection.pm10.selected()) {
    project_trend(*service, snapshot, selection.pm10.capability, output.cards[1].metrics[1].tone,
                  output.cards[1].trends[1]);
  }
  if (selection.voc.selected()) {
    project_trend(*service, snapshot, selection.voc.capability, output.cards[2].metrics[0].tone,
                  output.cards[2].trends[0]);
  }
  if (selection.nox.selected()) {
    project_trend(*service, snapshot, selection.nox.capability, output.cards[2].metrics[1].tone,
                  output.cards[2].trends[1]);
  }
}

[[nodiscard]] constexpr bool factor_matches(const DisplayCardId card,
                                            const core::FactorId factor) noexcept {
  switch (card) {
    case DisplayCardId::co2:
      return factor == core::FactorId::carbon_dioxide;
    case DisplayCardId::particulate:
      return factor == core::FactorId::pm2_5 || factor == core::FactorId::pm10;
    case DisplayCardId::gases:
      return factor == core::FactorId::voc_index || factor == core::FactorId::tvoc ||
             factor == core::FactorId::nox_index;
    case DisplayCardId::comfort:
      return factor == core::FactorId::temperature_high ||
             factor == core::FactorId::temperature_low || factor == core::FactorId::humidity_high ||
             factor == core::FactorId::humidity_low;
    case DisplayCardId::count:
      return false;
  }
  return false;
}

void apply_condition(DisplaySummaryCard& card, const core::ConditionResult& condition,
                     const core::FactorId dominant_factor) noexcept {
  if (!condition.has_level || !core::is_current(condition.quality)) {
    copy_text(card.condition, "WAITING");
    card.tone = quality_tone(nullptr);
    card.attention = false;
    return;
  }
  copy_text(card.condition, condition_text(condition.level));
  card.tone = condition_tone(condition.level);
  card.attention =
      condition.level != core::ConditionLevel::good && factor_matches(card.id, condition.factor);
  if (factor_matches(card.id, dominant_factor)) {
    card.attention = true;
  }
}

[[nodiscard]] const core::ConditionResult& gas_condition(
    const core::AttentionSnapshot& attention) noexcept {
  if (attention.nox.has_level && core::is_current(attention.nox.quality) &&
      (!attention.voc.has_level || !core::is_current(attention.voc.quality) ||
       attention.nox.level > attention.voc.level)) {
    return attention.nox;
  }
  return attention.voc;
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

void initialize_card(DisplaySummaryCard& card, const DisplayCardId id,
                     const char* const title) noexcept {
  card.id = id;
  copy_text(card.title, title);
}

}  // namespace

void DisplayMainProjector::project(const core::StationSnapshot* const snapshot,
                                   const core::MonotonicTimeMs now_ms,
                                   const history::TrendHistoryService* const history,
                                   DisplayMainView& output) noexcept {
  output = {};
  initialize_card(output.cards[0], DisplayCardId::co2, "CO2");
  initialize_card(output.cards[1], DisplayCardId::particulate, "PARTICLES");
  initialize_card(output.cards[2], DisplayCardId::gases, "GASES");
  initialize_card(output.cards[3], DisplayCardId::comfort, "COMFORT");

  if (snapshot == nullptr) {
    copy_text(output.overall, "STARTING");
    copy_text(output.factor, "WAITING FOR SENSOR DATA");
    copy_text(output.action, "Preparing the first complete reading.");
    output.overall_tone = DisplayTone::progress;
    return;
  }

  output.has_model = true;
  const EnvironmentSummarySelection selection = EnvironmentSummarySelector::select(*snapshot);
  DisplaySummaryCard& co2 = output.cards[0];
  DisplaySummaryCard& particulate = output.cards[1];
  DisplaySummaryCard& gases = output.cards[2];
  DisplaySummaryCard& comfort = output.cards[3];

  project_metric(selection.co2, now_ms, co2.metrics[0]);
  project_metric(selection.pm2_5, now_ms, particulate.metrics[0]);
  project_metric(selection.pm10, now_ms, particulate.metrics[1]);
  project_metric(selection.voc, now_ms, gases.metrics[0]);
  project_metric(selection.nox, now_ms, gases.metrics[1]);
  project_metric(selection.temperature, now_ms, comfort.metrics[0]);
  project_metric(selection.relative_humidity, now_ms, comfort.metrics[1]);

  if (selection.co2.fallback) {
    copy_text(co2.title, "eCO2");
  }

  co2.visible = selection.co2.selected();
  particulate.visible = selection.pm2_5.selected() || selection.pm10.selected();
  gases.visible = selection.voc.selected() || selection.nox.selected();
  comfort.visible = selection.temperature.selected() || selection.relative_humidity.selected();

  apply_condition(co2, snapshot->attention.co2, snapshot->attention.dominant_factor);
  apply_condition(particulate, snapshot->attention.particulate,
                  snapshot->attention.dominant_factor);
  apply_condition(gases, gas_condition(snapshot->attention), snapshot->attention.dominant_factor);
  apply_condition(comfort, snapshot->attention.comfort, snapshot->attention.dominant_factor);
  project_trends(history, selection, output);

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
