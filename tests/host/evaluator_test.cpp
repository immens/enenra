#include "aqi/core/evaluator.h"

#include <array>
#include <cstdint>
#include <span>
#include <string_view>

#include "aqi/core/attention.h"
#include "pipeline_test.h"

namespace {

using aqi::core::BoundedVector;
using aqi::core::CapabilityId;
using aqi::core::ConditionLevel;
using aqi::core::EvaluationStatus;
using aqi::core::EvaluatorDescriptor;
using aqi::core::EvaluatorPipeline;
using aqi::core::EvaluatorTrigger;
using aqi::core::IEvaluator;
using aqi::core::Metric;
using aqi::core::MetricKind;
using aqi::core::MetricQuality;
using aqi::core::MetricValue;
using aqi::core::PipelineStatus;
using aqi::core::QualityReason;

[[nodiscard]] Metric metric(const CapabilityId capability, const float value = 700.0F) {
  return Metric{
      .capability = capability,
      .value = MetricValue::from_float(value),
      .timestamp_ms = 1,
      .quality = MetricQuality::valid,
      .reason = QualityReason::none,
      .kind = MetricKind::canonical,
      .provenance = {"test", 1, aqi::core::capability_bit(capability)},
      .has_value = true,
  };
}

class FakeEvaluator final : public IEvaluator {
 public:
  FakeEvaluator(const std::string_view id, const CapabilityId required, const CapabilityId output,
                const std::uint8_t execution_marker,
                BoundedVector<std::uint8_t, 8>& execution_log) noexcept
      : required_{required},
        outputs_{output},
        descriptor_{.evaluator_id = id,
                    .required_inputs = required_,
                    .optional_inputs = {},
                    .outputs = outputs_,
                    .trigger = EvaluatorTrigger::input_update},
        execution_marker_(execution_marker),
        execution_log_(&execution_log) {}

  [[nodiscard]] const EvaluatorDescriptor& descriptor() const noexcept override {
    return descriptor_;
  }

  [[nodiscard]] EvaluationStatus evaluate(
      const std::span<const Metric> inputs, const aqi::core::MonotonicTimeMs now_ms,
      BoundedVector<Metric, aqi::core::kMaximumEvaluatorOutputs>& outputs) noexcept override {
    if (inputs.size() != 1 || inputs[0].capability != required_[0] ||
        !execution_log_->push_back(execution_marker_)) {
      return EvaluationStatus::invalid_input;
    }
    outputs.clear();
    const Metric output{
        .capability = outputs_[0],
        .value = MetricValue::from_condition(ConditionLevel::good),
        .timestamp_ms = now_ms,
        .quality = MetricQuality::valid,
        .reason = QualityReason::none,
        .kind = MetricKind::derived,
        .provenance = {descriptor_.evaluator_id, 0,
                       aqi::core::capability_bit(inputs[0].capability)},
        .has_value = true,
    };
    return outputs.push_back(output) ? EvaluationStatus::ok : EvaluationStatus::capacity_exceeded;
  }

  void reset() noexcept override { ++reset_count_; }
  [[nodiscard]] std::uint32_t reset_count() const noexcept { return reset_count_; }

 private:
  std::array<CapabilityId, 1> required_;
  std::array<CapabilityId, 1> outputs_;
  EvaluatorDescriptor descriptor_;
  std::uint8_t execution_marker_;
  BoundedVector<std::uint8_t, 8>* execution_log_;
  std::uint32_t reset_count_{};
};

[[nodiscard]] bool test_dependency_order_and_reuse() {
  BoundedVector<std::uint8_t, 8> execution_log;
  FakeEvaluator first("first", CapabilityId::carbon_dioxide, CapabilityId::co2_condition, 1,
                      execution_log);
  FakeEvaluator second("second", CapabilityId::co2_condition, CapabilityId::overall_attention, 2,
                       execution_log);
  EvaluatorPipeline pipeline;
  const std::array<CapabilityId, 1> external{CapabilityId::carbon_dioxide};
  if (pipeline.add(second) != PipelineStatus::ok || pipeline.add(first) != PipelineStatus::ok ||
      pipeline.build(external) != PipelineStatus::ok || !pipeline.built() ||
      pipeline.build(external) != PipelineStatus::already_built) {
    return false;
  }

  const std::array<Metric, 1> inputs{metric(CapabilityId::carbon_dioxide)};
  if (pipeline.evaluate(inputs, 42) != PipelineStatus::ok ||
      pipeline.derived_outputs().size() != 2 || execution_log.size() != 2 ||
      execution_log[0] != 1 || execution_log[1] != 2 ||
      pipeline.derived_outputs()[0].capability != CapabilityId::co2_condition ||
      pipeline.derived_outputs()[1].capability != CapabilityId::overall_attention) {
    return false;
  }

  execution_log.clear();
  if (pipeline.evaluate(inputs, 43) != PipelineStatus::ok || execution_log.size() != 2 ||
      execution_log[0] != 1 || execution_log[1] != 2) {
    return false;
  }
  pipeline.reset_evaluators();
  return first.reset_count() == 1 && second.reset_count() == 1;
}

[[nodiscard]] bool test_graph_rejection() {
  BoundedVector<std::uint8_t, 8> log;
  FakeEvaluator duplicate_a("a", CapabilityId::carbon_dioxide, CapabilityId::co2_condition, 1, log);
  FakeEvaluator duplicate_b("b", CapabilityId::temperature, CapabilityId::co2_condition, 2, log);
  EvaluatorPipeline duplicate_pipeline;
  const std::array<CapabilityId, 2> duplicate_external{CapabilityId::carbon_dioxide,
                                                       CapabilityId::temperature};
  if (duplicate_pipeline.add(duplicate_a) != PipelineStatus::ok ||
      duplicate_pipeline.add(duplicate_b) != PipelineStatus::ok ||
      duplicate_pipeline.build(duplicate_external) != PipelineStatus::duplicate_output) {
    return false;
  }

  FakeEvaluator cycle_a("cycle_a", CapabilityId::comfort_condition, CapabilityId::co2_condition, 1,
                        log);
  FakeEvaluator cycle_b("cycle_b", CapabilityId::co2_condition, CapabilityId::comfort_condition, 2,
                        log);
  EvaluatorPipeline cycle_pipeline;
  const std::array<CapabilityId, 0> no_external{};
  if (cycle_pipeline.add(cycle_a) != PipelineStatus::ok ||
      cycle_pipeline.add(cycle_b) != PipelineStatus::ok ||
      cycle_pipeline.build(no_external) != PipelineStatus::cycle) {
    return false;
  }

  FakeEvaluator missing("missing", CapabilityId::temperature, CapabilityId::comfort_condition, 1,
                        log);
  EvaluatorPipeline missing_pipeline;
  const std::array<CapabilityId, 1> wrong_external{CapabilityId::carbon_dioxide};
  if (missing_pipeline.add(missing) != PipelineStatus::ok ||
      missing_pipeline.build(wrong_external) != PipelineStatus::missing_input) {
    return false;
  }

  EvaluatorPipeline unbuilt;
  const std::array<Metric, 0> no_metrics{};
  return unbuilt.evaluate(no_metrics, 0) == PipelineStatus::not_built &&
         unbuilt.derived_outputs().empty();
}

[[nodiscard]] bool test_attention_registration() {
  aqi::core::AttentionEvaluator attention;
  EvaluatorPipeline pipeline;
  constexpr std::array<CapabilityId, 3> external{
      CapabilityId::carbon_dioxide,
      CapabilityId::temperature,
      CapabilityId::relative_humidity,
  };
  if (pipeline.add(attention) != PipelineStatus::ok ||
      pipeline.build(external) != PipelineStatus::ok) {
    return false;
  }
  const std::array<Metric, 3> inputs{
      metric(CapabilityId::carbon_dioxide, 900.0F),
      metric(CapabilityId::temperature, 21.0F),
      metric(CapabilityId::relative_humidity, 40.0F),
  };
  return pipeline.evaluate(inputs, 10) == PipelineStatus::ok &&
         pipeline.derived_outputs().size() == 5 &&
         attention.last_snapshot().co2.level == ConditionLevel::fair;
}

}  // namespace

bool run_evaluator_pipeline_tests() {
  return test_dependency_order_and_reuse() && test_graph_rejection() &&
         test_attention_registration();
}
