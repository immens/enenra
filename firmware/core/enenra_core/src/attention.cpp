#include "enenra/core/attention.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>

namespace enenra::core {
namespace {

constexpr MonotonicTimeMs kWorseningDwellMs = 30'000;
constexpr MonotonicTimeMs kRecoveryDwellMs = 120'000;
constexpr MonotonicTimeMs kParticulateFreshnessMs = 3'000;
constexpr auto kRequiredInputs = std::to_array<CapabilityId>(
    {CapabilityId::carbon_dioxide, CapabilityId::temperature, CapabilityId::relative_humidity});
constexpr auto kOptionalInputs = std::to_array<CapabilityId>(
    {CapabilityId::total_volatile_organic_compounds, CapabilityId::pm_mass_concentration_2_5,
     CapabilityId::pm_mass_concentration_10});
constexpr auto kOutputs = std::to_array<CapabilityId>(
    {CapabilityId::co2_condition, CapabilityId::particulate_condition, CapabilityId::voc_condition,
     CapabilityId::comfort_condition, CapabilityId::overall_attention,
     CapabilityId::dominant_factor, CapabilityId::primary_action});
constexpr EvaluatorDescriptor kDescriptor{
    .evaluator_id = AttentionEvaluator::kProfileId,
    .required_inputs = kRequiredInputs,
    .optional_inputs = kOptionalInputs,
    .outputs = kOutputs,
    .trigger = EvaluatorTrigger::input_update,
};

[[nodiscard]] bool is_worse(const ConditionLevel left, const ConditionLevel right) noexcept {
  return static_cast<std::uint8_t>(left) > static_cast<std::uint8_t>(right);
}

[[nodiscard]] int factor_rank(const FactorId factor) noexcept {
  switch (factor) {
    case FactorId::pm2_5:
      return 0;
    case FactorId::pm10:
      return 1;
    case FactorId::carbon_dioxide:
      return 2;
    case FactorId::tvoc:
      return 3;
    case FactorId::humidity_high:
      return 4;
    case FactorId::humidity_low:
      return 5;
    case FactorId::temperature_high:
      return 6;
    case FactorId::temperature_low:
      return 7;
    case FactorId::none:
      return 8;
  }
  return 8;
}

struct ConditionSummary {
  const ConditionResult* dominant{};
  CapabilityMask contributors{};
  bool missing_enabled_domain{};
  bool degraded_input{};
};

[[nodiscard]] ConditionSummary summarize_conditions(
    const std::array<const ConditionResult*, 4>& conditions) noexcept {
  ConditionSummary summary{};
  for (const ConditionResult* const condition : conditions) {
    if (condition == nullptr) {
      continue;
    }
    summary.contributors |= condition->contributor_mask;
    if (!is_current(condition->quality) || !condition->has_level) {
      summary.missing_enabled_domain = true;
      continue;
    }
    summary.degraded_input =
        summary.degraded_input || condition->quality == MetricQuality::degraded;
    if (summary.dominant == nullptr || is_worse(condition->level, summary.dominant->level) ||
        (condition->level == summary.dominant->level &&
         factor_rank(condition->factor) < factor_rank(summary.dominant->factor))) {
      summary.dominant = condition;
    }
  }
  return summary;
}

[[nodiscard]] ConditionResult overall_condition(const ConditionSummary& summary) noexcept {
  if (summary.dominant == nullptr) {
    return {
        .quality = MetricQuality::unavailable,
        .reason = QualityReason::no_current_input,
        .contributor_mask = summary.contributors,
        .has_level = false,
    };
  }

  ConditionResult overall = *summary.dominant;
  overall.contributor_mask = summary.contributors;
  if (summary.missing_enabled_domain) {
    overall.quality = MetricQuality::degraded;
    overall.reason = QualityReason::input_unavailable;
  } else if (summary.degraded_input) {
    overall.quality = MetricQuality::degraded;
    overall.reason = QualityReason::input_degraded;
  } else {
    overall.quality = MetricQuality::valid;
    overall.reason = QualityReason::none;
  }
  return overall;
}

struct ObservedCondition {
  ConditionLevel level;
  FactorId factor;
};

[[nodiscard]] ObservedCondition classify_co2(const float value) noexcept {
  if (value <= 800.0F) {
    return {ConditionLevel::good, FactorId::carbon_dioxide};
  }
  if (value <= 1'000.0F) {
    return {ConditionLevel::fair, FactorId::carbon_dioxide};
  }
  if (value <= 1'500.0F) {
    return {ConditionLevel::poor, FactorId::carbon_dioxide};
  }
  return {ConditionLevel::very_poor, FactorId::carbon_dioxide};
}

[[nodiscard]] ObservedCondition classify_voc(const std::uint32_t value) noexcept {
  if (value <= 200U) {
    return {ConditionLevel::good, FactorId::tvoc};
  }
  if (value <= 600U) {
    return {ConditionLevel::fair, FactorId::tvoc};
  }
  if (value <= 2'000U) {
    return {ConditionLevel::poor, FactorId::tvoc};
  }
  return {ConditionLevel::very_poor, FactorId::tvoc};
}

[[nodiscard]] ObservedCondition classify_pm2_5(const float value) noexcept {
  if (value <= 15.0F) {
    return {ConditionLevel::good, FactorId::pm2_5};
  }
  if (value <= 37.5F) {
    return {ConditionLevel::fair, FactorId::pm2_5};
  }
  if (value <= 50.0F) {
    return {ConditionLevel::poor, FactorId::pm2_5};
  }
  return {ConditionLevel::very_poor, FactorId::pm2_5};
}

[[nodiscard]] ObservedCondition classify_pm10(const float value) noexcept {
  if (value <= 45.0F) {
    return {ConditionLevel::good, FactorId::pm10};
  }
  if (value <= 75.0F) {
    return {ConditionLevel::fair, FactorId::pm10};
  }
  if (value <= 100.0F) {
    return {ConditionLevel::poor, FactorId::pm10};
  }
  return {ConditionLevel::very_poor, FactorId::pm10};
}

[[nodiscard]] ObservedCondition classify_temperature(const float value) noexcept {
  if (value < 12.0F) {
    return {ConditionLevel::very_poor, FactorId::temperature_low};
  }
  if (value < 16.0F) {
    return {ConditionLevel::poor, FactorId::temperature_low};
  }
  if (value < 18.0F) {
    return {ConditionLevel::fair, FactorId::temperature_low};
  }
  if (value <= 24.0F) {
    return {ConditionLevel::good, FactorId::none};
  }
  if (value <= 27.0F) {
    return {ConditionLevel::fair, FactorId::temperature_high};
  }
  if (value <= 30.0F) {
    return {ConditionLevel::poor, FactorId::temperature_high};
  }
  return {ConditionLevel::very_poor, FactorId::temperature_high};
}

[[nodiscard]] ObservedCondition classify_humidity(const float value) noexcept {
  if (value < 20.0F) {
    return {ConditionLevel::very_poor, FactorId::humidity_low};
  }
  if (value < 25.0F) {
    return {ConditionLevel::poor, FactorId::humidity_low};
  }
  if (value < 30.0F) {
    return {ConditionLevel::fair, FactorId::humidity_low};
  }
  if (value <= 50.0F) {
    return {ConditionLevel::good, FactorId::none};
  }
  if (value <= 60.0F) {
    return {ConditionLevel::fair, FactorId::humidity_high};
  }
  if (value <= 70.0F) {
    return {ConditionLevel::poor, FactorId::humidity_high};
  }
  return {ConditionLevel::very_poor, FactorId::humidity_high};
}

[[nodiscard]] bool co2_recovery_ready(const float value, const ConditionLevel candidate) noexcept {
  switch (candidate) {
    case ConditionLevel::good:
      return value <= 750.0F;
    case ConditionLevel::fair:
      return value <= 950.0F;
    case ConditionLevel::poor:
      return value <= 1'450.0F;
    case ConditionLevel::very_poor:
      return true;
  }
  return false;
}

[[nodiscard]] bool voc_recovery_ready(const std::uint32_t value,
                                      const ConditionLevel candidate) noexcept {
  switch (candidate) {
    case ConditionLevel::good:
      return value <= 150U;
    case ConditionLevel::fair:
      return value <= 550U;
    case ConditionLevel::poor:
      return value <= 1'950U;
    case ConditionLevel::very_poor:
      return true;
  }
  return false;
}

struct LowRecoveryBoundaries {
  float poor;
  float fair;
  float good;
};

[[nodiscard]] bool low_recovery_ready(const float value, const ConditionLevel candidate,
                                      const float margin,
                                      const LowRecoveryBoundaries boundaries) noexcept {
  switch (candidate) {
    case ConditionLevel::good:
      return value >= boundaries.good + margin;
    case ConditionLevel::fair:
      return value >= boundaries.fair + margin;
    case ConditionLevel::poor:
      return value >= boundaries.poor + margin;
    case ConditionLevel::very_poor:
      return true;
  }
  return false;
}

struct HighRecoveryBoundaries {
  float good;
  float fair;
  float poor;
};

[[nodiscard]] bool high_recovery_ready(const float value, const ConditionLevel candidate,
                                       const float margin,
                                       const HighRecoveryBoundaries boundaries) noexcept {
  switch (candidate) {
    case ConditionLevel::good:
      return value <= boundaries.good - margin;
    case ConditionLevel::fair:
      return value <= boundaries.fair - margin;
    case ConditionLevel::poor:
      return value <= boundaries.poor - margin;
    case ConditionLevel::very_poor:
      return true;
  }
  return false;
}

[[nodiscard]] QualityReason normalized_reason(const Metric& metric) noexcept {
  if (metric.quality == MetricQuality::valid) {
    return QualityReason::none;
  }
  if (metric.reason != QualityReason::none) {
    return metric.reason;
  }
  switch (metric.quality) {
    case MetricQuality::degraded:
      return QualityReason::input_degraded;
    case MetricQuality::stale:
      return QualityReason::input_stale;
    case MetricQuality::invalid:
      return QualityReason::input_invalid;
    case MetricQuality::unavailable:
      return QualityReason::input_unavailable;
    case MetricQuality::valid:
      return QualityReason::none;
  }
  return QualityReason::input_unavailable;
}

[[nodiscard]] Metric derived_condition_metric(const CapabilityId capability,
                                              const ConditionResult& condition,
                                              const MonotonicTimeMs now_ms) noexcept {
  return Metric{
      .capability = capability,
      .value = MetricValue::from_condition(condition.level),
      .timestamp_ms = now_ms,
      .quality = condition.quality,
      .reason = condition.reason,
      .kind = MetricKind::derived,
      .provenance = {AttentionEvaluator::kProfileId, 0, condition.contributor_mask},
      .has_value = condition.has_level,
  };
}

[[nodiscard]] ActionId action_for_factor(const FactorId factor) noexcept {
  switch (factor) {
    case FactorId::carbon_dioxide:
      return ActionId::improve_ventilation_if_outdoor_air_allows;
    case FactorId::pm2_5:
    case FactorId::pm10:
      return ActionId::reduce_particle_sources;
    case FactorId::tvoc:
      return ActionId::reduce_voc_sources_and_ventilate_if_outdoor_air_allows;
    case FactorId::temperature_low:
      return ActionId::warm_room;
    case FactorId::temperature_high:
      return ActionId::cool_room;
    case FactorId::humidity_low:
      return ActionId::increase_humidity_cautiously;
    case FactorId::humidity_high:
      return ActionId::reduce_humidity;
    case FactorId::none:
      return ActionId::none;
  }
  return ActionId::none;
}

}  // namespace

ConditionResult AttentionEvaluator::non_current_result(HysteresisTracker& tracker,
                                                       const Metric& metric,
                                                       const CapabilityId contributor) noexcept {
  tracker.suspend();
  const bool stale_with_history = metric.quality == MetricQuality::stale && tracker.has_committed();
  return ConditionResult{
      .level = stale_with_history ? tracker.committed().level : ConditionLevel::good,
      .factor = stale_with_history ? tracker.committed().factor : FactorId::none,
      .quality = metric.quality,
      .reason = normalized_reason(metric),
      .contributor_mask = capability_bit(contributor),
      .has_level = stale_with_history,
  };
}

AttentionEvaluator::ClassifiedValue AttentionEvaluator::HysteresisTracker::update(
    const ClassifiedValue observed, const bool recovery_ready,
    const MonotonicTimeMs now_ms) noexcept {
  if (!active_ || !has_committed_) {
    committed_ = observed;
    has_committed_ = true;
    active_ = true;
    has_candidate_ = false;
    return committed_;
  }

  if (observed.level == committed_.level && observed.factor == committed_.factor) {
    has_candidate_ = false;
    return committed_;
  }

  const bool worsening = is_worse(observed.level, committed_.level);
  const bool improving = is_worse(committed_.level, observed.level);
  if (improving && !recovery_ready) {
    has_candidate_ = false;
    return committed_;
  }
  if (!worsening && !improving) {
    committed_ = observed;
    has_candidate_ = false;
    return committed_;
  }

  if (!has_candidate_ || candidate_.level != observed.level ||
      candidate_.factor != observed.factor) {
    candidate_ = observed;
    candidate_since_ms_ = now_ms;
    has_candidate_ = true;
    return committed_;
  }

  const MonotonicTimeMs required_dwell = worsening ? kWorseningDwellMs : kRecoveryDwellMs;
  if (now_ms >= candidate_since_ms_ && now_ms - candidate_since_ms_ >= required_dwell) {
    committed_ = candidate_;
    has_candidate_ = false;
  }
  return committed_;
}

void AttentionEvaluator::HysteresisTracker::suspend() noexcept {
  active_ = false;
  has_candidate_ = false;
}

void AttentionEvaluator::HysteresisTracker::reset() noexcept {
  committed_ = {};
  candidate_ = {};
  candidate_since_ms_ = 0;
  has_committed_ = false;
  active_ = false;
  has_candidate_ = false;
}

AttentionEvaluator::ParticulateWindow::Result AttentionEvaluator::ParticulateWindow::update(
    const Metric& metric) noexcept {
  if (has_sample_ && metric.timestamp_ms == last_sample_timestamp_ms_) {
    return {
        .mean = populated_bucket_count_ == 0
                    ? 0.0F
                    : bucket_mean_sum_ / static_cast<float>(populated_bucket_count_),
        .ready = last_second_ >= first_second_ && last_second_ - first_second_ + 1U >= kBucketCount,
    };
  }
  if (has_sample_ && (metric.timestamp_ms < last_sample_timestamp_ms_ ||
                      monotonic_elapsed(metric.timestamp_ms, last_sample_timestamp_ms_) >
                          kParticulateFreshnessMs)) {
    reset();
  }

  const MonotonicTimeMs second = metric.timestamp_ms / 1'000U;
  if (!has_sample_) {
    first_second_ = second;
    last_second_ = second;
    has_sample_ = true;
  } else if (second < last_second_) {
    reset();
    first_second_ = second;
    last_second_ = second;
    has_sample_ = true;
  } else if (second > last_second_) {
    for (MonotonicTimeMs clear_second = last_second_ + 1U; clear_second <= second; ++clear_second) {
      Bucket& expired = buckets_[static_cast<std::size_t>(clear_second % kBucketCount)];
      if (expired.count != 0U) {
        bucket_mean_sum_ -= expired.sum / static_cast<float>(expired.count);
        --populated_bucket_count_;
        expired = {};
      }
    }
    last_second_ = second;
  }

  Bucket& bucket = buckets_[static_cast<std::size_t>(second % kBucketCount)];
  if (bucket.count != 0U) {
    bucket_mean_sum_ -= bucket.sum / static_cast<float>(bucket.count);
  } else {
    ++populated_bucket_count_;
  }
  if (bucket.count != std::numeric_limits<std::uint16_t>::max()) {
    bucket.sum += metric.value.float32_value;
    ++bucket.count;
  }
  bucket_mean_sum_ += bucket.sum / static_cast<float>(bucket.count);
  last_sample_timestamp_ms_ = metric.timestamp_ms;

  return {
      .mean = bucket_mean_sum_ / static_cast<float>(populated_bucket_count_),
      .ready = last_second_ >= first_second_ && last_second_ - first_second_ + 1U >= kBucketCount,
  };
}

void AttentionEvaluator::ParticulateWindow::reset() noexcept {
  buckets_ = {};
  bucket_mean_sum_ = 0.0F;
  first_second_ = 0;
  last_second_ = 0;
  last_sample_timestamp_ms_ = 0;
  populated_bucket_count_ = 0;
  has_sample_ = false;
}

AttentionSnapshot AttentionEvaluator::evaluate(const AttentionInputs& inputs,
                                               const MonotonicTimeMs now_ms) noexcept {
  evaluate_in_place(inputs, now_ms);
  return last_snapshot_;
}

void AttentionEvaluator::evaluate_in_place(const AttentionInputs& inputs,
                                           const MonotonicTimeMs now_ms) noexcept {
  AttentionSnapshot& snapshot = last_snapshot_;
  snapshot = {};
  snapshot.evaluated_at_ms = now_ms;
  snapshot.co2 = profile_.co2_enabled ? evaluate_co2(inputs.carbon_dioxide, now_ms)
                                      : ConditionResult{.quality = MetricQuality::unavailable,
                                                        .reason = QualityReason::input_unavailable};
  snapshot.particulate = profile_.particulate_enabled
                             ? evaluate_particulate(inputs, now_ms)
                             : ConditionResult{.quality = MetricQuality::unavailable,
                                               .reason = QualityReason::input_unavailable};
  snapshot.voc = profile_.voc_enabled
                     ? evaluate_voc(inputs.total_volatile_organic_compounds, now_ms)
                     : ConditionResult{.quality = MetricQuality::unavailable,
                                       .reason = QualityReason::input_unavailable};
  snapshot.comfort = profile_.comfort_enabled
                         ? evaluate_comfort(inputs, now_ms)
                         : ConditionResult{.quality = MetricQuality::unavailable,
                                           .reason = QualityReason::input_unavailable};

  const std::array<const ConditionResult*, 4> enabled_conditions{
      profile_.co2_enabled ? &snapshot.co2 : nullptr,
      profile_.particulate_enabled ? &snapshot.particulate : nullptr,
      profile_.voc_enabled ? &snapshot.voc : nullptr,
      profile_.comfort_enabled ? &snapshot.comfort : nullptr,
  };
  const ConditionSummary summary = summarize_conditions(enabled_conditions);
  snapshot.overall = overall_condition(summary);

  snapshot.dominant_factor =
      snapshot.overall.has_level && snapshot.overall.level != ConditionLevel::good
          ? snapshot.overall.factor
          : FactorId::none;
  snapshot.primary_action =
      snapshot.overall.has_level && snapshot.overall.level != ConditionLevel::good
          ? action_for_factor(snapshot.dominant_factor)
          : ActionId::none;

  static_cast<void>(snapshot.derived_metrics.push_back(
      derived_condition_metric(CapabilityId::co2_condition, snapshot.co2, now_ms)));
  static_cast<void>(snapshot.derived_metrics.push_back(
      derived_condition_metric(CapabilityId::particulate_condition, snapshot.particulate, now_ms)));
  static_cast<void>(snapshot.derived_metrics.push_back(
      derived_condition_metric(CapabilityId::voc_condition, snapshot.voc, now_ms)));
  static_cast<void>(snapshot.derived_metrics.push_back(
      derived_condition_metric(CapabilityId::comfort_condition, snapshot.comfort, now_ms)));
  static_cast<void>(snapshot.derived_metrics.push_back(
      derived_condition_metric(CapabilityId::overall_attention, snapshot.overall, now_ms)));
  static_cast<void>(snapshot.derived_metrics.push_back(Metric{
      .capability = CapabilityId::dominant_factor,
      .value = MetricValue::from_factor(snapshot.dominant_factor),
      .timestamp_ms = now_ms,
      .quality = snapshot.overall.quality,
      .reason = snapshot.overall.reason,
      .kind = MetricKind::derived,
      .provenance = {kProfileId, 0, summary.contributors},
      .has_value = snapshot.overall.has_level,
  }));
  static_cast<void>(snapshot.derived_metrics.push_back(Metric{
      .capability = CapabilityId::primary_action,
      .value = MetricValue::from_action(snapshot.primary_action),
      .timestamp_ms = now_ms,
      .quality = snapshot.overall.quality,
      .reason = snapshot.overall.reason,
      .kind = MetricKind::derived,
      .provenance = {kProfileId, 0, summary.contributors},
      .has_value = snapshot.overall.has_level,
  }));
}

const EvaluatorDescriptor& AttentionEvaluator::descriptor() const noexcept { return kDescriptor; }

EvaluationStatus AttentionEvaluator::evaluate(
    const std::span<const Metric> inputs, const MonotonicTimeMs now_ms,
    BoundedVector<Metric, kMaximumEvaluatorOutputs>& outputs) noexcept {
  AttentionInputs attention_inputs{};
  attention_inputs.pm2_5.capability = CapabilityId::pm_mass_concentration_2_5;
  attention_inputs.pm2_5.quality = MetricQuality::unavailable;
  attention_inputs.pm2_5.reason = QualityReason::input_unavailable;
  attention_inputs.pm2_5.kind = MetricKind::canonical;
  attention_inputs.pm10.capability = CapabilityId::pm_mass_concentration_10;
  attention_inputs.pm10.quality = MetricQuality::unavailable;
  attention_inputs.pm10.reason = QualityReason::input_unavailable;
  attention_inputs.pm10.kind = MetricKind::canonical;
  bool has_co2 = false;
  bool has_voc = false;
  bool has_temperature = false;
  bool has_humidity = false;
  bool has_pm2_5 = false;
  bool has_pm10 = false;
  for (const Metric& metric : inputs) {
    switch (metric.capability) {
      case CapabilityId::carbon_dioxide:
        attention_inputs.carbon_dioxide = metric;
        has_co2 = true;
        break;
      case CapabilityId::total_volatile_organic_compounds:
        attention_inputs.total_volatile_organic_compounds = metric;
        has_voc = true;
        break;
      case CapabilityId::temperature:
        attention_inputs.temperature = metric;
        has_temperature = true;
        break;
      case CapabilityId::relative_humidity:
        attention_inputs.relative_humidity = metric;
        has_humidity = true;
        break;
      case CapabilityId::pm_mass_concentration_2_5:
        attention_inputs.pm2_5 = metric;
        has_pm2_5 = true;
        break;
      case CapabilityId::pm_mass_concentration_10:
        attention_inputs.pm10 = metric;
        has_pm10 = true;
        break;
      default:
        break;
    }
  }
  if (!has_co2 || !has_temperature || !has_humidity || (profile_.voc_enabled && !has_voc) ||
      (profile_.particulate_enabled && !has_pm2_5 && !has_pm10)) {
    return EvaluationStatus::missing_input;
  }

  evaluate_in_place(attention_inputs, now_ms);
  outputs.clear();
  for (const Metric& metric : last_snapshot_.derived_metrics.values()) {
    if (!outputs.push_back(metric)) {
      return EvaluationStatus::capacity_exceeded;
    }
  }
  return EvaluationStatus::ok;
}

void AttentionEvaluator::configure(const AttentionProfile profile) noexcept {
  profile_ = profile;
  reset_state();
}

void AttentionEvaluator::reset_state() noexcept {
  co2_tracker_.reset();
  pm2_5_tracker_.reset();
  pm10_tracker_.reset();
  voc_tracker_.reset();
  temperature_tracker_.reset();
  humidity_tracker_.reset();
  pm2_5_window_.reset();
  pm10_window_.reset();
  last_snapshot_ = {};
}

ConditionResult AttentionEvaluator::evaluate_voc(const Metric& metric,
                                                 const MonotonicTimeMs now_ms) noexcept {
  constexpr CapabilityId kCapability = CapabilityId::total_volatile_organic_compounds;
  if (metric.capability != kCapability) {
    voc_tracker_.suspend();
    return ConditionResult{
        .quality = MetricQuality::invalid,
        .reason = QualityReason::input_invalid,
        .contributor_mask = capability_bit(kCapability),
        .has_level = false,
    };
  }
  if (!is_current(metric.quality)) {
    return non_current_result(voc_tracker_, metric, kCapability);
  }
  if (!metric.has_value || metric.value.type != ValueType::uint32) {
    voc_tracker_.suspend();
    return ConditionResult{
        .quality = MetricQuality::invalid,
        .reason = QualityReason::input_invalid,
        .contributor_mask = capability_bit(kCapability),
        .has_level = false,
    };
  }

  const std::uint32_t value = metric.value.uint32_value;
  const ObservedCondition classified = classify_voc(value);
  const ClassifiedValue observed{classified.level, classified.factor};
  const ClassifiedValue committed =
      voc_tracker_.update(observed, voc_recovery_ready(value, observed.level), now_ms);
  return ConditionResult{
      .level = committed.level,
      .factor = committed.factor,
      .quality = metric.quality,
      .reason = normalized_reason(metric),
      .contributor_mask = capability_bit(kCapability),
      .has_level = true,
  };
}

ConditionResult AttentionEvaluator::evaluate_particulate_metric(
    const Metric& metric, const CapabilityId capability, const FactorId factor,
    const float recovery_margin, ParticulateWindow& window, HysteresisTracker& tracker,
    const MonotonicTimeMs now_ms) noexcept {
  if (metric.capability != capability) {
    tracker.suspend();
    return ConditionResult{
        .quality = MetricQuality::invalid,
        .reason = QualityReason::input_invalid,
        .contributor_mask = capability_bit(capability),
        .has_level = false,
    };
  }
  if (!is_current(metric.quality)) {
    return non_current_result(tracker, metric, capability);
  }
  if (!metric.has_value || metric.value.type != ValueType::float32) {
    tracker.suspend();
    return ConditionResult{
        .quality = MetricQuality::invalid,
        .reason = QualityReason::input_invalid,
        .contributor_mask = capability_bit(capability),
        .has_level = false,
    };
  }

  const ParticulateWindow::Result window_result = window.update(metric);
  const ObservedCondition classified = factor == FactorId::pm2_5
                                           ? classify_pm2_5(window_result.mean)
                                           : classify_pm10(window_result.mean);
  const ClassifiedValue observed{classified.level, classified.factor};
  bool recovery_ready = true;
  if (tracker.has_committed() && is_worse(tracker.committed().level, observed.level)) {
    recovery_ready = factor == FactorId::pm2_5
                         ? high_recovery_ready(window_result.mean, observed.level, recovery_margin,
                                               {.good = 15.0F, .fair = 37.5F, .poor = 50.0F})
                         : high_recovery_ready(window_result.mean, observed.level, recovery_margin,
                                               {.good = 45.0F, .fair = 75.0F, .poor = 100.0F});
  }
  const ClassifiedValue committed = tracker.update(observed, recovery_ready, now_ms);
  return ConditionResult{
      .level = committed.level,
      .factor = committed.factor,
      .quality = window_result.ready ? metric.quality : MetricQuality::degraded,
      .reason = window_result.ready ? normalized_reason(metric) : QualityReason::warming_window,
      .contributor_mask = capability_bit(capability),
      .has_level = true,
  };
}

ConditionResult AttentionEvaluator::evaluate_particulate(const AttentionInputs& inputs,
                                                         const MonotonicTimeMs now_ms) noexcept {
  const ConditionResult pm2_5 =
      evaluate_particulate_metric(inputs.pm2_5, CapabilityId::pm_mass_concentration_2_5,
                                  FactorId::pm2_5, 2.0F, pm2_5_window_, pm2_5_tracker_, now_ms);
  const ConditionResult pm10 =
      evaluate_particulate_metric(inputs.pm10, CapabilityId::pm_mass_concentration_10,
                                  FactorId::pm10, 5.0F, pm10_window_, pm10_tracker_, now_ms);
  const bool pm2_5_current = is_current(pm2_5.quality) && pm2_5.has_level;
  const bool pm10_current = is_current(pm10.quality) && pm10.has_level;
  const CapabilityMask contributors = pm2_5.contributor_mask | pm10.contributor_mask;

  if (!pm2_5_current && !pm10_current) {
    return ConditionResult{
        .quality = MetricQuality::unavailable,
        .reason = QualityReason::no_current_input,
        .contributor_mask = contributors,
        .has_level = false,
    };
  }

  const ConditionResult* selected = pm2_5_current ? &pm2_5 : &pm10;
  if (pm2_5_current && pm10_current &&
      (is_worse(pm10.level, pm2_5.level) ||
       (pm10.level == pm2_5.level && factor_rank(pm10.factor) < factor_rank(pm2_5.factor)))) {
    selected = &pm10;
  }

  ConditionResult result = *selected;
  result.contributor_mask = contributors;
  if (!pm2_5_current || !pm10_current) {
    result.quality = MetricQuality::degraded;
    result.reason = QualityReason::partial_inputs;
  } else if (pm2_5.quality == MetricQuality::degraded || pm10.quality == MetricQuality::degraded) {
    result.quality = MetricQuality::degraded;
    result.reason = pm2_5.reason == QualityReason::warming_window ||
                            pm10.reason == QualityReason::warming_window
                        ? QualityReason::warming_window
                        : QualityReason::input_degraded;
  } else {
    result.quality = MetricQuality::valid;
    result.reason = QualityReason::none;
  }
  return result;
}

ConditionResult AttentionEvaluator::evaluate_co2(const Metric& metric,
                                                 const MonotonicTimeMs now_ms) noexcept {
  if (metric.capability != CapabilityId::carbon_dioxide) {
    co2_tracker_.suspend();
    return ConditionResult{
        .quality = MetricQuality::invalid,
        .reason = QualityReason::input_invalid,
        .contributor_mask = capability_bit(CapabilityId::carbon_dioxide),
        .has_level = false,
    };
  }
  if (!is_current(metric.quality)) {
    return non_current_result(co2_tracker_, metric, CapabilityId::carbon_dioxide);
  }
  if (!metric.has_value || metric.value.type != ValueType::float32) {
    co2_tracker_.suspend();
    return ConditionResult{
        .quality = MetricQuality::invalid,
        .reason = QualityReason::input_invalid,
        .contributor_mask = capability_bit(CapabilityId::carbon_dioxide),
        .has_level = false,
    };
  }

  const ObservedCondition classified = classify_co2(metric.value.float32_value);
  const ClassifiedValue observed{classified.level, classified.factor};
  const ClassifiedValue committed = co2_tracker_.update(
      observed, co2_recovery_ready(metric.value.float32_value, observed.level), now_ms);
  return ConditionResult{
      .level = committed.level,
      .factor = committed.factor,
      .quality = metric.quality,
      .reason = normalized_reason(metric),
      .contributor_mask = capability_bit(CapabilityId::carbon_dioxide),
      .has_level = true,
  };
}

ConditionResult AttentionEvaluator::evaluate_temperature(const Metric& metric,
                                                         const MonotonicTimeMs now_ms) noexcept {
  if (metric.capability != CapabilityId::temperature) {
    temperature_tracker_.suspend();
    return ConditionResult{
        .quality = MetricQuality::invalid,
        .reason = QualityReason::input_invalid,
        .contributor_mask = capability_bit(CapabilityId::temperature),
        .has_level = false,
    };
  }
  if (!is_current(metric.quality)) {
    return non_current_result(temperature_tracker_, metric, CapabilityId::temperature);
  }
  if (!metric.has_value || metric.value.type != ValueType::float32) {
    temperature_tracker_.suspend();
    return ConditionResult{
        .quality = MetricQuality::invalid,
        .reason = QualityReason::input_invalid,
        .contributor_mask = capability_bit(CapabilityId::temperature),
        .has_level = false,
    };
  }

  const float value = metric.value.float32_value;
  const ObservedCondition classified = classify_temperature(value);
  const ClassifiedValue observed{classified.level, classified.factor};
  bool recovery_ready = true;
  if (temperature_tracker_.has_committed() &&
      is_worse(temperature_tracker_.committed().level, observed.level)) {
    recovery_ready = temperature_tracker_.committed().factor == FactorId::temperature_low
                         ? low_recovery_ready(value, observed.level, 0.5F,
                                              {.poor = 12.0F, .fair = 16.0F, .good = 18.0F})
                         : high_recovery_ready(value, observed.level, 0.5F,
                                               {.good = 24.0F, .fair = 27.0F, .poor = 30.0F});
  }
  const ClassifiedValue committed = temperature_tracker_.update(observed, recovery_ready, now_ms);
  return ConditionResult{
      .level = committed.level,
      .factor = committed.factor,
      .quality = metric.quality,
      .reason = normalized_reason(metric),
      .contributor_mask = capability_bit(CapabilityId::temperature),
      .has_level = true,
  };
}

ConditionResult AttentionEvaluator::evaluate_humidity(const Metric& metric,
                                                      const MonotonicTimeMs now_ms) noexcept {
  if (metric.capability != CapabilityId::relative_humidity) {
    humidity_tracker_.suspend();
    return ConditionResult{
        .quality = MetricQuality::invalid,
        .reason = QualityReason::input_invalid,
        .contributor_mask = capability_bit(CapabilityId::relative_humidity),
        .has_level = false,
    };
  }
  if (!is_current(metric.quality)) {
    return non_current_result(humidity_tracker_, metric, CapabilityId::relative_humidity);
  }
  if (!metric.has_value || metric.value.type != ValueType::float32) {
    humidity_tracker_.suspend();
    return ConditionResult{
        .quality = MetricQuality::invalid,
        .reason = QualityReason::input_invalid,
        .contributor_mask = capability_bit(CapabilityId::relative_humidity),
        .has_level = false,
    };
  }

  const float value = metric.value.float32_value;
  const ObservedCondition classified = classify_humidity(value);
  const ClassifiedValue observed{classified.level, classified.factor};
  bool recovery_ready = true;
  if (humidity_tracker_.has_committed() &&
      is_worse(humidity_tracker_.committed().level, observed.level)) {
    recovery_ready = humidity_tracker_.committed().factor == FactorId::humidity_low
                         ? low_recovery_ready(value, observed.level, 3.0F,
                                              {.poor = 20.0F, .fair = 25.0F, .good = 30.0F})
                         : high_recovery_ready(value, observed.level, 3.0F,
                                               {.good = 50.0F, .fair = 60.0F, .poor = 70.0F});
  }
  const ClassifiedValue committed = humidity_tracker_.update(observed, recovery_ready, now_ms);
  return ConditionResult{
      .level = committed.level,
      .factor = committed.factor,
      .quality = metric.quality,
      .reason = normalized_reason(metric),
      .contributor_mask = capability_bit(CapabilityId::relative_humidity),
      .has_level = true,
  };
}

ConditionResult AttentionEvaluator::evaluate_comfort(const AttentionInputs& inputs,
                                                     const MonotonicTimeMs now_ms) noexcept {
  const ConditionResult temperature_result = evaluate_temperature(inputs.temperature, now_ms);
  const ConditionResult humidity_result = evaluate_humidity(inputs.relative_humidity, now_ms);
  const bool temperature_current =
      is_current(temperature_result.quality) && temperature_result.has_level;
  const bool humidity_current = is_current(humidity_result.quality) && humidity_result.has_level;
  const CapabilityMask contributors =
      temperature_result.contributor_mask | humidity_result.contributor_mask;

  if (!temperature_current && !humidity_current) {
    return ConditionResult{
        .quality = MetricQuality::unavailable,
        .reason = QualityReason::no_current_input,
        .contributor_mask = contributors,
        .has_level = false,
    };
  }

  const ConditionResult* selected = temperature_current ? &temperature_result : &humidity_result;
  if (temperature_current && humidity_current &&
      (is_worse(humidity_result.level, temperature_result.level) ||
       (humidity_result.level == temperature_result.level &&
        factor_rank(humidity_result.factor) < factor_rank(temperature_result.factor)))) {
    selected = &humidity_result;
  }

  ConditionResult result = *selected;
  result.contributor_mask = contributors;
  if (!temperature_current || !humidity_current) {
    result.quality = MetricQuality::degraded;
    result.reason = QualityReason::partial_inputs;
  } else if (temperature_result.quality == MetricQuality::degraded ||
             humidity_result.quality == MetricQuality::degraded) {
    result.quality = MetricQuality::degraded;
    result.reason = QualityReason::input_degraded;
  } else {
    result.quality = MetricQuality::valid;
    result.reason = QualityReason::none;
  }
  return result;
}

}  // namespace enenra::core
