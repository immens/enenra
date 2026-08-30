#include "enenra/evaluation/absolute_humidity.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace enenra::evaluation {
namespace {

using namespace core;

constexpr auto kRequiredInputs =
    std::to_array<CapabilityId>({CapabilityId::temperature, CapabilityId::relative_humidity});
constexpr std::array<CapabilityId, 0> kOptionalInputs{};
constexpr auto kOutputs = std::to_array<CapabilityId>({CapabilityId::absolute_humidity});
constexpr EvaluatorDescriptor kDescriptor{
    .evaluator_id = AbsoluteHumidityEvaluator::kProfileId,
    .required_inputs = kRequiredInputs,
    .optional_inputs = kOptionalInputs,
    .outputs = kOutputs,
    .trigger = EvaluatorTrigger::input_update,
};

[[nodiscard]] const Metric* find_metric(const std::span<const Metric> inputs,
                                        const CapabilityId capability) noexcept {
  const auto found = std::ranges::find_if(
      inputs, [capability](const Metric& metric) { return metric.capability == capability; });
  return found == inputs.end() ? nullptr : &*found;
}

[[nodiscard]] MetricQuality combined_quality(const Metric& temperature,
                                             const Metric& humidity) noexcept {
  if (temperature.quality == MetricQuality::invalid || humidity.quality == MetricQuality::invalid) {
    return MetricQuality::invalid;
  }
  if (temperature.quality == MetricQuality::unavailable ||
      humidity.quality == MetricQuality::unavailable) {
    return MetricQuality::unavailable;
  }
  if (temperature.quality == MetricQuality::stale || humidity.quality == MetricQuality::stale) {
    return MetricQuality::stale;
  }
  if (temperature.quality == MetricQuality::degraded ||
      humidity.quality == MetricQuality::degraded) {
    return MetricQuality::degraded;
  }
  return MetricQuality::valid;
}

[[nodiscard]] QualityReason reason_for_quality(const MetricQuality quality) noexcept {
  switch (quality) {
    case MetricQuality::valid:
      return QualityReason::none;
    case MetricQuality::degraded:
      return QualityReason::input_degraded;
    case MetricQuality::stale:
      return QualityReason::input_stale;
    case MetricQuality::invalid:
      return QualityReason::input_invalid;
    case MetricQuality::unavailable:
      return QualityReason::input_unavailable;
  }
  return QualityReason::input_invalid;
}

[[nodiscard]] Metric unavailable_metric(const MetricQuality quality,
                                        const MonotonicTimeMs timestamp_ms,
                                        const MetricProvenance& provenance) noexcept {
  return {
      .capability = CapabilityId::absolute_humidity,
      .value = MetricValue::from_float(0.0F),
      .timestamp_ms = timestamp_ms,
      .quality = quality,
      .reason = reason_for_quality(quality),
      .kind = MetricKind::derived,
      .provenance = provenance,
      .has_value = false,
  };
}

}  // namespace

const core::EvaluatorDescriptor& AbsoluteHumidityEvaluator::descriptor() const noexcept {
  return kDescriptor;
}

core::EvaluationStatus AbsoluteHumidityEvaluator::evaluate(
    const std::span<const core::Metric> inputs, const core::MonotonicTimeMs now_ms,
    core::BoundedVector<core::Metric, core::kMaximumEvaluatorOutputs>& outputs) noexcept {
  const Metric* const temperature = find_metric(inputs, CapabilityId::temperature);
  const Metric* const humidity = find_metric(inputs, CapabilityId::relative_humidity);
  if (temperature == nullptr || humidity == nullptr) {
    return EvaluationStatus::missing_input;
  }

  MetricProvenance provenance{.producer_id = kProfileId};
  const bool complete_provenance = merge_provenance(provenance, temperature->provenance) &&
                                   merge_provenance(provenance, humidity->provenance);
  provenance.contributor_mask |=
      capability_bit(CapabilityId::temperature) | capability_bit(CapabilityId::relative_humidity);
  const MonotonicTimeMs timestamp_ms = std::min(temperature->timestamp_ms, humidity->timestamp_ms);
  const MetricQuality input_quality = combined_quality(*temperature, *humidity);

  const bool payload_valid =
      complete_provenance && temperature->has_value && humidity->has_value &&
      temperature->value.type == ValueType::float32 && humidity->value.type == ValueType::float32 &&
      temperature->kind == MetricKind::canonical && humidity->kind == MetricKind::canonical &&
      temperature->timestamp_ms <= now_ms && humidity->timestamp_ms <= now_ms;
  if (!payload_valid || input_quality == MetricQuality::invalid ||
      input_quality == MetricQuality::unavailable) {
    const MetricQuality output_quality = input_quality == MetricQuality::unavailable
                                             ? MetricQuality::unavailable
                                             : MetricQuality::invalid;
    outputs.clear();
    return outputs.push_back(unavailable_metric(output_quality, timestamp_ms, provenance))
               ? EvaluationStatus::ok
               : EvaluationStatus::capacity_exceeded;
  }

  const float temperature_celsius = temperature->value.float32_value;
  const float relative_humidity_percent = humidity->value.float32_value;
  const bool domain_valid = std::isfinite(temperature_celsius) &&
                            std::isfinite(relative_humidity_percent) &&
                            temperature_celsius > -243.12F && relative_humidity_percent >= 0.0F &&
                            relative_humidity_percent <= 100.0F;
  if (!domain_valid) {
    outputs.clear();
    return outputs.push_back(unavailable_metric(MetricQuality::invalid, timestamp_ms, provenance))
               ? EvaluationStatus::ok
               : EvaluationStatus::capacity_exceeded;
  }

  const float saturation_pressure =
      6.112F * std::exp((17.62F * temperature_celsius) / (243.12F + temperature_celsius));
  const float absolute_humidity = 216.7F * ((relative_humidity_percent / 100.0F) *
                                            saturation_pressure / (273.15F + temperature_celsius));
  if (!std::isfinite(absolute_humidity) || absolute_humidity < 0.0F) {
    outputs.clear();
    return outputs.push_back(unavailable_metric(MetricQuality::invalid, timestamp_ms, provenance))
               ? EvaluationStatus::ok
               : EvaluationStatus::capacity_exceeded;
  }

  outputs.clear();
  const Metric derived{
      .capability = CapabilityId::absolute_humidity,
      .value = MetricValue::from_float(absolute_humidity),
      .timestamp_ms = timestamp_ms,
      .quality = input_quality,
      .reason = reason_for_quality(input_quality),
      .kind = MetricKind::derived,
      .provenance = provenance,
      .has_value = true,
  };
  return outputs.push_back(derived) ? EvaluationStatus::ok : EvaluationStatus::capacity_exceeded;
}

}  // namespace enenra::evaluation
