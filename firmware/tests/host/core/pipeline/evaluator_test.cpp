#include "enenra/core/evaluator.h"

#include <doctest/doctest.h>

#include <array>
#include <cstdint>
#include <span>
#include <string_view>

#include "enenra/core/attention.h"

namespace {

using enenra::core::BoundedVector;
using enenra::core::CapabilityId;
using enenra::core::ConditionLevel;
using enenra::core::EvaluationStatus;
using enenra::core::EvaluatorDescriptor;
using enenra::core::EvaluatorPipeline;
using enenra::core::EvaluatorTrigger;
using enenra::core::IEvaluator;
using enenra::core::Metric;
using enenra::core::MetricKind;
using enenra::core::MetricQuality;
using enenra::core::MetricValue;
using enenra::core::PipelineStatus;
using enenra::core::QualityReason;

[[nodiscard]] Metric metric(const CapabilityId capability, const float value = 700.0F) {
  return Metric{
      .capability = capability,
      .value = MetricValue::from_float(value),
      .timestamp_ms = 1,
      .quality = MetricQuality::valid,
      .reason = QualityReason::none,
      .kind = MetricKind::canonical,
      .provenance = {"test", 1, enenra::core::capability_bit(capability)},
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
      const std::span<const Metric> inputs, const enenra::core::MonotonicTimeMs now_ms,
      BoundedVector<Metric, enenra::core::kMaximumEvaluatorOutputs>& outputs) noexcept override {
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
                       enenra::core::capability_bit(inputs[0].capability)},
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

TEST_CASE("evaluator pipeline orders dependencies and supports reuse") {
  BoundedVector<std::uint8_t, 8> execution_log;
  FakeEvaluator first("first", CapabilityId::carbon_dioxide, CapabilityId::co2_condition, 1,
                      execution_log);
  FakeEvaluator second("second", CapabilityId::co2_condition, CapabilityId::overall_attention, 2,
                       execution_log);
  EvaluatorPipeline pipeline;
  const std::array<CapabilityId, 1> external{CapabilityId::carbon_dioxide};
  CHECK_EQ(pipeline.add(second), PipelineStatus::ok);
  CHECK_EQ(pipeline.add(first), PipelineStatus::ok);
  CHECK_EQ(pipeline.build(external), PipelineStatus::ok);
  CHECK(pipeline.built());
  CHECK_EQ(pipeline.build(external), PipelineStatus::already_built);

  const std::array<Metric, 1> inputs{metric(CapabilityId::carbon_dioxide)};
  CHECK_EQ(pipeline.evaluate(inputs, 42), PipelineStatus::ok);
  CHECK_EQ(pipeline.derived_outputs().size(), 2);
  CHECK_EQ(execution_log.size(), 2);
  if (pipeline.derived_outputs().size() == 2 && execution_log.size() == 2) {
    CHECK_EQ(execution_log[0], 1);
    CHECK_EQ(execution_log[1], 2);
    CHECK_EQ(pipeline.derived_outputs()[0].capability, CapabilityId::co2_condition);
    CHECK_EQ(pipeline.derived_outputs()[1].capability, CapabilityId::overall_attention);
  }

  execution_log.clear();
  CHECK_EQ(pipeline.evaluate(inputs, 43), PipelineStatus::ok);
  CHECK_EQ(execution_log.size(), 2);
  if (execution_log.size() == 2) {
    CHECK_EQ(execution_log[0], 1);
    CHECK_EQ(execution_log[1], 2);
  }
  pipeline.reset_evaluators();
  CHECK_EQ(first.reset_count(), 1);
  CHECK_EQ(second.reset_count(), 1);
}

TEST_CASE("evaluator pipeline rejects invalid dependency graphs") {
  BoundedVector<std::uint8_t, 8> log;
  FakeEvaluator duplicate_a("a", CapabilityId::carbon_dioxide, CapabilityId::co2_condition, 1, log);
  FakeEvaluator duplicate_b("b", CapabilityId::temperature, CapabilityId::co2_condition, 2, log);
  EvaluatorPipeline duplicate_pipeline;
  const std::array<CapabilityId, 2> duplicate_external{CapabilityId::carbon_dioxide,
                                                       CapabilityId::temperature};
  CHECK_EQ(duplicate_pipeline.add(duplicate_a), PipelineStatus::ok);
  CHECK_EQ(duplicate_pipeline.add(duplicate_b), PipelineStatus::ok);
  CHECK_EQ(duplicate_pipeline.build(duplicate_external), PipelineStatus::duplicate_output);

  FakeEvaluator cycle_a("cycle_a", CapabilityId::comfort_condition, CapabilityId::co2_condition, 1,
                        log);
  FakeEvaluator cycle_b("cycle_b", CapabilityId::co2_condition, CapabilityId::comfort_condition, 2,
                        log);
  EvaluatorPipeline cycle_pipeline;
  const std::array<CapabilityId, 0> no_external{};
  CHECK_EQ(cycle_pipeline.add(cycle_a), PipelineStatus::ok);
  CHECK_EQ(cycle_pipeline.add(cycle_b), PipelineStatus::ok);
  CHECK_EQ(cycle_pipeline.build(no_external), PipelineStatus::cycle);

  FakeEvaluator missing("missing", CapabilityId::temperature, CapabilityId::comfort_condition, 1,
                        log);
  EvaluatorPipeline missing_pipeline;
  const std::array<CapabilityId, 1> wrong_external{CapabilityId::carbon_dioxide};
  CHECK_EQ(missing_pipeline.add(missing), PipelineStatus::ok);
  CHECK_EQ(missing_pipeline.build(wrong_external), PipelineStatus::missing_input);

  EvaluatorPipeline unbuilt;
  const std::array<Metric, 0> no_metrics{};
  CHECK_EQ(unbuilt.evaluate(no_metrics, 0), PipelineStatus::not_built);
  CHECK(unbuilt.derived_outputs().empty());
}

TEST_CASE("attention evaluator registers in the evaluator pipeline") {
  enenra::core::AttentionEvaluator attention;
  EvaluatorPipeline pipeline;
  constexpr std::array<CapabilityId, 3> external{
      CapabilityId::carbon_dioxide,
      CapabilityId::temperature,
      CapabilityId::relative_humidity,
  };
  CHECK_EQ(pipeline.add(attention), PipelineStatus::ok);
  CHECK_EQ(pipeline.build(external), PipelineStatus::ok);
  const std::array<Metric, 3> inputs{
      metric(CapabilityId::carbon_dioxide, 900.0F),
      metric(CapabilityId::temperature, 21.0F),
      metric(CapabilityId::relative_humidity, 40.0F),
  };
  CHECK_EQ(pipeline.evaluate(inputs, 10), PipelineStatus::ok);
  CHECK_EQ(pipeline.derived_outputs().size(), 7);
  CHECK_EQ(attention.last_snapshot().co2.level, ConditionLevel::fair);
}

}  // namespace
