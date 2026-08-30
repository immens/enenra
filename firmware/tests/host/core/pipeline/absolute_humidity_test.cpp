#include "enenra/evaluation/absolute_humidity.h"

#include <doctest/doctest.h>

#include <array>
#include <cstdint>

namespace {

using namespace enenra::core;

[[nodiscard]] Metric canonical(const CapabilityId capability, const float value,
                               const MonotonicTimeMs timestamp_ms,
                               const std::uint64_t source_instance_id,
                               const MetricQuality quality = MetricQuality::valid) {
  return {
      .capability = capability,
      .value = MetricValue::from_float(value),
      .timestamp_ms = timestamp_ms,
      .quality = quality,
      .reason =
          quality == MetricQuality::valid ? QualityReason::none : QualityReason::input_degraded,
      .kind = MetricKind::canonical,
      .provenance = {"test", source_instance_id, capability_bit(capability)},
      .has_value = true,
  };
}

TEST_CASE("absolute humidity uses the versioned Magnus formula and complete provenance") {
  enenra::evaluation::AbsoluteHumidityEvaluator evaluator;
  const std::array<Metric, 2> inputs{
      canonical(CapabilityId::temperature, 25.0F, 1'000, 0x1111),
      canonical(CapabilityId::relative_humidity, 50.0F, 900, 0x2222),
  };
  BoundedVector<Metric, kMaximumEvaluatorOutputs> outputs;
  CHECK_EQ(evaluator.evaluate(inputs, 1'000, outputs), EvaluationStatus::ok);
  CHECK_EQ(outputs.size(), 1);
  if (outputs.empty()) {
    return;
  }
  const Metric& result = outputs[0];
  const CapabilityDescriptor& descriptor = capability_descriptor(result.capability);
  CHECK_EQ(result.capability, CapabilityId::absolute_humidity);
  CHECK_EQ(descriptor.id, CapabilityId::absolute_humidity);
  CHECK_EQ(descriptor.value_type, ValueType::float32);
  CHECK_EQ(descriptor.unit, CanonicalUnit::grams_per_cubic_metre);
  CHECK_EQ(to_string(descriptor.unit), "g_per_m3");
  CHECK_EQ(result.kind, MetricKind::derived);
  CHECK_EQ(result.value.type, ValueType::float32);
  CHECK_EQ(result.value.float32_value, doctest::Approx(11.48F).epsilon(0.01));
  CHECK_EQ(result.timestamp_ms, 900);
  CHECK_EQ(result.quality, MetricQuality::valid);
  CHECK_EQ(result.provenance.producer_id,
           enenra::evaluation::AbsoluteHumidityEvaluator::kProfileId);
  CHECK_EQ(result.provenance.source_instance_id, 0x1111);
  CHECK_EQ(result.provenance.additional_source_instance_ids[0], 0x2222);
  CHECK_EQ(result.provenance.contributor_mask, capability_bit(CapabilityId::temperature) |
                                                   capability_bit(CapabilityId::relative_humidity));
  CHECK(result.has_value);
}

TEST_CASE("absolute humidity never improves contributor quality") {
  enenra::evaluation::AbsoluteHumidityEvaluator evaluator;
  BoundedVector<Metric, kMaximumEvaluatorOutputs> outputs;
  std::array<Metric, 2> inputs{
      canonical(CapabilityId::temperature, 20.0F, 100, 1, MetricQuality::degraded),
      canonical(CapabilityId::relative_humidity, 40.0F, 100, 2),
  };
  CHECK_EQ(evaluator.evaluate(inputs, 100, outputs), EvaluationStatus::ok);
  CHECK_EQ(outputs[0].quality, MetricQuality::degraded);
  CHECK_EQ(outputs[0].reason, QualityReason::input_degraded);
  CHECK(outputs[0].has_value);

  inputs[0].timestamp_ms = 101;
  CHECK_EQ(evaluator.evaluate(inputs, 100, outputs), EvaluationStatus::ok);
  CHECK_EQ(outputs[0].quality, MetricQuality::invalid);
  CHECK_FALSE(outputs[0].has_value);

  inputs[0].timestamp_ms = 100;
  inputs[1].value.float32_value = 101.0F;
  CHECK_EQ(evaluator.evaluate(inputs, 100, outputs), EvaluationStatus::ok);
  CHECK_EQ(outputs[0].quality, MetricQuality::invalid);
  CHECK_FALSE(outputs[0].has_value);
}

TEST_CASE("fixed provenance rejects a fifth distinct contributor") {
  MetricProvenance provenance{.producer_id = "derived"};
  CHECK(append_provenance_source(provenance, 1));
  CHECK(append_provenance_source(provenance, 2));
  CHECK(append_provenance_source(provenance, 3));
  CHECK(append_provenance_source(provenance, 4));
  CHECK_FALSE(append_provenance_source(provenance, 5));
  CHECK(append_provenance_source(provenance, 4));
}

}  // namespace
