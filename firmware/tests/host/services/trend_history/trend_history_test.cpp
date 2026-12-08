#include "enenra/history/trend_history.h"

#include <doctest/doctest.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>

namespace {

namespace core = enenra::core;
namespace history = enenra::history;

[[nodiscard]] core::Metric metric(
    const core::CapabilityId capability, const float value,
    const core::MonotonicTimeMs timestamp_ms, const std::uint64_t source_instance_id = 1U,
    const core::MetricQuality quality = core::MetricQuality::valid,
    const core::QualityReason reason = core::QualityReason::none) noexcept {
  return {
      .capability = capability,
      .value = core::MetricValue::from_float(value),
      .timestamp_ms = timestamp_ms,
      .quality = quality,
      .reason = reason,
      .kind = core::MetricKind::canonical,
      .provenance = {.producer_id = "test", .source_instance_id = source_instance_id},
      .has_value = true,
  };
}

[[nodiscard]] core::Metric uint_metric(const core::CapabilityId capability,
                                       const std::uint32_t value,
                                       const core::MonotonicTimeMs timestamp_ms,
                                       const std::uint64_t source_instance_id = 1U) noexcept {
  core::Metric result = metric(capability, 0.0F, timestamp_ms, source_instance_id);
  result.value = core::MetricValue::from_uint32(value);
  return result;
}

[[nodiscard]] core::StationSnapshot model(const core::MonotonicTimeMs created_at_ms,
                                          const core::Metric& first) noexcept {
  core::StationSnapshot result{};
  result.created_at_ms = created_at_ms;
  CHECK(result.canonical_metrics.push_back(first));
  return result;
}

[[nodiscard]] history::TrendBucket read_bucket(const history::TrendHistoryService& service,
                                               const std::size_t offset) {
  history::TrendBucket result{};
  CHECK_EQ(service.read_bucket(service.snapshot(), offset, result),
           history::TrendHistoryStatus::ok);
  return result;
}

[[nodiscard]] std::size_t metric_index(const core::CapabilityId capability) noexcept {
  for (std::size_t index = 0; index < history::kTrendCapabilities.size(); ++index) {
    if (history::kTrendCapabilities[index] == capability) {
      return index;
    }
  }
  return history::kTrendCapabilities.size();
}

}  // namespace

TEST_CASE("trend history profile has exact fixed capacity and RAM bound") {
  CHECK_EQ(history::kTrendBucketCapacity, 288U);
  CHECK_EQ(history::kTrendBucketDurationMs, 300'000U);
  CHECK_EQ(history::kTrendCapabilities.size(), 10U);
  CHECK_EQ(history::kTrendCapabilities[0], core::CapabilityId::carbon_dioxide);
  CHECK_EQ(history::kTrendCapabilities[1], core::CapabilityId::pm_mass_concentration_2_5);
  CHECK_EQ(history::kTrendCapabilities[2], core::CapabilityId::pm_mass_concentration_10);
  CHECK_EQ(history::kTrendCapabilities[3], core::CapabilityId::total_volatile_organic_compounds);
  CHECK_EQ(history::kTrendCapabilities[4], core::CapabilityId::temperature);
  CHECK_EQ(history::kTrendCapabilities[5], core::CapabilityId::relative_humidity);
  CHECK_EQ(history::kTrendCapabilities[6], core::CapabilityId::atmospheric_pressure);
  CHECK_EQ(history::kTrendCapabilities[7], core::CapabilityId::voc_index);
  CHECK_EQ(history::kTrendCapabilities[8], core::CapabilityId::nox_index);
  CHECK_EQ(history::kTrendCapabilities[9], core::CapabilityId::formaldehyde);
  CHECK_EQ(sizeof(history::TrendHistoryStorage), history::kTrendHistoryBackingStorageBytes);
  CHECK_LE(sizeof(history::TrendHistoryService), history::kTrendHistoryMaximumHotStateBytes);
  CHECK_LE(sizeof(history::TrendHistoryStorage) + sizeof(history::TrendHistoryService),
           history::kTrendHistoryMaximumStorageBytes);
}

TEST_CASE("history aggregates usable canonical observations and suppresses duplicates") {
  history::TrendHistoryStorage storage{};
  history::TrendHistoryService service{storage};
  const std::size_t temperature_index = metric_index(core::CapabilityId::temperature);

  core::StationSnapshot first =
      model(10'000U, metric(core::CapabilityId::temperature, 20.0F, 9'000U));
  CHECK_EQ(service.ingest(first), history::TrendHistoryStatus::ok);
  CHECK_EQ(service.ingest(first), history::TrendHistoryStatus::ok);

  core::StationSnapshot second = model(
      11'000U, metric(core::CapabilityId::temperature, 24.0F, 11'000U, 1U,
                      core::MetricQuality::degraded, core::QualityReason::accuracy_not_guaranteed));
  CHECK_EQ(service.ingest(second), history::TrendHistoryStatus::ok);

  const history::TrendBucket bucket = read_bucket(service, 0U);
  const history::TrendMetricAggregate& aggregate = bucket.metrics[temperature_index];
  CHECK(aggregate.has_samples);
  CHECK_EQ(aggregate.sample_count, 2U);
  CHECK_EQ(aggregate.minimum, doctest::Approx(20.0F));
  CHECK_EQ(aggregate.mean, doctest::Approx(22.0F));
  CHECK_EQ(aggregate.maximum, doctest::Approx(24.0F));
  CHECK_EQ(aggregate.worst_quality, core::MetricQuality::degraded);
  CHECK_EQ(aggregate.worst_reason, core::QualityReason::accuracy_not_guaranteed);
  CHECK_FALSE(aggregate.source_changed);
}

TEST_CASE("history retains all configured metrics and explicit gaps") {
  history::TrendHistoryStorage storage{};
  history::TrendHistoryService service{storage};
  core::StationSnapshot snapshot{};
  snapshot.created_at_ms = 100'000U;
  for (std::size_t index = 0; index < history::kTrendCapabilities.size(); ++index) {
    const core::CapabilityId capability = history::kTrendCapabilities[index];
    const core::Metric sample =
        core::capability_descriptor(capability).value_type == core::ValueType::uint32
            ? uint_metric(capability, 100U + index, 99'000U)
            : metric(capability, 10.0F + static_cast<float>(index), 99'000U);
    CHECK(snapshot.canonical_metrics.push_back(sample));
  }
  CHECK_EQ(service.ingest(snapshot), history::TrendHistoryStatus::ok);

  history::TrendBucket bucket = read_bucket(service, 0U);
  for (const history::TrendMetricAggregate& aggregate : bucket.metrics) {
    CHECK(aggregate.has_samples);
    CHECK_EQ(aggregate.sample_count, 1U);
  }

  core::StationSnapshot unavailable{};
  unavailable.created_at_ms = history::kTrendBucketDurationMs + 1U;
  core::Metric stale =
      metric(core::CapabilityId::temperature, 99.0F, history::kTrendBucketDurationMs + 1U);
  stale.quality = core::MetricQuality::stale;
  stale.reason = core::QualityReason::input_stale;
  CHECK(unavailable.canonical_metrics.push_back(stale));
  CHECK_EQ(service.ingest(unavailable), history::TrendHistoryStatus::ok);
  bucket = read_bucket(service, 1U);
  for (const history::TrendMetricAggregate& aggregate : bucket.metrics) {
    CHECK_FALSE(aggregate.has_samples);
    CHECK_EQ(aggregate.sample_count, 0U);
    CHECK_EQ(aggregate.worst_quality, core::MetricQuality::unavailable);
    CHECK_EQ(aggregate.worst_reason, core::QualityReason::no_current_input);
  }
}

TEST_CASE("history replays pending publications in order across a bucket boundary") {
  history::TrendHistoryStorage storage{};
  history::TrendHistoryService service{storage};
  history::TrendHistoryWriter writer{service};
  const auto capability = core::CapabilityId::carbon_dioxide;
  const auto submit = [&](const core::MonotonicTimeMs time, const float value,
                          const bool writable) {
    const auto input =
        history::TrendPublication::prepare(model(time, metric(capability, value, time, 1)));
    CHECK(input.has_value());
    return input ? writer.submit(*input, writable) : history::TrendHistoryStatus::invalid_model;
  };
  constexpr auto boundary = history::kTrendBucketDurationMs;
  CHECK_EQ(submit(boundary - 2U, 500.0F, false), history::TrendHistoryStatus::deferred);
  CHECK_EQ(submit(boundary - 1U, 700.0F, false), history::TrendHistoryStatus::deferred);
  CHECK_EQ(submit(boundary, 900.0F, false), history::TrendHistoryStatus::pending_full);
  CHECK_EQ(service.snapshot().bucket_count, 0U);
  CHECK_EQ(submit(boundary + 1U, 600.0F, true), history::TrendHistoryStatus::ok);
  const auto index = metric_index(capability);
  const auto previous = read_bucket(service, 0U).metrics[index];
  const auto current = read_bucket(service, 1U).metrics[index];
  CHECK_EQ(previous.sample_count, 2U);
  CHECK_EQ(previous.mean, 600.0F);
  CHECK_EQ(current.sample_count, 1U);
  CHECK_EQ(submit(boundary + 1U, 600.0F, true), history::TrendHistoryStatus::ok);
  CHECK_EQ(read_bucket(service, 1U).metrics[index].sample_count, 1U);
}

TEST_CASE("fallback deduplicates per source and late samples expire completed snapshots") {
  history::TrendHistoryStorage storage{};
  history::TrendHistoryService service{storage};
  const auto capability = core::CapabilityId::temperature;
  const auto first = metric(capability, 20.0F, 100U, 1U);
  CHECK_EQ(service.ingest(model(100U, first)), history::TrendHistoryStatus::ok);
  CHECK_EQ(service.ingest(model(200U, metric(capability, 26.0F, 200U, 2U))),
           history::TrendHistoryStatus::ok);
  CHECK_EQ(service.ingest(model(300U, first)), history::TrendHistoryStatus::ok);
  auto aggregate = read_bucket(service, 0U).metrics[metric_index(capability)];
  CHECK_EQ(aggregate.sample_count, 2U);
  CHECK_EQ(aggregate.mean, 23.0F);
  core::StationSnapshot next{};
  next.created_at_ms = history::kTrendBucketDurationMs;
  CHECK_EQ(service.ingest(next), history::TrendHistoryStatus::ok);
  const auto captured = service.snapshot();
  CHECK_EQ(service.ingest(model(next.created_at_ms + 1U, metric(capability, 32.0F, 350U, 1U))),
           history::TrendHistoryStatus::ok);
  history::TrendBucket output{};
  CHECK_EQ(service.read_bucket(captured, 0U, output),
           history::TrendHistoryStatus::snapshot_expired);
  aggregate = read_bucket(service, 0U).metrics[metric_index(capability)];
  CHECK_EQ(aggregate.sample_count, 3U);
  CHECK_EQ(aggregate.mean, 26.0F);
}

TEST_CASE("source transitions remain visible across bucket boundaries") {
  history::TrendHistoryStorage storage{};
  history::TrendHistoryService service{storage};
  const std::size_t co2_index = metric_index(core::CapabilityId::carbon_dioxide);
  CHECK_EQ(service.ingest(
               model(1'000U, metric(core::CapabilityId::carbon_dioxide, 500.0F, 1'000U, 11U))),
           history::TrendHistoryStatus::ok);
  CHECK_EQ(service.ingest(model(history::kTrendBucketDurationMs + 1U,
                                metric(core::CapabilityId::carbon_dioxide, 510.0F,
                                       history::kTrendBucketDurationMs + 1U, 22U))),
           history::TrendHistoryStatus::ok);

  const history::TrendBucket bucket = read_bucket(service, 1U);
  CHECK(bucket.metrics[co2_index].has_samples);
  CHECK(bucket.metrics[co2_index].source_changed);
}

TEST_CASE("history creates bounded gaps and overwrites the oldest bucket") {
  history::TrendHistoryStorage storage{};
  history::TrendHistoryService service{storage};
  CHECK_EQ(service.ingest(model(0U, metric(core::CapabilityId::temperature, 20.0F, 0U))),
           history::TrendHistoryStatus::ok);
  const auto temperature = metric_index(core::CapabilityId::temperature);
  CHECK(service.snapshot().has_samples[temperature]);

  for (std::size_t number = 1U; number <= history::kTrendBucketCapacity; ++number) {
    const core::MonotonicTimeMs timestamp = number * history::kTrendBucketDurationMs;
    CHECK_EQ(service.ingest(
                 model(timestamp, metric(core::CapabilityId::relative_humidity, 20.0F, timestamp))),
             history::TrendHistoryStatus::ok);
  }

  const history::TrendHistorySnapshot snapshot = service.snapshot();
  CHECK_EQ(snapshot.bucket_count, history::kTrendBucketCapacity);
  CHECK_EQ(snapshot.oldest_bucket_number, 1U);
  CHECK_FALSE(snapshot.has_samples[temperature]);
  CHECK(snapshot.has_samples[metric_index(core::CapabilityId::relative_humidity)]);
  const history::TrendBucket oldest = read_bucket(service, 0U);
  const history::TrendBucket newest = read_bucket(service, history::kTrendBucketCapacity - 1U);
  CHECK_EQ(oldest.start_ms, history::kTrendBucketDurationMs);
  CHECK_EQ(newest.start_ms, history::kTrendBucketCapacity * history::kTrendBucketDurationMs);

  history::TrendHistoryStorage jumped_storage{};
  history::TrendHistoryService jumped{jumped_storage};
  CHECK_EQ(jumped.ingest(model(0U, metric(core::CapabilityId::temperature, 20.0F, 0U))),
           history::TrendHistoryStatus::ok);
  const core::MonotonicTimeMs late = 3U * history::kTrendBucketDurationMs;
  CHECK_EQ(jumped.ingest(model(late, metric(core::CapabilityId::temperature, 23.0F, late))),
           history::TrendHistoryStatus::ok);
  CHECK_EQ(jumped.snapshot().bucket_count, 4U);
  CHECK_FALSE(
      read_bucket(jumped, 1U).metrics[metric_index(core::CapabilityId::temperature)].has_samples);
  CHECK_FALSE(
      read_bucket(jumped, 2U).metrics[metric_index(core::CapabilityId::temperature)].has_samples);

  history::TrendHistoryStorage long_jump_storage{};
  history::TrendHistoryService long_jump{long_jump_storage};
  CHECK_EQ(long_jump.ingest(model(0U, metric(core::CapabilityId::temperature, 20.0F, 0U))),
           history::TrendHistoryStatus::ok);
  constexpr std::uint64_t target_bucket = 1'000U;
  const core::MonotonicTimeMs target_time = target_bucket * history::kTrendBucketDurationMs;
  CHECK_EQ(long_jump.ingest(model(
               target_time, metric(core::CapabilityId::relative_humidity, 21.0F, target_time))),
           history::TrendHistoryStatus::ok);
  CHECK_EQ(long_jump.snapshot().bucket_count, history::kTrendBucketCapacity);
  CHECK_EQ(long_jump.snapshot().oldest_bucket_number,
           target_bucket - history::kTrendBucketCapacity + 1U);
  CHECK_FALSE(long_jump.snapshot().has_samples[temperature]);
  CHECK(read_bucket(long_jump, history::kTrendBucketCapacity - 1U)
            .metrics[metric_index(core::CapabilityId::relative_humidity)]
            .has_samples);
}

TEST_CASE("backward monotonic discontinuity starts a safe new volatile epoch") {
  history::TrendHistoryStorage storage{};
  history::TrendHistoryService service{storage};
  constexpr core::MonotonicTimeMs near_wrap =
      std::numeric_limits<core::MonotonicTimeMs>::max() - 1'000U;
  CHECK_EQ(
      service.ingest(model(near_wrap, metric(core::CapabilityId::temperature, 20.0F, near_wrap))),
      history::TrendHistoryStatus::ok);
  CHECK_EQ(service.ingest(model(10U, metric(core::CapabilityId::temperature, 21.0F, 10U))),
           history::TrendHistoryStatus::restarted_after_time_discontinuity);
  CHECK_EQ(service.snapshot().bucket_count, 1U);
  CHECK_EQ(read_bucket(service, 0U).start_ms, 0U);
}

TEST_CASE("snapshot streams completed buckets and freezes its active bucket") {
  history::TrendHistoryStorage storage{};
  history::TrendHistoryService service{storage};
  CHECK_EQ(service.ingest(model(1'000U, metric(core::CapabilityId::temperature, 20.0F, 1'000U))),
           history::TrendHistoryStatus::ok);
  const core::MonotonicTimeMs next_bucket = history::kTrendBucketDurationMs;
  CHECK_EQ(service.ingest(
               model(next_bucket, metric(core::CapabilityId::temperature, 22.0F, next_bucket))),
           history::TrendHistoryStatus::ok);
  const history::TrendHistorySnapshot old_snapshot = service.snapshot();
  CHECK_EQ(service.ingest(model(next_bucket + 1'000U, metric(core::CapabilityId::temperature, 24.0F,
                                                             next_bucket + 1'000U))),
           history::TrendHistoryStatus::ok);
  history::TrendBucket output{};
  CHECK_EQ(service.read_bucket(old_snapshot, 0U, output), history::TrendHistoryStatus::ok);
  CHECK_EQ(output.metrics[metric_index(core::CapabilityId::temperature)].mean,
           doctest::Approx(20.0F));
  CHECK_EQ(service.read_bucket(old_snapshot, 1U, output), history::TrendHistoryStatus::ok);
  CHECK_EQ(output.metrics[metric_index(core::CapabilityId::temperature)].sample_count, 1U);
  CHECK_EQ(output.metrics[metric_index(core::CapabilityId::temperature)].mean,
           doctest::Approx(22.0F));
  CHECK_EQ(service.read_bucket(service.snapshot(), 2U, output),
           history::TrendHistoryStatus::out_of_range);

  for (std::size_t number = 2U; number <= history::kTrendBucketCapacity; ++number) {
    const core::MonotonicTimeMs timestamp = number * history::kTrendBucketDurationMs;
    CHECK_EQ(
        service.ingest(model(timestamp, metric(core::CapabilityId::temperature, 22.0F, timestamp))),
        history::TrendHistoryStatus::ok);
  }
  CHECK_EQ(service.read_bucket(old_snapshot, 0U, output),
           history::TrendHistoryStatus::snapshot_expired);
  CHECK_EQ(service.read_bucket(old_snapshot, 1U, output), history::TrendHistoryStatus::ok);

  const history::TrendHistorySnapshot before_reset = service.snapshot();

  service.reset();
  CHECK_EQ(service.snapshot().bucket_count, 0U);
  CHECK_EQ(service.read_bucket(before_reset, 1U, output),
           history::TrendHistoryStatus::snapshot_expired);
  CHECK_EQ(service.read_bucket(service.snapshot(), 0U, output),
           history::TrendHistoryStatus::out_of_range);
}

TEST_CASE("invalid current canonical input cannot mutate history") {
  history::TrendHistoryStorage storage{};
  history::TrendHistoryService service{storage};
  core::Metric invalid = metric(core::CapabilityId::temperature, 20.0F, 2'000U);
  invalid.provenance.source_instance_id = 0U;
  const core::StationSnapshot invalid_model = model(1'000U, invalid);
  CHECK_EQ(service.ingest(invalid_model), history::TrendHistoryStatus::invalid_model);
  CHECK_EQ(service.snapshot().bucket_count, 0U);
}
