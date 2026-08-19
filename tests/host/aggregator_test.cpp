#include "aqi/core/aggregator.h"

#include <cstdint>

#include "pipeline_test.h"

namespace {

using aqi::core::Aggregator;
using aqi::core::AggregatorStatus;
using aqi::core::CapabilityId;
using aqi::core::DriverState;
using aqi::core::Metric;
using aqi::core::MetricKind;
using aqi::core::MetricQuality;
using aqi::core::MetricValue;
using aqi::core::QualityReason;
using aqi::core::SourceCapabilityDescriptor;
using aqi::core::ValueType;

[[nodiscard]] SourceCapabilityDescriptor source(const char* id, const std::uint16_t priority) {
  return SourceCapabilityDescriptor{
      .capability = CapabilityId::carbon_dioxide,
      .source_id = id,
      .value_type = ValueType::float32,
      .minimum_value = 400.0F,
      .maximum_value = 5'000.0F,
      .freshness_ms = 15'000,
      .priority = priority,
      .evidence_id = "test",
  };
}

[[nodiscard]] Metric sample(const std::uint64_t instance, const float value,
                            const std::uint64_t timestamp, const MetricQuality quality) {
  return Metric{
      .capability = CapabilityId::carbon_dioxide,
      .value = MetricValue::from_float(value),
      .timestamp_ms = timestamp,
      .quality = quality,
      .reason =
          quality == MetricQuality::degraded ? QualityReason::warming_up : QualityReason::none,
      .kind = MetricKind::raw,
      .provenance = {"test_source", instance,
                     aqi::core::capability_bit(CapabilityId::carbon_dioxide)},
      .has_value = true,
  };
}

[[nodiscard]] bool test_profile_validation() {
  Aggregator aggregator;
  auto invalid_type = source("invalid_type", 20'000);
  invalid_type.value_type = ValueType::uint32;
  auto invalid_range = source("invalid_range", 20'000);
  invalid_range.minimum_value = 2.0F;
  invalid_range.maximum_value = 1.0F;
  auto invalid_freshness = source("invalid_freshness", 20'000);
  invalid_freshness.freshness_ms = 0;
  if (aggregator.add_source(source("invalid", 0), 1) != AggregatorStatus::invalid_priority ||
      aggregator.add_source(source("reserved", 65'535), 1) != AggregatorStatus::invalid_priority ||
      aggregator.add_source(source("zero_instance", 20'000), 0) !=
          AggregatorStatus::invalid_source_id ||
      aggregator.add_source(invalid_type, 1) != AggregatorStatus::invalid_descriptor ||
      aggregator.add_source(invalid_range, 1) != AggregatorStatus::invalid_descriptor ||
      aggregator.add_source(invalid_freshness, 1) != AggregatorStatus::invalid_descriptor ||
      aggregator.add_source(source("low", 30'000), 1) != AggregatorStatus::ok ||
      aggregator.add_source(source("duplicate_priority", 30'000), 2) !=
          AggregatorStatus::duplicate_priority ||
      aggregator.add_source(source("duplicate_source", 40'000), 1) !=
          AggregatorStatus::duplicate_source ||
      aggregator.add_source(source("high", 40'000), 2) != AggregatorStatus::ok) {
    return false;
  }
  return aggregator.source_count() == 2;
}

[[nodiscard]] bool test_selection_fallback_and_freshness() {
  Aggregator aggregator;
  if (aggregator.add_source(source("low", 30'000), 1) != AggregatorStatus::ok ||
      aggregator.add_source(source("high", 40'000), 2) != AggregatorStatus::ok) {
    return false;
  }
  aggregator.set_driver_state(1, DriverState::operational);
  aggregator.set_driver_state(2, DriverState::degraded);
  if (aggregator.ingest(sample(1, 800.0F, 1'000, MetricQuality::valid)) != AggregatorStatus::ok ||
      aggregator.ingest(sample(2, 900.0F, 1'000, MetricQuality::degraded)) !=
          AggregatorStatus::ok) {
    return false;
  }

  auto selected = aggregator.canonical(CapabilityId::carbon_dioxide, 1'000);
  if (!selected.metric.has_value || selected.metric.value.float32_value != 900.0F ||
      selected.metric.provenance.source_instance_id != 2 || !selected.source_changed) {
    return false;
  }

  aggregator.set_driver_state(2, DriverState::failed);
  selected = aggregator.canonical(CapabilityId::carbon_dioxide, 1'001);
  if (selected.metric.provenance.source_instance_id != 1 || !selected.source_changed ||
      selected.previous_source_instance_id != 2) {
    return false;
  }

  aggregator.set_driver_state(2, DriverState::operational);
  if (aggregator.ingest(sample(2, 850.0F, 2'000, MetricQuality::valid)) != AggregatorStatus::ok) {
    return false;
  }
  selected = aggregator.canonical(CapabilityId::carbon_dioxide, 2'000);
  if (selected.metric.provenance.source_instance_id != 2 || !selected.source_changed) {
    return false;
  }

  selected = aggregator.canonical(CapabilityId::carbon_dioxide, 17'001);
  if (!selected.metric.has_value || selected.metric.quality != MetricQuality::stale ||
      selected.metric.reason != QualityReason::input_stale ||
      selected.metric.provenance.source_instance_id != 2 || !selected.source_changed) {
    return false;
  }
  selected = aggregator.canonical(CapabilityId::carbon_dioxide, 17'002);
  return selected.metric.has_value && selected.metric.quality == MetricQuality::stale &&
         !selected.source_changed;
}

[[nodiscard]] bool test_ingest_rejection() {
  Aggregator aggregator;
  if (aggregator.add_source(source("source", 30'000), 1) != AggregatorStatus::ok) {
    return false;
  }
  if (aggregator.ingest(sample(2, 700.0F, 1'000, MetricQuality::valid)) !=
      AggregatorStatus::unknown_source) {
    return false;
  }
  if (aggregator.ingest(sample(1, 700.0F, 2'000, MetricQuality::valid)) != AggregatorStatus::ok) {
    return false;
  }
  if (aggregator.ingest(sample(1, 700.0F, 3'000, MetricQuality::invalid)) !=
          AggregatorStatus::invalid_quality ||
      aggregator.ingest(sample(1, 700.0F, 1'000, MetricQuality::valid)) !=
          AggregatorStatus::out_of_order) {
    return false;
  }
  aggregator.set_driver_state(1, DriverState::operational);
  const auto retained = aggregator.canonical(CapabilityId::carbon_dioxide, 2'001);
  return retained.metric.timestamp_ms == 2'000 && retained.metric.quality == MetricQuality::valid;
}

}  // namespace

bool run_aggregator_tests() {
  return test_profile_validation() && test_selection_fallback_and_freshness() &&
         test_ingest_rejection();
}

int main() {
  return run_aggregator_tests() && run_attention_tests() && run_evaluator_pipeline_tests() ? 0 : 1;
}
