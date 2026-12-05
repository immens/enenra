#include "enenra/history/trend_history.h"

#include <algorithm>
#include <limits>

namespace enenra::history {
namespace {

[[nodiscard]] constexpr std::uint8_t reason_severity(const core::QualityReason reason) noexcept {
  switch (reason) {
    case core::QualityReason::none:
      return 0U;
    case core::QualityReason::warming_up:
    case core::QualityReason::warming_window:
      return 1U;
    case core::QualityReason::partial_inputs:
    case core::QualityReason::input_degraded:
      return 2U;
    case core::QualityReason::accuracy_not_guaranteed:
      return 3U;
    case core::QualityReason::input_stale:
    case core::QualityReason::no_current_input:
      return 4U;
    case core::QualityReason::transport_error:
    case core::QualityReason::crc_error:
    case core::QualityReason::input_invalid:
    case core::QualityReason::input_unavailable:
      return 5U;
  }
  return 5U;
}

[[nodiscard]] constexpr bool worse_than(const core::MetricQuality candidate_quality,
                                        const core::QualityReason candidate_reason,
                                        const core::MetricQuality current_quality,
                                        const core::QualityReason current_reason) noexcept {
  if (candidate_quality != current_quality) {
    return static_cast<std::uint8_t>(candidate_quality) >
           static_cast<std::uint8_t>(current_quality);
  }
  return reason_severity(candidate_reason) > reason_severity(current_reason);
}

[[nodiscard]] float numeric_value(const core::Metric& metric) noexcept {
  return metric.value.type == core::ValueType::float32
             ? metric.value.float32_value
             : static_cast<float>(metric.value.uint32_value);
}

[[nodiscard]] constexpr std::uint64_t bucket_number(
    const core::MonotonicTimeMs timestamp_ms) noexcept {
  return timestamp_ms / kTrendBucketDurationMs;
}

[[nodiscard]] constexpr std::uint64_t next_revision(const std::uint64_t revision) noexcept {
  return revision == std::numeric_limits<std::uint64_t>::max() ? 1U : revision + 1U;
}

[[nodiscard]] bool valid_history_model(const core::StationSnapshot& model) noexcept {
  return std::ranges::all_of(kTrendCapabilities, [&model](const core::CapabilityId capability) {
    const core::Metric* const metric = model.find_canonical(capability);
    if (metric == nullptr || !metric->has_value || !core::is_current(metric->quality)) {
      return true;
    }
    return metric->kind == core::MetricKind::canonical &&
           metric->value.type == core::capability_descriptor(metric->capability).value_type &&
           core::metric_value_is_valid_for_capability(metric->capability, metric->value) &&
           metric->timestamp_ms <= model.created_at_ms &&
           metric->provenance.source_instance_id != 0U;
  });
}

}  // namespace

TrendHistoryStatus TrendHistoryService::ingest(const core::StationSnapshot& model) noexcept {
  if (!valid_history_model(model)) {
    return TrendHistoryStatus::invalid_model;
  }

  TrendHistoryStatus result = TrendHistoryStatus::ok;
  if (has_last_publication_ && model.created_at_ms < last_publication_ms_) {
    reset();
    result = TrendHistoryStatus::restarted_after_time_discontinuity;
  }

  const std::uint64_t publication_bucket = bucket_number(model.created_at_ms);
  if (!initialized_) {
    begin_at(publication_bucket);
  } else {
    advance_to(publication_bucket);
  }
  last_publication_ms_ = model.created_at_ms;
  has_last_publication_ = true;

  bool mutated = false;
  for (std::size_t metric_index = 0; metric_index < kTrendCapabilities.size(); ++metric_index) {
    const core::Metric* const metric = model.find_canonical(kTrendCapabilities[metric_index]);
    if (metric == nullptr || !metric->has_value || !core::is_current(metric->quality)) {
      continue;
    }
    if (bucket_number(metric->timestamp_ms) < oldest_bucket_number_) {
      continue;
    }
    const auto source = metric->provenance.source_instance_id;
    ObservationKey* const entry = observation_entry(metric_index, source);
    if (entry != nullptr && entry->source_instance_id == source &&
        entry->metric_index == metric_index && metric->timestamp_ms <= entry->timestamp_ms) {
      auto& active = storage_.buckets_[physical_index(bucket_count_ - 1U)];
      mutated = record_source(metric_index, source, active) || mutated;
      continue;
    }
    if (entry == nullptr || !add_metric(metric_index, *metric)) {
      if (mutated) {
        bump_revision();
      }
      return TrendHistoryStatus::sample_capacity_exceeded;
    }
    if (bucket_number(metric->timestamp_ms) < publication_bucket) {
      epoch_ = next_revision(epoch_);
    }
    *entry = {
        .timestamp_ms = metric->timestamp_ms,
        .source_instance_id = metric->provenance.source_instance_id,
        .metric_index = metric_index,
    };
    mutated = true;
  }

  if (mutated) {
    bump_revision();
  }
  return result;
}

TrendHistoryService::ObservationKey* TrendHistoryService::observation_entry(
    const std::size_t metric_index, const std::uint64_t source) noexcept {
  ObservationKey* reusable = nullptr;
  for (auto& key : last_observations_) {
    if (key.source_instance_id == source && key.metric_index == metric_index) {
      return &key;
    }
    if (key.source_instance_id == 0U || bucket_number(key.timestamp_ms) < oldest_bucket_number_) {
      reusable = &key;
    }
  }
  return reusable;
}

void TrendHistoryService::reset() noexcept {
  for (StoredBucket& bucket : storage_.buckets_) {
    bucket = {};
  }
  last_observations_ = {};
  last_sources_ = {};
  populated_bucket_counts_ = {};
  oldest_bucket_number_ = 0U;
  last_publication_ms_ = 0U;
  oldest_index_ = 0U;
  bucket_count_ = 0U;
  initialized_ = false;
  has_last_publication_ = false;
  epoch_ = next_revision(epoch_);
  bump_revision();
}

TrendHistorySnapshot TrendHistoryService::snapshot() const noexcept {
  TrendHistorySnapshot result{
      .revision = revision_,
      .epoch = epoch_,
      .oldest_bucket_number = oldest_bucket_number_,
      .bucket_count = bucket_count_,
      .bucket_duration_ms = kTrendBucketDurationMs,
  };
  for (std::size_t index = 0U; index < kTrendMetricCount; ++index) {
    result.has_samples[index] = populated_bucket_counts_[index] != 0U;
  }
  if (bucket_count_ != 0U) {
    const std::size_t active_offset = bucket_count_ - 1U;
    copy_stored_bucket(oldest_bucket_number_ + active_offset,
                       storage_.buckets_[physical_index(active_offset)], result.active_bucket);
    result.has_active_bucket = true;
  }
  return result;
}

TrendHistoryStatus TrendHistoryService::read_bucket(const TrendHistorySnapshot& snapshot_value,
                                                    const std::size_t offset,
                                                    TrendBucket& output) const noexcept {
  if (snapshot_value.epoch != epoch_ ||
      snapshot_value.bucket_duration_ms != kTrendBucketDurationMs) {
    return TrendHistoryStatus::snapshot_expired;
  }
  if (offset >= snapshot_value.bucket_count) {
    return TrendHistoryStatus::out_of_range;
  }

  const std::uint64_t number = snapshot_value.oldest_bucket_number + offset;
  if (snapshot_value.has_active_bucket && offset + 1U == snapshot_value.bucket_count) {
    output = snapshot_value.active_bucket;
    return TrendHistoryStatus::ok;
  }
  if (!initialized_ || number < oldest_bucket_number_ ||
      number >= oldest_bucket_number_ + bucket_count_) {
    return TrendHistoryStatus::snapshot_expired;
  }
  const std::size_t current_offset = static_cast<std::size_t>(number - oldest_bucket_number_);
  copy_stored_bucket(number, storage_.buckets_[physical_index(current_offset)], output);
  return TrendHistoryStatus::ok;
}

void TrendHistoryService::copy_stored_bucket(const std::uint64_t number, const StoredBucket& stored,
                                             TrendBucket& output) noexcept {
  output = {};
  output.start_ms = number * kTrendBucketDurationMs;
  output.end_ms = core::monotonic_deadline_after(output.start_ms, kTrendBucketDurationMs);
  for (std::size_t metric_index = 0; metric_index < kTrendMetricCount; ++metric_index) {
    const std::uint16_t encoded = stored.counts_and_flags[metric_index];
    const std::uint16_t count = encoded & kSampleCountMask;
    TrendMetricAggregate& metric = output.metrics[metric_index];
    metric.source_changed = (encoded & kSourceChangedFlag) != 0U;
    if (count == 0U) {
      continue;
    }
    metric.mean = stored.means[metric_index];
    metric.minimum = stored.minimums[metric_index];
    metric.maximum = stored.maximums[metric_index];
    metric.sample_count = count;
    metric.worst_quality = stored.worst_qualities[metric_index];
    metric.worst_reason = stored.worst_reasons[metric_index];
    metric.has_samples = true;
  }
}

std::size_t TrendHistoryService::physical_index(const std::size_t logical_offset) const noexcept {
  return (oldest_index_ + logical_offset) % kTrendBucketCapacity;
}

void TrendHistoryService::begin_at(const std::uint64_t bucket_number_value) noexcept {
  oldest_bucket_number_ = bucket_number_value;
  oldest_index_ = 0U;
  bucket_count_ = 1U;
  storage_.buckets_[0] = {};
  initialized_ = true;
  bump_revision();
}

void TrendHistoryService::advance_to(const std::uint64_t bucket_number_value) noexcept {
  const std::uint64_t newest_bucket_number = oldest_bucket_number_ + bucket_count_ - 1U;
  if (bucket_number_value <= newest_bucket_number) {
    return;
  }

  const std::uint64_t delta = bucket_number_value - newest_bucket_number;
  if (delta >= kTrendBucketCapacity) {
    for (StoredBucket& bucket : storage_.buckets_) {
      bucket = {};
    }
    populated_bucket_counts_ = {};
    oldest_index_ = 0U;
    oldest_bucket_number_ = bucket_number_value - kTrendBucketCapacity + 1U;
    bucket_count_ = kTrendBucketCapacity;
    bump_revision();
    return;
  }

  for (std::uint64_t step = 0U; step < delta; ++step) {
    if (bucket_count_ < kTrendBucketCapacity) {
      storage_.buckets_[physical_index(bucket_count_)] = {};
      ++bucket_count_;
    } else {
      StoredBucket& oldest = storage_.buckets_[oldest_index_];
      for (std::size_t index = 0U; index < kTrendMetricCount; ++index) {
        if ((oldest.counts_and_flags[index] & kSampleCountMask) != 0U) {
          --populated_bucket_counts_[index];
        }
      }
      oldest = {};
      oldest_index_ = (oldest_index_ + 1U) % kTrendBucketCapacity;
      ++oldest_bucket_number_;
    }
  }
  bump_revision();
}

bool TrendHistoryService::add_metric(const std::size_t metric_index,
                                     const core::Metric& metric) noexcept {
  const std::uint64_t metric_bucket_number = bucket_number(metric.timestamp_ms);
  if (metric_bucket_number < oldest_bucket_number_ ||
      metric_bucket_number >= oldest_bucket_number_ + bucket_count_) {
    return true;
  }
  StoredBucket& bucket = storage_.buckets_[physical_index(
      static_cast<std::size_t>(metric_bucket_number - oldest_bucket_number_))];
  std::uint16_t& encoded = bucket.counts_and_flags[metric_index];
  const std::uint16_t count = encoded & kSampleCountMask;
  if (count >= kTrendMaximumSamplesPerMetricBucket) {
    return false;
  }

  const float value = numeric_value(metric);
  if (count == 0U) {
    ++populated_bucket_counts_[metric_index];
    bucket.means[metric_index] = value;
    bucket.minimums[metric_index] = value;
    bucket.maximums[metric_index] = value;
    bucket.worst_qualities[metric_index] = metric.quality;
    bucket.worst_reasons[metric_index] = metric.reason;
  } else {
    const float next_count = static_cast<float>(count + 1U);
    bucket.means[metric_index] += (value - bucket.means[metric_index]) / next_count;
    bucket.minimums[metric_index] = std::min(bucket.minimums[metric_index], value);
    bucket.maximums[metric_index] = std::max(bucket.maximums[metric_index], value);
    if (worse_than(metric.quality, metric.reason, bucket.worst_qualities[metric_index],
                   bucket.worst_reasons[metric_index])) {
      bucket.worst_qualities[metric_index] = metric.quality;
      bucket.worst_reasons[metric_index] = metric.reason;
    }
  }

  encoded = static_cast<std::uint16_t>((encoded & kSourceChangedFlag) | (count + 1U));
  static_cast<void>(record_source(metric_index, metric.provenance.source_instance_id, bucket));
  return true;
}

bool TrendHistoryService::record_source(const std::size_t metric_index, const std::uint64_t source,
                                        StoredBucket& bucket) noexcept {
  const bool source_changed =
      last_sources_[metric_index] != 0U && last_sources_[metric_index] != source;
  if (source_changed) {
    bucket.counts_and_flags[metric_index] |= kSourceChangedFlag;
  }
  last_sources_[metric_index] = source;
  return source_changed;
}

void TrendHistoryService::bump_revision() noexcept { revision_ = next_revision(revision_); }

const char* to_string(const TrendHistoryStatus status) noexcept {
  switch (status) {
    case TrendHistoryStatus::ok:
      return "ok";
    case TrendHistoryStatus::restarted_after_time_discontinuity:
      return "restarted_after_time_discontinuity";
    case TrendHistoryStatus::invalid_model:
      return "invalid_model";
    case TrendHistoryStatus::sample_capacity_exceeded:
      return "sample_capacity_exceeded";
    case TrendHistoryStatus::snapshot_expired:
      return "snapshot_expired";
    case TrendHistoryStatus::out_of_range:
      return "out_of_range";
  }
  return "invalid_status";
}

}  // namespace enenra::history
