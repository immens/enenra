#include "enenra/core/aggregator.h"

#include <doctest/doctest.h>

#include <cstdint>
#include <limits>

namespace {

using enenra::core::Aggregator;
using enenra::core::AggregatorStatus;
using enenra::core::CapabilityId;
using enenra::core::DriverState;
using enenra::core::Metric;
using enenra::core::MetricKind;
using enenra::core::MetricQuality;
using enenra::core::MetricValue;
using enenra::core::QualityReason;
using enenra::core::SourceCapabilityDescriptor;
using enenra::core::ValueType;

[[nodiscard]] SourceCapabilityDescriptor source(const char* id) {
  return SourceCapabilityDescriptor{
      .capability = CapabilityId::carbon_dioxide,
      .source_id = id,
      .value_type = ValueType::float32,
      .freshness_ms = 15'000,
      .evidence_id = "test",
  };
}

[[nodiscard]] Metric sample(const std::uint64_t instance, const float value,
                            const std::uint64_t timestamp, const MetricQuality quality,
                            const QualityReason reason = QualityReason::none) {
  return Metric{
      .capability = CapabilityId::carbon_dioxide,
      .value = MetricValue::from_float(value),
      .timestamp_ms = timestamp,
      .quality = quality,
      .reason = reason == QualityReason::none && quality == MetricQuality::degraded
                    ? QualityReason::warming_up
                    : reason,
      .kind = MetricKind::raw,
      .provenance = {"test_source", instance,
                     enenra::core::capability_bit(CapabilityId::carbon_dioxide)},
      .has_value = true,
  };
}

TEST_CASE("initializing warm-up frames remain diagnostic across driver state changes") {
  Aggregator aggregator;
  auto descriptor = source("sensor");
  descriptor.freshness_ms = 3'000;
  CHECK_EQ(aggregator.add_source(descriptor, 1, 0), AggregatorStatus::ok);
  aggregator.set_driver_state(1, DriverState::initializing);
  const auto warm = sample(1, 700.0F, 30'000, MetricQuality::degraded, QualityReason::warming_up);
  CHECK_EQ(aggregator.ingest(warm), AggregatorStatus::ok);
  aggregator.set_driver_state(1, DriverState::degraded);
  const auto result = aggregator.canonical(warm.capability, 33'000);
  CHECK_EQ(result.selected_source_instance_id, 0U);
  CHECK_FALSE(result.metric.has_value);

  aggregator.set_driver_state(1, DriverState::operational);
  CHECK_EQ(aggregator.ingest(sample(1, 690.0F, 29'999, MetricQuality::valid)),
           AggregatorStatus::out_of_order);
  CHECK_FALSE(aggregator.canonical(warm.capability, 33'000).metric.has_value);
  // An operational driver may publish usable values with a warm-up caveat.
  CHECK_EQ(aggregator.ingest(sample(1, 710.0F, 33'001, MetricQuality::degraded)),
           AggregatorStatus::ok);
  CHECK_EQ(aggregator.canonical(warm.capability, 33'001).selected_source_instance_id, 1U);

  aggregator.set_driver_state(1, DriverState::initializing);
  const auto retry = sample(1, 720.0F, 34'000, MetricQuality::degraded);
  CHECK_EQ(aggregator.ingest(retry), AggregatorStatus::ok);
  CHECK_FALSE(aggregator.canonical(warm.capability, 34'000).metric.has_value);
  aggregator.set_driver_state(1, DriverState::degraded);
  CHECK_EQ(aggregator.ingest(retry), AggregatorStatus::ok);
  CHECK_FALSE(aggregator.canonical(warm.capability, 38'000).metric.has_value);
  const auto fault =
      sample(1, 720.0F, 34'000, MetricQuality::invalid, QualityReason::input_invalid);
  CHECK_EQ(aggregator.ingest(fault), AggregatorStatus::ok);
  CHECK_EQ(aggregator.canonical(warm.capability, 38'001).metric.quality, MetricQuality::stale);
}

TEST_CASE("an explicit fault withdraws fresh readings until a new eligible frame") {
  Aggregator aggregator;
  CHECK_EQ(aggregator.add_source(source("sensor"), 1, 0), AggregatorStatus::ok);
  aggregator.set_driver_state(1, DriverState::operational);
  const auto current = [&] { return aggregator.canonical(CapabilityId::carbon_dioxide, 101); };
  CHECK_EQ(aggregator.ingest(sample(1, 700.0F, 100, MetricQuality::valid)), AggregatorStatus::ok);
  CHECK_EQ(current().selected_source_instance_id, 1U);
  CHECK_EQ(aggregator.ingest(
               sample(1, 700.0F, 100, MetricQuality::invalid, QualityReason::input_invalid)),
           AggregatorStatus::ok);
  CHECK_EQ(current().selected_source_instance_id, 0U);
  CHECK_EQ(current().metric.quality, MetricQuality::invalid);
  CHECK_EQ(aggregator.ingest(sample(1, 710.0F, 101, MetricQuality::valid)), AggregatorStatus::ok);
  CHECK_EQ(current().selected_source_instance_id, 1U);
  aggregator.clear();
  CHECK_EQ(aggregator.add_source(source("sensor"), 1, 0), AggregatorStatus::ok);
  aggregator.set_driver_state(1, DriverState::operational);
  CHECK_FALSE(current().metric.has_value);
  CHECK_EQ(current().previous_source_instance_id, 0U);
}

TEST_CASE("aggregator validates source profiles and uniqueness") {
  Aggregator aggregator;
  auto invalid_type = source("invalid_type");
  invalid_type.value_type = ValueType::uint32;
  auto invalid_freshness = source("invalid_freshness");
  invalid_freshness.freshness_ms = 0;
  CHECK_EQ(aggregator.add_source(source("zero_instance"), 0, 1),
           AggregatorStatus::invalid_source_id);
  CHECK_EQ(aggregator.add_source(invalid_type, 1, 1), AggregatorStatus::invalid_descriptor);
  CHECK_EQ(aggregator.add_source(invalid_freshness, 1, 1), AggregatorStatus::invalid_descriptor);
  CHECK_EQ(aggregator.add_source(source("preferred"), 1, 0), AggregatorStatus::ok);
  CHECK_EQ(aggregator.add_source(source("duplicate_rank"), 2, 0),
           AggregatorStatus::duplicate_preference_rank);
  CHECK_EQ(aggregator.add_source(source("duplicate_source"), 1, 1),
           AggregatorStatus::duplicate_source);
  CHECK_EQ(aggregator.add_source(source("fallback"), 2, 1), AggregatorStatus::ok);
  CHECK_EQ(aggregator.source_count(), 2);
}

TEST_CASE("aggregator selects first preference and falls back on failure") {
  Aggregator aggregator;
  CHECK_EQ(aggregator.add_source(source("fallback"), 1, 1), AggregatorStatus::ok);
  CHECK_EQ(aggregator.add_source(source("preferred"), 2, 0), AggregatorStatus::ok);
  aggregator.set_driver_state(1, DriverState::operational);
  aggregator.set_driver_state(2, DriverState::degraded);
  CHECK_EQ(aggregator.ingest(sample(1, 800.0F, 1'000, MetricQuality::valid)), AggregatorStatus::ok);
  CHECK_EQ(aggregator.ingest(sample(2, 900.0F, 1'000, MetricQuality::degraded)),
           AggregatorStatus::ok);

  auto selected = aggregator.canonical(CapabilityId::carbon_dioxide, 1'000);
  CHECK(selected.metric.has_value);
  CHECK_EQ(selected.metric.value.float32_value, 900.0F);
  CHECK_EQ(selected.metric.provenance.source_instance_id, 2);
  CHECK(selected.source_changed);
  CHECK_EQ(selected.selected_source_instance_id, 2U);
  CHECK_EQ(selected.preferred_source_instance_id, 2U);
  CHECK_FALSE(selected.using_fallback);

  aggregator.set_driver_state(2, DriverState::failed);
  selected = aggregator.canonical(CapabilityId::carbon_dioxide, 1'001);
  CHECK_EQ(selected.metric.provenance.source_instance_id, 1);
  CHECK(selected.source_changed);
  CHECK_EQ(selected.previous_source_instance_id, 2);
  CHECK_EQ(selected.selected_source_instance_id, 1U);
  CHECK_EQ(selected.preferred_source_instance_id, 2U);
  CHECK(selected.using_fallback);

  aggregator.set_driver_state(2, DriverState::operational);
  CHECK_EQ(aggregator.ingest(sample(2, 850.0F, 2'000, MetricQuality::valid)), AggregatorStatus::ok);
  selected = aggregator.canonical(CapabilityId::carbon_dioxide, 2'000);
  CHECK_EQ(selected.metric.provenance.source_instance_id, 2);
  CHECK(selected.source_changed);
  CHECK_EQ(selected.selected_source_instance_id, 2U);
  CHECK_EQ(selected.preferred_source_instance_id, 2U);
  CHECK_FALSE(selected.using_fallback);

  selected = aggregator.canonical(CapabilityId::carbon_dioxide, 17'000);
  CHECK_EQ(selected.selected_source_instance_id, 2U);
  CHECK_FALSE(selected.source_changed);

  selected = aggregator.canonical(CapabilityId::carbon_dioxide, 17'001);
  CHECK(selected.metric.has_value);
  CHECK_EQ(selected.metric.quality, MetricQuality::stale);
  CHECK_EQ(selected.metric.reason, QualityReason::input_stale);
  CHECK_EQ(selected.metric.provenance.source_instance_id, 2);
  CHECK(selected.source_changed);
  CHECK_EQ(selected.selected_source_instance_id, 0U);
  CHECK_EQ(selected.preferred_source_instance_id, 2U);
  CHECK_FALSE(selected.using_fallback);
  selected = aggregator.canonical(CapabilityId::carbon_dioxide, 17'002);
  CHECK(selected.metric.has_value);
  CHECK_EQ(selected.metric.quality, MetricQuality::stale);
  CHECK_FALSE(selected.source_changed);
}

TEST_CASE("aggregator rejects invalid and out-of-order samples") {
  Aggregator aggregator;
  CHECK_EQ(aggregator.add_source(source("source"), 1, 0), AggregatorStatus::ok);
  CHECK_EQ(aggregator.ingest(sample(2, 700.0F, 1'000, MetricQuality::valid)),
           AggregatorStatus::unknown_source);
  CHECK_EQ(aggregator.ingest(sample(1, 700.0F, 2'000, MetricQuality::valid)), AggregatorStatus::ok);
  CHECK_EQ(aggregator.ingest(sample(1, 700.0F, 3'000, MetricQuality::invalid)),
           AggregatorStatus::invalid_quality);
  CHECK_EQ(aggregator.ingest(sample(1, -1.0F, 3'000, MetricQuality::valid)),
           AggregatorStatus::invalid_value);
  CHECK_EQ(aggregator.ingest(
               sample(1, std::numeric_limits<float>::infinity(), 3'000, MetricQuality::valid)),
           AggregatorStatus::invalid_value);
  CHECK_EQ(aggregator.ingest(sample(1, 700.0F, 1'000, MetricQuality::valid)),
           AggregatorStatus::out_of_order);
  aggregator.set_driver_state(1, DriverState::operational);
  const auto retained = aggregator.canonical(CapabilityId::carbon_dioxide, 2'001);
  CHECK_EQ(retained.metric.timestamp_ms, 2'000);
  CHECK_EQ(retained.metric.quality, MetricQuality::valid);
}

TEST_CASE("aggregator preserves producer-owned degraded accuracy classification") {
  Aggregator aggregator;
  CHECK_EQ(aggregator.add_source(source("source"), 1, 0), AggregatorStatus::ok);
  aggregator.set_driver_state(1, DriverState::operational);
  CHECK_EQ(aggregator.ingest(sample(1, 3'541.34326F, 1'000, MetricQuality::degraded,
                                    QualityReason::accuracy_not_guaranteed)),
           AggregatorStatus::ok);
  const auto selected = aggregator.canonical(CapabilityId::carbon_dioxide, 1'000);
  CHECK(selected.metric.has_value);
  CHECK_EQ(selected.metric.value.float32_value, 3'541.34326F);
  CHECK_EQ(selected.metric.quality, MetricQuality::degraded);
  CHECK_EQ(selected.metric.reason, QualityReason::accuracy_not_guaranteed);
}

}  // namespace
