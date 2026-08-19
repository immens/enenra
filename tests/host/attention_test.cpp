#include "aqi/core/attention.h"

#include <array>
#include <cstdint>

#include "pipeline_test.h"

namespace {

using aqi::core::ActionId;
using aqi::core::AttentionEvaluator;
using aqi::core::AttentionInputs;
using aqi::core::CapabilityId;
using aqi::core::ConditionLevel;
using aqi::core::FactorId;
using aqi::core::Metric;
using aqi::core::MetricKind;
using aqi::core::MetricQuality;
using aqi::core::MetricValue;
using aqi::core::QualityReason;

[[nodiscard]] Metric value(const CapabilityId capability, const float number,
                           const std::uint64_t timestamp = 0,
                           const MetricQuality quality = MetricQuality::valid,
                           const QualityReason reason = QualityReason::none) {
  return Metric{
      .capability = capability,
      .value = MetricValue::from_float(number),
      .timestamp_ms = timestamp,
      .quality = quality,
      .reason = reason,
      .kind = MetricKind::canonical,
      .provenance = {"test", 1, aqi::core::capability_bit(capability)},
      .has_value = true,
  };
}

[[nodiscard]] Metric unavailable(const CapabilityId capability) {
  return Metric{
      .capability = capability,
      .quality = MetricQuality::unavailable,
      .reason = QualityReason::input_unavailable,
      .kind = MetricKind::canonical,
      .has_value = false,
  };
}

[[nodiscard]] AttentionInputs inputs(const float co2, const float temperature = 21.0F,
                                     const float humidity = 40.0F,
                                     const std::uint64_t timestamp = 0) {
  return AttentionInputs{
      .carbon_dioxide = value(CapabilityId::carbon_dioxide, co2, timestamp),
      .temperature = value(CapabilityId::temperature, temperature, timestamp),
      .relative_humidity = value(CapabilityId::relative_humidity, humidity, timestamp),
  };
}

[[nodiscard]] bool test_co2_boundaries() {
  constexpr std::array<std::pair<float, ConditionLevel>, 8> cases{{
      {0.0F, ConditionLevel::good},
      {800.0F, ConditionLevel::good},
      {800.1F, ConditionLevel::fair},
      {1'000.0F, ConditionLevel::fair},
      {1'000.1F, ConditionLevel::poor},
      {1'500.0F, ConditionLevel::poor},
      {1'500.1F, ConditionLevel::very_poor},
      {40'000.0F, ConditionLevel::very_poor},
  }};
  for (const auto& [co2, expected] : cases) {
    AttentionEvaluator evaluator;
    if (evaluator.evaluate(inputs(co2), 0).co2.level != expected) {
      return false;
    }
  }
  return true;
}

[[nodiscard]] bool test_comfort_boundaries() {
  constexpr std::array<std::pair<float, ConditionLevel>, 12> temperature_cases{{
      {11.9F, ConditionLevel::very_poor},
      {12.0F, ConditionLevel::poor},
      {15.9F, ConditionLevel::poor},
      {16.0F, ConditionLevel::fair},
      {17.9F, ConditionLevel::fair},
      {18.0F, ConditionLevel::good},
      {24.0F, ConditionLevel::good},
      {24.1F, ConditionLevel::fair},
      {27.0F, ConditionLevel::fair},
      {27.1F, ConditionLevel::poor},
      {30.0F, ConditionLevel::poor},
      {30.1F, ConditionLevel::very_poor},
  }};
  for (const auto& [temperature, expected] : temperature_cases) {
    AttentionEvaluator evaluator;
    if (evaluator.evaluate(inputs(700.0F, temperature, 40.0F), 0).comfort.level != expected) {
      return false;
    }
  }

  constexpr std::array<std::pair<float, ConditionLevel>, 12> humidity_cases{{
      {19.9F, ConditionLevel::very_poor},
      {20.0F, ConditionLevel::poor},
      {24.9F, ConditionLevel::poor},
      {25.0F, ConditionLevel::fair},
      {29.9F, ConditionLevel::fair},
      {30.0F, ConditionLevel::good},
      {50.0F, ConditionLevel::good},
      {50.1F, ConditionLevel::fair},
      {60.0F, ConditionLevel::fair},
      {60.1F, ConditionLevel::poor},
      {70.0F, ConditionLevel::poor},
      {70.1F, ConditionLevel::very_poor},
  }};
  for (const auto& [humidity, expected] : humidity_cases) {
    AttentionEvaluator evaluator;
    if (evaluator.evaluate(inputs(700.0F, 21.0F, humidity), 0).comfort.level != expected) {
      return false;
    }
  }
  return true;
}

[[nodiscard]] bool test_comfort_recovery_margins() {
  AttentionEvaluator temperature_high;
  if (temperature_high.evaluate(inputs(700.0F, 28.0F), 0).comfort.level != ConditionLevel::poor ||
      temperature_high.evaluate(inputs(700.0F, 26.6F), 1).comfort.level != ConditionLevel::poor ||
      temperature_high.evaluate(inputs(700.0F, 26.5F), 10).comfort.level != ConditionLevel::poor ||
      temperature_high.evaluate(inputs(700.0F, 26.5F), 120'010).comfort.level !=
          ConditionLevel::fair) {
    return false;
  }

  AttentionEvaluator temperature_low;
  if (temperature_low.evaluate(inputs(700.0F, 14.0F), 0).comfort.level != ConditionLevel::poor ||
      temperature_low.evaluate(inputs(700.0F, 16.4F), 1).comfort.level != ConditionLevel::poor ||
      temperature_low.evaluate(inputs(700.0F, 16.5F), 10).comfort.level != ConditionLevel::poor ||
      temperature_low.evaluate(inputs(700.0F, 16.5F), 120'010).comfort.level !=
          ConditionLevel::fair) {
    return false;
  }

  AttentionEvaluator humidity_high;
  if (humidity_high.evaluate(inputs(700.0F, 21.0F, 65.0F), 0).comfort.level !=
          ConditionLevel::poor ||
      humidity_high.evaluate(inputs(700.0F, 21.0F, 57.1F), 1).comfort.level !=
          ConditionLevel::poor ||
      humidity_high.evaluate(inputs(700.0F, 21.0F, 57.0F), 10).comfort.level !=
          ConditionLevel::poor ||
      humidity_high.evaluate(inputs(700.0F, 21.0F, 57.0F), 120'010).comfort.level !=
          ConditionLevel::fair) {
    return false;
  }

  AttentionEvaluator humidity_low;
  return humidity_low.evaluate(inputs(700.0F, 21.0F, 22.0F), 0).comfort.level ==
             ConditionLevel::poor &&
         humidity_low.evaluate(inputs(700.0F, 21.0F, 27.9F), 1).comfort.level ==
             ConditionLevel::poor &&
         humidity_low.evaluate(inputs(700.0F, 21.0F, 28.0F), 10).comfort.level ==
             ConditionLevel::poor &&
         humidity_low.evaluate(inputs(700.0F, 21.0F, 28.0F), 120'010).comfort.level ==
             ConditionLevel::fair;
}

[[nodiscard]] bool test_hysteresis_and_reset() {
  AttentionEvaluator evaluator;
  if (evaluator.evaluate(inputs(700.0F), 0).co2.level != ConditionLevel::good ||
      evaluator.evaluate(inputs(1'200.0F), 1).co2.level != ConditionLevel::good ||
      evaluator.evaluate(inputs(1'200.0F), 30'000).co2.level != ConditionLevel::good ||
      evaluator.evaluate(inputs(1'200.0F), 30'001).co2.level != ConditionLevel::poor) {
    return false;
  }

  if (evaluator.evaluate(inputs(980.0F), 31'000).co2.level != ConditionLevel::poor ||
      evaluator.evaluate(inputs(980.0F), 200'000).co2.level != ConditionLevel::poor ||
      evaluator.evaluate(inputs(900.0F), 201'000).co2.level != ConditionLevel::poor ||
      evaluator.evaluate(inputs(900.0F), 321'000).co2.level != ConditionLevel::fair) {
    return false;
  }

  static_cast<void>(evaluator.evaluate(inputs(1'600.0F), 321'001));
  evaluator.reset();
  return evaluator.evaluate(inputs(1'600.0F), 321'002).co2.level == ConditionLevel::very_poor;
}

[[nodiscard]] bool test_quality_partial_and_actions() {
  AttentionEvaluator evaluator;
  AttentionInputs partial = inputs(1'200.0F, 21.0F, 40.0F);
  partial.relative_humidity = unavailable(CapabilityId::relative_humidity);
  const auto first = evaluator.evaluate(partial, 0);
  if (first.comfort.quality != MetricQuality::degraded ||
      first.comfort.reason != QualityReason::partial_inputs ||
      first.overall.quality != MetricQuality::degraded ||
      first.dominant_factor != FactorId::carbon_dioxide ||
      first.primary_action != ActionId::improve_ventilation_if_outdoor_air_allows) {
    return false;
  }

  AttentionEvaluator humidity_evaluator;
  const auto humid = humidity_evaluator.evaluate(inputs(700.0F, 21.0F, 65.0F), 0);
  if (humid.overall.level != ConditionLevel::poor ||
      humid.dominant_factor != FactorId::humidity_high ||
      humid.primary_action != ActionId::reduce_humidity) {
    return false;
  }

  AttentionEvaluator tie_evaluator;
  const auto tie = tie_evaluator.evaluate(inputs(1'200.0F, 28.0F, 40.0F), 0);
  if (tie.overall.level != ConditionLevel::poor ||
      tie.dominant_factor != FactorId::carbon_dioxide ||
      tie.primary_action != ActionId::improve_ventilation_if_outdoor_air_allows) {
    return false;
  }

  struct ActionCase {
    float temperature;
    float humidity;
    FactorId factor;
    ActionId action;
  };
  constexpr std::array<ActionCase, 4> action_cases{{
      {10.0F, 40.0F, FactorId::temperature_low, ActionId::warm_room},
      {32.0F, 40.0F, FactorId::temperature_high, ActionId::cool_room},
      {21.0F, 10.0F, FactorId::humidity_low, ActionId::increase_humidity_cautiously},
      {21.0F, 80.0F, FactorId::humidity_high, ActionId::reduce_humidity},
  }};
  for (const ActionCase& action_case : action_cases) {
    AttentionEvaluator action_evaluator;
    const auto snapshot =
        action_evaluator.evaluate(inputs(700.0F, action_case.temperature, action_case.humidity), 0);
    if (snapshot.dominant_factor != action_case.factor ||
        snapshot.primary_action != action_case.action) {
      return false;
    }
  }

  AttentionEvaluator unavailable_evaluator;
  AttentionInputs none{
      .carbon_dioxide = unavailable(CapabilityId::carbon_dioxide),
      .temperature = unavailable(CapabilityId::temperature),
      .relative_humidity = unavailable(CapabilityId::relative_humidity),
  };
  const auto missing = unavailable_evaluator.evaluate(none, 0);
  return !missing.overall.has_level && missing.overall.quality == MetricQuality::unavailable &&
         missing.primary_action == ActionId::none;
}

[[nodiscard]] bool test_derived_metric_contract() {
  AttentionEvaluator evaluator;
  const auto snapshot = evaluator.evaluate(inputs(900.0F), 123);
  if (snapshot.derived_metrics.size() != 5) {
    return false;
  }
  constexpr std::array<CapabilityId, 5> expected{
      CapabilityId::co2_condition,     CapabilityId::comfort_condition,
      CapabilityId::overall_attention, CapabilityId::dominant_factor,
      CapabilityId::primary_action,
  };
  for (std::size_t index = 0; index < expected.size(); ++index) {
    const Metric& metric = snapshot.derived_metrics[index];
    if (metric.capability != expected[index] || metric.kind != MetricKind::derived ||
        metric.timestamp_ms != 123 ||
        metric.provenance.producer_id != AttentionEvaluator::kProfileId ||
        metric.value.type != aqi::core::capability_descriptor(metric.capability).value_type) {
      return false;
    }
  }
  return true;
}

[[nodiscard]] bool test_stale_retains_explainable_level() {
  AttentionEvaluator evaluator;
  static_cast<void>(evaluator.evaluate(inputs(1'600.0F), 0));
  AttentionInputs stale = inputs(1'600.0F);
  stale.carbon_dioxide.quality = MetricQuality::stale;
  stale.carbon_dioxide.reason = QualityReason::input_stale;
  const auto result = evaluator.evaluate(stale, 20'000);
  return result.co2.has_level && result.co2.level == ConditionLevel::very_poor &&
         result.co2.quality == MetricQuality::stale;
}

}  // namespace

bool run_attention_tests() {
  return test_co2_boundaries() && test_comfort_boundaries() && test_hysteresis_and_reset() &&
         test_comfort_recovery_margins() && test_quality_partial_and_actions() &&
         test_stale_retains_explainable_level() && test_derived_metric_contract();
}
