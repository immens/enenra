#include "enenra/core/attention.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>

namespace enenra::core {
namespace {

constexpr MonotonicTimeMs kParticulateFreshnessMs = 3'000;
constexpr MonotonicTimeMs kFormaldehydeFreshnessMs = 4'000;
constexpr auto kRequiredInputs = std::to_array<CapabilityId>(
    {CapabilityId::carbon_dioxide, CapabilityId::temperature, CapabilityId::relative_humidity});
constexpr auto kOptionalInputs = std::to_array<CapabilityId>(
    {CapabilityId::total_volatile_organic_compounds, CapabilityId::pm_mass_concentration_2_5,
     CapabilityId::pm_mass_concentration_10, CapabilityId::voc_index, CapabilityId::nox_index,
     CapabilityId::formaldehyde});
constexpr auto kOutputs = std::to_array<CapabilityId>(
    {CapabilityId::co2_condition, CapabilityId::particulate_condition, CapabilityId::voc_condition,
     CapabilityId::comfort_condition, CapabilityId::overall_attention,
     CapabilityId::dominant_factor, CapabilityId::primary_action, CapabilityId::nox_condition,
     CapabilityId::formaldehyde_condition});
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

[[nodiscard]] std::size_t factor_rank(const AttentionProfile& profile,
                                      const FactorId factor) noexcept {
  for (std::size_t index = 0U; index < profile.factor_order.size(); ++index) {
    if (profile.factor_order[index] == factor) {
      return index;
    }
  }
  return profile.factor_order.size();
}

struct ConditionSummary {
  const ConditionResult* dominant{};
  CapabilityMask contributors{};
  bool missing_enabled_domain{};
  bool degraded_input{};
};

template <std::size_t Size>
[[nodiscard]] ConditionSummary summarize_conditions(
    const AttentionProfile& profile,
    const std::array<const ConditionResult*, Size>& conditions) noexcept {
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
         factor_rank(profile, condition->factor) <
             factor_rank(profile, summary.dominant->factor))) {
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

[[nodiscard]] ObservedCondition classify_co2(const float value,
                                             const IncreasingAttentionBands& bands) noexcept {
  if (value <= bands.good_upper) {
    return {ConditionLevel::good, FactorId::carbon_dioxide};
  }
  if (value <= bands.fair_upper) {
    return {ConditionLevel::fair, FactorId::carbon_dioxide};
  }
  if (value <= bands.poor_upper) {
    return {ConditionLevel::poor, FactorId::carbon_dioxide};
  }
  return {ConditionLevel::very_poor, FactorId::carbon_dioxide};
}

[[nodiscard]] ObservedCondition classify_increasing(const float value,
                                                    const IncreasingAttentionBands& bands,
                                                    const FactorId factor) noexcept {
  if (value <= bands.good_upper) {
    return {ConditionLevel::good, factor};
  }
  if (value <= bands.fair_upper) {
    return {ConditionLevel::fair, factor};
  }
  if (value <= bands.poor_upper) {
    return {ConditionLevel::poor, factor};
  }
  return {ConditionLevel::very_poor, factor};
}

[[nodiscard]] ObservedCondition classify_unsigned_gas(const std::uint32_t value,
                                                      const UnsignedIncreasingAttentionBands& bands,
                                                      const FactorId factor) noexcept {
  if (value <= bands.good_upper) {
    return {ConditionLevel::good, factor};
  }
  if (value <= bands.fair_upper) {
    return {ConditionLevel::fair, factor};
  }
  if (value <= bands.poor_upper) {
    return {ConditionLevel::poor, factor};
  }
  return {ConditionLevel::very_poor, factor};
}

[[nodiscard]] ObservedCondition classify_pm2_5(const float value,
                                               const IncreasingAttentionBands& bands) noexcept {
  if (value <= bands.good_upper) {
    return {ConditionLevel::good, FactorId::pm2_5};
  }
  if (value <= bands.fair_upper) {
    return {ConditionLevel::fair, FactorId::pm2_5};
  }
  if (value <= bands.poor_upper) {
    return {ConditionLevel::poor, FactorId::pm2_5};
  }
  return {ConditionLevel::very_poor, FactorId::pm2_5};
}

[[nodiscard]] ObservedCondition classify_pm10(const float value,
                                              const IncreasingAttentionBands& bands) noexcept {
  if (value <= bands.good_upper) {
    return {ConditionLevel::good, FactorId::pm10};
  }
  if (value <= bands.fair_upper) {
    return {ConditionLevel::fair, FactorId::pm10};
  }
  if (value <= bands.poor_upper) {
    return {ConditionLevel::poor, FactorId::pm10};
  }
  return {ConditionLevel::very_poor, FactorId::pm10};
}

[[nodiscard]] ObservedCondition classify_temperature(
    const float value, const BidirectionalAttentionBands& bands) noexcept {
  if (value < bands.low_very_poor_upper) {
    return {ConditionLevel::very_poor, FactorId::temperature_low};
  }
  if (value < bands.low_poor_upper) {
    return {ConditionLevel::poor, FactorId::temperature_low};
  }
  if (value < bands.low_fair_upper) {
    return {ConditionLevel::fair, FactorId::temperature_low};
  }
  if (value <= bands.good_upper) {
    return {ConditionLevel::good, FactorId::none};
  }
  if (value <= bands.high_fair_upper) {
    return {ConditionLevel::fair, FactorId::temperature_high};
  }
  if (value <= bands.high_poor_upper) {
    return {ConditionLevel::poor, FactorId::temperature_high};
  }
  return {ConditionLevel::very_poor, FactorId::temperature_high};
}

[[nodiscard]] ObservedCondition classify_humidity(
    const float value, const BidirectionalAttentionBands& bands) noexcept {
  if (value < bands.low_very_poor_upper) {
    return {ConditionLevel::very_poor, FactorId::humidity_low};
  }
  if (value < bands.low_poor_upper) {
    return {ConditionLevel::poor, FactorId::humidity_low};
  }
  if (value < bands.low_fair_upper) {
    return {ConditionLevel::fair, FactorId::humidity_low};
  }
  if (value <= bands.good_upper) {
    return {ConditionLevel::good, FactorId::none};
  }
  if (value <= bands.high_fair_upper) {
    return {ConditionLevel::fair, FactorId::humidity_high};
  }
  if (value <= bands.high_poor_upper) {
    return {ConditionLevel::poor, FactorId::humidity_high};
  }
  return {ConditionLevel::very_poor, FactorId::humidity_high};
}

[[nodiscard]] bool co2_recovery_ready(const float value, const ConditionLevel candidate,
                                      const IncreasingAttentionBands& bands,
                                      const float margin) noexcept {
  switch (candidate) {
    case ConditionLevel::good:
      return value <= bands.good_upper - margin;
    case ConditionLevel::fair:
      return value <= bands.fair_upper - margin;
    case ConditionLevel::poor:
      return value <= bands.poor_upper - margin;
    case ConditionLevel::very_poor:
      return true;
  }
  return false;
}

[[nodiscard]] bool unsigned_gas_recovery_ready(const std::uint32_t value,
                                               const ConditionLevel candidate,
                                               const UnsignedIncreasingAttentionBands& bands,
                                               const float margin) noexcept {
  const float numeric = static_cast<float>(value);
  switch (candidate) {
    case ConditionLevel::good:
      return numeric <= static_cast<float>(bands.good_upper) - margin;
    case ConditionLevel::fair:
      return numeric <= static_cast<float>(bands.fair_upper) - margin;
    case ConditionLevel::poor:
      return numeric <= static_cast<float>(bands.poor_upper) - margin;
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

[[nodiscard]] ActionId action_for_factor(const AttentionProfile& profile,
                                         const FactorId factor) noexcept {
  const std::size_t index = attention_factor_index(factor);
  return index < profile.factor_actions.size() ? profile.factor_actions[index] : ActionId::none;
}

[[nodiscard]] bool factor_enabled(const AttentionProfile& profile, const FactorId factor) noexcept {
  return action_for_factor(profile, factor) != ActionId::none;
}

struct EnabledAttentionDomains {
  bool co2{};
  bool particulate{};
  bool voc{};
  bool comfort{};
  bool nox{};
  bool formaldehyde{};
};

[[nodiscard]] EnabledAttentionDomains enabled_attention_domains(
    const AttentionDomains& domains, const AttentionProfile& profile) noexcept {
  return {
      .co2 = domains.co2_enabled && factor_enabled(profile, FactorId::carbon_dioxide),
      .particulate = domains.particulate_enabled && (factor_enabled(profile, FactorId::pm2_5) ||
                                                     factor_enabled(profile, FactorId::pm10)),
      .voc = domains.voc_enabled &&
             ((domains.voc_index_enabled && factor_enabled(profile, FactorId::voc_index)) ||
              (domains.tvoc_enabled && factor_enabled(profile, FactorId::tvoc))),
      .comfort = domains.comfort_enabled && (factor_enabled(profile, FactorId::temperature_low) ||
                                             factor_enabled(profile, FactorId::temperature_high) ||
                                             factor_enabled(profile, FactorId::humidity_low) ||
                                             factor_enabled(profile, FactorId::humidity_high)),
      .nox = domains.nox_enabled && factor_enabled(profile, FactorId::nox_index),
      .formaldehyde =
          domains.formaldehyde_enabled && factor_enabled(profile, FactorId::formaldehyde),
  };
}

[[nodiscard]] ObservedCondition participating_condition(
    const AttentionProfile& profile, const ObservedCondition classified) noexcept {
  return classified.factor == FactorId::none || factor_enabled(profile, classified.factor)
             ? classified
             : ObservedCondition{ConditionLevel::good, FactorId::none};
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
    const ClassifiedValue observed, const bool recovery_ready, const MonotonicTimeMs now_ms,
    const TransitionDwell dwell) noexcept {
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

  const MonotonicTimeMs required_dwell = worsening ? dwell.worsening_ms : dwell.recovery_ms;
  if (!has_candidate_ || candidate_.level != observed.level ||
      candidate_.factor != observed.factor) {
    if (required_dwell == 0U) {
      committed_ = observed;
      has_candidate_ = false;
      return committed_;
    }
    candidate_ = observed;
    candidate_since_ms_ = now_ms;
    has_candidate_ = true;
    return committed_;
  }

  if (monotonic_elapsed(now_ms, candidate_since_ms_) >= required_dwell) {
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
    const Metric& metric, const std::uint16_t window_seconds) noexcept {
  const std::size_t bucket_count = window_seconds;
  if (has_sample_ && metric.timestamp_ms == last_sample_timestamp_ms_) {
    return {
        .mean = populated_bucket_count_ == 0
                    ? 0.0F
                    : bucket_mean_sum_ / static_cast<float>(populated_bucket_count_),
        .ready = last_second_ >= first_second_ && last_second_ - first_second_ + 1U >= bucket_count,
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
      Bucket& expired = buckets_[static_cast<std::size_t>(clear_second % bucket_count)];
      if (expired.count != 0U) {
        bucket_mean_sum_ -= expired.sum / static_cast<float>(expired.count);
        --populated_bucket_count_;
        expired = {};
      }
    }
    last_second_ = second;
  }

  Bucket& bucket = buckets_[static_cast<std::size_t>(second % bucket_count)];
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
      .ready = last_second_ >= first_second_ && last_second_ - first_second_ + 1U >= bucket_count,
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

AttentionEvaluator::FormaldehydeWindow::Result AttentionEvaluator::FormaldehydeWindow::update(
    const Metric& metric) noexcept {
  if (has_sample_ && metric.timestamp_ms == last_sample_timestamp_ms_) {
    return {
        .mean = populated_bucket_count_ == 0U
                    ? 0.0F
                    : bucket_mean_sum_ / static_cast<float>(populated_bucket_count_),
        .ready = populated_bucket_count_ == kBucketCount &&
                 monotonic_elapsed(last_sample_timestamp_ms_, window_started_at_ms_) >=
                     kWindowDurationMs,
    };
  }
  if (has_sample_ && (metric.timestamp_ms < last_sample_timestamp_ms_ ||
                      monotonic_elapsed(metric.timestamp_ms, last_sample_timestamp_ms_) >
                          kFormaldehydeFreshnessMs)) {
    reset();
  }

  const MonotonicTimeMs minute = metric.timestamp_ms / 60'000U;
  if (!has_sample_) {
    last_minute_ = minute;
    window_started_at_ms_ = metric.timestamp_ms;
    has_sample_ = true;
  } else if (minute < last_minute_) {
    reset();
    last_minute_ = minute;
    window_started_at_ms_ = metric.timestamp_ms;
    has_sample_ = true;
  } else if (minute > last_minute_) {
    for (MonotonicTimeMs clear_minute = last_minute_ + 1U; clear_minute <= minute; ++clear_minute) {
      Bucket& expired = buckets_[static_cast<std::size_t>(clear_minute % kBucketCount)];
      if (expired.count != 0U) {
        bucket_mean_sum_ -= expired.sum / static_cast<float>(expired.count);
        --populated_bucket_count_;
        expired = {};
      }
    }
    last_minute_ = minute;
  }

  Bucket& bucket = buckets_[static_cast<std::size_t>(minute % kBucketCount)];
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
      .ready =
          populated_bucket_count_ == kBucketCount &&
          monotonic_elapsed(last_sample_timestamp_ms_, window_started_at_ms_) >= kWindowDurationMs,
  };
}

void AttentionEvaluator::FormaldehydeWindow::reset() noexcept {
  buckets_ = {};
  bucket_mean_sum_ = 0.0F;
  last_minute_ = 0U;
  last_sample_timestamp_ms_ = 0U;
  window_started_at_ms_ = 0U;
  populated_bucket_count_ = 0U;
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
  snapshot.derived_metrics.clear();
  snapshot.pm2_5 = {};
  snapshot.pm10 = {};
  snapshot.temperature = {};
  snapshot.relative_humidity = {};
  snapshot.evaluated_at_ms = now_ms;
  snapshot.profile_generation = profile_generation_;
  snapshot.base_factory_version = kAttentionFactoryProfileVersion;
  snapshot.profile_modified = !attention_profile_is_factory(profile_);
  const EnabledAttentionDomains enabled = enabled_attention_domains(domains_, profile_);
  snapshot.co2 = enabled.co2 ? evaluate_co2(inputs.carbon_dioxide, now_ms)
                             : ConditionResult{.quality = MetricQuality::unavailable,
                                               .reason = QualityReason::input_unavailable};
  snapshot.particulate = enabled.particulate
                             ? evaluate_particulate(inputs, now_ms)
                             : ConditionResult{.quality = MetricQuality::unavailable,
                                               .reason = QualityReason::input_unavailable};
  snapshot.voc = enabled.voc ? evaluate_voc(inputs, now_ms)
                             : ConditionResult{.quality = MetricQuality::unavailable,
                                               .reason = QualityReason::input_unavailable};
  snapshot.comfort = enabled.comfort ? evaluate_comfort(inputs, now_ms)
                                     : ConditionResult{.quality = MetricQuality::unavailable,
                                                       .reason = QualityReason::input_unavailable};

  snapshot.nox =
      enabled.nox ? evaluate_unsigned_gas(inputs.nox_index, CapabilityId::nox_index,
                                          FactorId::nox_index, profile_.nox_index,
                                          profile_.recovery_margin.nox_index, nox_tracker_, now_ms)
                  : ConditionResult{};
  snapshot.formaldehyde = enabled.formaldehyde
                              ? evaluate_formaldehyde(inputs.formaldehyde, now_ms)
                              : ConditionResult{.quality = MetricQuality::unavailable,
                                                .reason = QualityReason::input_unavailable};
  const std::array<const ConditionResult*, 6> enabled_conditions{
      enabled.co2 ? &snapshot.co2 : nullptr,
      enabled.particulate ? &snapshot.particulate : nullptr,
      enabled.voc ? &snapshot.voc : nullptr,
      enabled.comfort ? &snapshot.comfort : nullptr,
      enabled.nox ? &snapshot.nox : nullptr,
      enabled.formaldehyde ? &snapshot.formaldehyde : nullptr,
  };
  const ConditionSummary summary = summarize_conditions(profile_, enabled_conditions);
  snapshot.overall = overall_condition(summary);

  snapshot.dominant_factor =
      snapshot.overall.has_level && snapshot.overall.level != ConditionLevel::good
          ? snapshot.overall.factor
          : FactorId::none;
  snapshot.primary_action =
      snapshot.overall.has_level && snapshot.overall.level != ConditionLevel::good
          ? action_for_factor(profile_, snapshot.dominant_factor)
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
  static_cast<void>(snapshot.derived_metrics.push_back(
      derived_condition_metric(CapabilityId::nox_condition, snapshot.nox, now_ms)));
  static_cast<void>(snapshot.derived_metrics.push_back(derived_condition_metric(
      CapabilityId::formaldehyde_condition, snapshot.formaldehyde, now_ms)));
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
  bool has_nox = false;
  bool has_temperature = false;
  bool has_humidity = false;
  bool has_pm2_5 = false;
  bool has_pm10 = false;
  bool has_formaldehyde = false;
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
      case CapabilityId::voc_index:
        attention_inputs.voc_index = metric;
        has_voc = true;
        break;
      case CapabilityId::nox_index:
        attention_inputs.nox_index = metric;
        has_nox = true;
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
      case CapabilityId::formaldehyde:
        attention_inputs.formaldehyde = metric;
        has_formaldehyde = true;
        break;
      default:
        break;
    }
  }
  if (!has_co2 || !has_temperature || !has_humidity || (domains_.voc_enabled && !has_voc) ||
      (domains_.nox_enabled && !has_nox) || (domains_.formaldehyde_enabled && !has_formaldehyde) ||
      (domains_.particulate_enabled && !has_pm2_5 && !has_pm10)) {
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

void AttentionEvaluator::configure_domains(const AttentionDomains domains) noexcept {
  domains_ = domains;
  reset_state();
}

void AttentionEvaluator::configure_profile(const AttentionProfile& profile,
                                           const std::uint64_t generation) noexcept {
  profile_ = profile;
  profile_generation_ = generation;
  reset_state();
}

void AttentionEvaluator::reset_state() noexcept {
  co2_tracker_.reset();
  pm2_5_tracker_.reset();
  pm10_tracker_.reset();
  voc_tracker_.reset();
  nox_tracker_.reset();
  formaldehyde_tracker_.reset();
  selected_voc_capability_ = domains_.voc_index_enabled
                                 ? CapabilityId::voc_index
                                 : CapabilityId::total_volatile_organic_compounds;
  temperature_tracker_.reset();
  humidity_tracker_.reset();
  pm2_5_window_.reset();
  pm10_window_.reset();
  formaldehyde_window_.reset();
  last_snapshot_.derived_metrics.clear();
  last_snapshot_.co2 = {};
  last_snapshot_.particulate = {};
  last_snapshot_.voc = {};
  last_snapshot_.nox = {};
  last_snapshot_.formaldehyde = {};
  last_snapshot_.comfort = {};
  last_snapshot_.overall = {};
  last_snapshot_.dominant_factor = FactorId::none;
  last_snapshot_.primary_action = ActionId::none;
  last_snapshot_.evaluated_at_ms = 0;
  last_snapshot_.profile_generation = profile_generation_;
  last_snapshot_.base_factory_version = kAttentionFactoryProfileVersion;
  last_snapshot_.profile_modified = !attention_profile_is_factory(profile_);
  // This presentation metadata changes only with the profile, not with every measurement.
  last_snapshot_.excluded_factor_mask = 0U;
  for (std::size_t index = 0U; index < profile_.factor_actions.size(); ++index) {
    if (profile_.factor_actions[index] == ActionId::none) {
      last_snapshot_.excluded_factor_mask |= static_cast<std::uint16_t>(1U << index);
    }
  }
}

ConditionResult AttentionEvaluator::evaluate_voc(const AttentionInputs& inputs,
                                                 const MonotonicTimeMs now_ms) noexcept {
  const bool index_enabled =
      domains_.voc_index_enabled && factor_enabled(profile_, FactorId::voc_index);
  const bool tvoc_enabled = domains_.tvoc_enabled && factor_enabled(profile_, FactorId::tvoc);
  const bool index_current =
      index_enabled && inputs.voc_index.has_value && is_current(inputs.voc_index.quality);
  const bool tvoc_current = tvoc_enabled && inputs.total_volatile_organic_compounds.has_value &&
                            is_current(inputs.total_volatile_organic_compounds.quality);
  // Preserve non-current evidence from the last selected input, including an index-only topology.
  const bool use_index =
      index_enabled && (index_current || !tvoc_enabled ||
                        (!tvoc_current && selected_voc_capability_ == CapabilityId::voc_index));
  const CapabilityId capability =
      use_index ? CapabilityId::voc_index : CapabilityId::total_volatile_organic_compounds;
  if (selected_voc_capability_ != capability) {
    voc_tracker_.reset();
    selected_voc_capability_ = capability;
  }
  return evaluate_unsigned_gas(
      use_index ? inputs.voc_index : inputs.total_volatile_organic_compounds, capability,
      use_index ? FactorId::voc_index : FactorId::tvoc,
      use_index ? profile_.voc_index : profile_.tvoc,
      use_index ? profile_.recovery_margin.voc_index : profile_.recovery_margin.tvoc, voc_tracker_,
      now_ms);
}

ConditionResult AttentionEvaluator::evaluate_unsigned_gas(
    const Metric& metric, const CapabilityId capability, const FactorId factor,
    const UnsignedIncreasingAttentionBands& bands, const float recovery_margin,
    HysteresisTracker& tracker, const MonotonicTimeMs now_ms) const noexcept {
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
  if (!metric.has_value || metric.value.type != ValueType::uint32) {
    tracker.suspend();
    return ConditionResult{
        .quality = MetricQuality::invalid,
        .reason = QualityReason::input_invalid,
        .contributor_mask = capability_bit(capability),
        .has_level = false,
    };
  }

  const std::uint32_t value = metric.value.uint32_value;
  const ObservedCondition classified = classify_unsigned_gas(value, bands, factor);
  const ClassifiedValue observed{classified.level, classified.factor};
  const ClassifiedValue committed = tracker.update(
      observed, unsigned_gas_recovery_ready(value, observed.level, bands, recovery_margin), now_ms,
      {.worsening_ms = static_cast<MonotonicTimeMs>(profile_.worsening_dwell_seconds) * 1'000U,
       .recovery_ms = static_cast<MonotonicTimeMs>(profile_.recovery_dwell_seconds) * 1'000U});
  return ConditionResult{
      .level = committed.level,
      .factor = committed.factor,
      .quality = metric.quality,
      .reason = normalized_reason(metric),
      .contributor_mask = capability_bit(capability),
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

  const ParticulateWindow::Result window_result =
      window.update(metric, profile_.particulate_window_seconds);
  const ObservedCondition classified = factor == FactorId::pm2_5
                                           ? classify_pm2_5(window_result.mean, profile_.pm2_5)
                                           : classify_pm10(window_result.mean, profile_.pm10);
  const ClassifiedValue observed{classified.level, classified.factor};
  bool recovery_ready = true;
  if (tracker.has_committed() && is_worse(tracker.committed().level, observed.level)) {
    recovery_ready = factor == FactorId::pm2_5
                         ? high_recovery_ready(window_result.mean, observed.level, recovery_margin,
                                               {.good = profile_.pm2_5.good_upper,
                                                .fair = profile_.pm2_5.fair_upper,
                                                .poor = profile_.pm2_5.poor_upper})
                         : high_recovery_ready(window_result.mean, observed.level, recovery_margin,
                                               {.good = profile_.pm10.good_upper,
                                                .fair = profile_.pm10.fair_upper,
                                                .poor = profile_.pm10.poor_upper});
  }
  const ClassifiedValue committed = tracker.update(
      observed, recovery_ready, now_ms,
      {.worsening_ms = static_cast<MonotonicTimeMs>(profile_.worsening_dwell_seconds) * 1'000U,
       .recovery_ms = static_cast<MonotonicTimeMs>(profile_.recovery_dwell_seconds) * 1'000U});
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
  const bool pm2_5_enabled = factor_enabled(profile_, FactorId::pm2_5);
  const bool pm10_enabled = factor_enabled(profile_, FactorId::pm10);
  const ConditionResult pm2_5 =
      pm2_5_enabled ? evaluate_particulate_metric(
                          inputs.pm2_5, CapabilityId::pm_mass_concentration_2_5, FactorId::pm2_5,
                          profile_.recovery_margin.pm2_5, pm2_5_window_, pm2_5_tracker_, now_ms)
                    : ConditionResult{};
  const ConditionResult pm10 =
      pm10_enabled ? evaluate_particulate_metric(
                         inputs.pm10, CapabilityId::pm_mass_concentration_10, FactorId::pm10,
                         profile_.recovery_margin.pm10, pm10_window_, pm10_tracker_, now_ms)
                   : ConditionResult{};
  last_snapshot_.pm2_5 = pm2_5;
  last_snapshot_.pm10 = pm10;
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
       (pm10.level == pm2_5.level &&
        factor_rank(profile_, pm10.factor) < factor_rank(profile_, pm2_5.factor)))) {
    selected = &pm10;
  }

  ConditionResult result = *selected;
  result.contributor_mask = contributors;
  if ((pm2_5_enabled && !pm2_5_current) || (pm10_enabled && !pm10_current)) {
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

  const ObservedCondition classified =
      classify_co2(metric.value.float32_value, profile_.carbon_dioxide);
  const ClassifiedValue observed{classified.level, classified.factor};
  const ClassifiedValue committed = co2_tracker_.update(
      observed,
      co2_recovery_ready(metric.value.float32_value, observed.level, profile_.carbon_dioxide,
                         profile_.recovery_margin.carbon_dioxide),
      now_ms,
      {.worsening_ms = static_cast<MonotonicTimeMs>(profile_.worsening_dwell_seconds) * 1'000U,
       .recovery_ms = static_cast<MonotonicTimeMs>(profile_.recovery_dwell_seconds) * 1'000U});
  return ConditionResult{
      .level = committed.level,
      .factor = committed.factor,
      .quality = metric.quality,
      .reason = normalized_reason(metric),
      .contributor_mask = capability_bit(CapabilityId::carbon_dioxide),
      .has_level = true,
  };
}

ConditionResult AttentionEvaluator::evaluate_formaldehyde(const Metric& metric,
                                                          const MonotonicTimeMs now_ms) noexcept {
  if (metric.capability != CapabilityId::formaldehyde) {
    formaldehyde_tracker_.suspend();
    return ConditionResult{
        .quality = MetricQuality::invalid,
        .reason = QualityReason::input_invalid,
        .contributor_mask = capability_bit(CapabilityId::formaldehyde),
        .has_level = false,
    };
  }
  if (!is_current(metric.quality)) {
    return non_current_result(formaldehyde_tracker_, metric, CapabilityId::formaldehyde);
  }
  if (!metric.has_value || metric.value.type != ValueType::float32) {
    formaldehyde_tracker_.suspend();
    return ConditionResult{
        .quality = MetricQuality::invalid,
        .reason = QualityReason::input_invalid,
        .contributor_mask = capability_bit(CapabilityId::formaldehyde),
        .has_level = false,
    };
  }

  const FormaldehydeWindow::Result window_result = formaldehyde_window_.update(metric);
  const ObservedCondition classified =
      classify_increasing(window_result.mean, profile_.formaldehyde, FactorId::formaldehyde);
  const ClassifiedValue observed{classified.level, classified.factor};
  bool recovery_ready = true;
  if (formaldehyde_tracker_.has_committed() &&
      is_worse(formaldehyde_tracker_.committed().level, observed.level)) {
    recovery_ready = high_recovery_ready(window_result.mean, observed.level,
                                         profile_.recovery_margin.formaldehyde,
                                         {.good = profile_.formaldehyde.good_upper,
                                          .fair = profile_.formaldehyde.fair_upper,
                                          .poor = profile_.formaldehyde.poor_upper});
  }
  const ClassifiedValue committed = formaldehyde_tracker_.update(
      observed, recovery_ready, now_ms,
      {.worsening_ms = static_cast<MonotonicTimeMs>(profile_.worsening_dwell_seconds) * 1'000U,
       .recovery_ms = static_cast<MonotonicTimeMs>(profile_.recovery_dwell_seconds) * 1'000U});
  return ConditionResult{
      .level = committed.level,
      .factor = committed.factor,
      .quality = window_result.ready ? metric.quality : MetricQuality::degraded,
      .reason = window_result.ready ? normalized_reason(metric) : QualityReason::warming_window,
      .contributor_mask = capability_bit(CapabilityId::formaldehyde),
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
  const ObservedCondition classified =
      participating_condition(profile_, classify_temperature(value, profile_.temperature));
  const ClassifiedValue observed{classified.level, classified.factor};
  bool recovery_ready = true;
  if (temperature_tracker_.has_committed() &&
      is_worse(temperature_tracker_.committed().level, observed.level)) {
    recovery_ready =
        temperature_tracker_.committed().factor == FactorId::temperature_low
            ? low_recovery_ready(value, observed.level, profile_.recovery_margin.temperature,
                                 {.poor = profile_.temperature.low_very_poor_upper,
                                  .fair = profile_.temperature.low_poor_upper,
                                  .good = profile_.temperature.low_fair_upper})
            : high_recovery_ready(value, observed.level, profile_.recovery_margin.temperature,
                                  {.good = profile_.temperature.good_upper,
                                   .fair = profile_.temperature.high_fair_upper,
                                   .poor = profile_.temperature.high_poor_upper});
  }
  const ClassifiedValue committed = temperature_tracker_.update(
      observed, recovery_ready, now_ms,
      {.worsening_ms = static_cast<MonotonicTimeMs>(profile_.worsening_dwell_seconds) * 1'000U,
       .recovery_ms = static_cast<MonotonicTimeMs>(profile_.recovery_dwell_seconds) * 1'000U});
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
  const ObservedCondition classified =
      participating_condition(profile_, classify_humidity(value, profile_.relative_humidity));
  const ClassifiedValue observed{classified.level, classified.factor};
  bool recovery_ready = true;
  if (humidity_tracker_.has_committed() &&
      is_worse(humidity_tracker_.committed().level, observed.level)) {
    recovery_ready =
        humidity_tracker_.committed().factor == FactorId::humidity_low
            ? low_recovery_ready(value, observed.level, profile_.recovery_margin.relative_humidity,
                                 {.poor = profile_.relative_humidity.low_very_poor_upper,
                                  .fair = profile_.relative_humidity.low_poor_upper,
                                  .good = profile_.relative_humidity.low_fair_upper})
            : high_recovery_ready(value, observed.level, profile_.recovery_margin.relative_humidity,
                                  {.good = profile_.relative_humidity.good_upper,
                                   .fair = profile_.relative_humidity.high_fair_upper,
                                   .poor = profile_.relative_humidity.high_poor_upper});
  }
  const ClassifiedValue committed = humidity_tracker_.update(
      observed, recovery_ready, now_ms,
      {.worsening_ms = static_cast<MonotonicTimeMs>(profile_.worsening_dwell_seconds) * 1'000U,
       .recovery_ms = static_cast<MonotonicTimeMs>(profile_.recovery_dwell_seconds) * 1'000U});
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
  const bool temperature_enabled = factor_enabled(profile_, FactorId::temperature_low) ||
                                   factor_enabled(profile_, FactorId::temperature_high);
  const bool humidity_enabled = factor_enabled(profile_, FactorId::humidity_low) ||
                                factor_enabled(profile_, FactorId::humidity_high);
  const ConditionResult temperature_result =
      temperature_enabled ? evaluate_temperature(inputs.temperature, now_ms) : ConditionResult{};
  const ConditionResult humidity_result =
      humidity_enabled ? evaluate_humidity(inputs.relative_humidity, now_ms) : ConditionResult{};
  last_snapshot_.temperature = temperature_result;
  last_snapshot_.relative_humidity = humidity_result;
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
        factor_rank(profile_, humidity_result.factor) <
            factor_rank(profile_, temperature_result.factor)))) {
    selected = &humidity_result;
  }

  ConditionResult result = *selected;
  result.contributor_mask = contributors;
  if ((temperature_enabled && !temperature_current) || (humidity_enabled && !humidity_current)) {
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
