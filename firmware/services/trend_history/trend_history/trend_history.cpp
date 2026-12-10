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

}  // namespace

std::optional<TrendPublication> TrendPublication::prepare(
    const core::StationSnapshot& model) noexcept {
  TrendPublication publication{};
  publication.created_at_ms_ = model.created_at_ms;
  for (std::size_t index = 0; index < kTrendCapabilities.size(); ++index) {
    const auto capability = kTrendCapabilities[index];
    const core::Metric* const metric = model.find_canonical(capability);
    if (metric == nullptr || !metric->has_value || !core::is_current(metric->quality)) {
      continue;
    }
    if (metric->kind != core::MetricKind::canonical ||
        !core::metric_value_is_valid_for_capability(capability, metric->value) ||
        metric->timestamp_ms > model.created_at_ms || metric->provenance.source_instance_id == 0U) {
      return std::nullopt;
    }
    publication.readings_[index] = {
        .timestamp_ms = metric->timestamp_ms,
        .source = metric->provenance.source_instance_id,
        .value = numeric_value(*metric),
        .quality = metric->quality,
        .reason = metric->reason,
    };
  }
  return publication;
}

TrendHistoryStatus TrendHistoryService::ingest(const core::StationSnapshot& model) noexcept {
  const auto publication = TrendPublication::prepare(model);
  return publication ? ingest(*publication) : TrendHistoryStatus::invalid_model;
}

TrendHistoryStatus TrendHistoryService::ingest(const TrendPublication& publication) noexcept {
  TrendHistoryStatus result = TrendHistoryStatus::ok;
  if (has_last_publication_ && publication.created_at_ms_ < last_publication_ms_) {
    reset();
    result = TrendHistoryStatus::restarted_after_time_discontinuity;
  }

  const std::uint64_t publication_bucket = bucket_number(publication.created_at_ms_);
  if (!initialized_) {
    begin_at(publication_bucket);
  } else {
    advance_to(publication_bucket);
  }
  last_publication_ms_ = publication.created_at_ms_;
  has_last_publication_ = true;

  bool mutated = false;
  for (std::size_t metric_index = 0; metric_index < publication.readings_.size(); ++metric_index) {
    const auto& reading = publication.readings_[metric_index];
    if (reading.source == 0U) {
      continue;
    }
    const auto reading_bucket = bucket_number(reading.timestamp_ms);
    if (reading_bucket < oldest_bucket_number_) {
      continue;
    }
    const auto source = reading.source;
    ObservationKey* const entry = observation_entry(metric_index, source);
    if (entry != nullptr && entry->source_instance_id == source &&
        entry->metric_index == metric_index && reading.timestamp_ms <= entry->timestamp_ms) {
      auto& active = storage_.buckets_[physical_index(bucket_count_ - 1U)];
      mutated = record_source(metric_index, source, active) || mutated;
      continue;
    }
    auto& bucket = storage_.buckets_[physical_index(
        static_cast<std::size_t>(reading_bucket - oldest_bucket_number_))];
    if (entry == nullptr || !add_reading(metric_index, bucket, reading)) {
      if (mutated) {
        bump_revision();
      }
      return TrendHistoryStatus::sample_capacity_exceeded;
    }
    if (reading_bucket < publication_bucket) {
      epoch_ = next_revision(epoch_);
    }
    *entry = {
        .timestamp_ms = reading.timestamp_ms,
        .source_instance_id = source,
        .metric_index = metric_index,
    };
    mutated = true;
  }

  if (mutated) {
    bump_revision();
  }
  return result;
}

TrendHistoryStatus TrendHistoryWriter::submit(const TrendPublication& publication,
                                              const bool writable) noexcept {
  if (!writable) {
    // shortcut: retain two missed publications, revisit the bound if target contention is longer.
    return pending_.push_back(publication) ? TrendHistoryStatus::deferred
                                           : TrendHistoryStatus::pending_full;
  }
  TrendHistoryStatus previous = TrendHistoryStatus::ok;
  for (const auto& pending : pending_.values()) {
    const auto result = service_.ingest(pending);
    if (result != TrendHistoryStatus::ok) {
      previous = result;
    }
  }
  pending_.clear();
  const auto result = service_.ingest(publication);
  return result == TrendHistoryStatus::ok ? previous : result;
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

TrendHistoryStatus TrendHistoryService::check_range(const TrendHistorySnapshot& snapshot_value,
                                                    const std::size_t offset,
                                                    const std::size_t count) const noexcept {
  if (snapshot_value.epoch != epoch_ ||
      snapshot_value.bucket_duration_ms != kTrendBucketDurationMs) {
    return TrendHistoryStatus::snapshot_expired;
  }
  if (count == 0U || offset >= snapshot_value.bucket_count ||
      count > snapshot_value.bucket_count - offset) {
    return TrendHistoryStatus::out_of_range;
  }
  const std::uint64_t number = snapshot_value.oldest_bucket_number + offset;
  const bool ends_at_capture =
      snapshot_value.has_active_bucket && offset + count == snapshot_value.bucket_count;
  const std::size_t stored_count = count - static_cast<std::size_t>(ends_at_capture);
  if (stored_count != 0U && (!initialized_ || number < oldest_bucket_number_ ||
                             number + stored_count > oldest_bucket_number_ + bucket_count_)) {
    return TrendHistoryStatus::snapshot_expired;
  }
  return TrendHistoryStatus::ok;
}

TrendHistoryStatus TrendHistoryService::read_bucket(const TrendHistorySnapshot& snapshot_value,
                                                    const std::size_t offset,
                                                    TrendBucket& output) const noexcept {
  const auto status = check_range(snapshot_value, offset, 1U);
  if (status != TrendHistoryStatus::ok) {
    return status;
  }
  if (snapshot_value.has_active_bucket && offset + 1U == snapshot_value.bucket_count) {
    output = snapshot_value.active_bucket;
    return TrendHistoryStatus::ok;
  }
  const std::uint64_t number = snapshot_value.oldest_bucket_number + offset;
  const std::size_t current_offset = static_cast<std::size_t>(number - oldest_bucket_number_);
  copy_stored_bucket(number, storage_.buckets_[physical_index(current_offset)], output);
  return TrendHistoryStatus::ok;
}

TrendHistoryStatus TrendHistoryService::read_metric_batch(
    const TrendHistorySnapshot& snapshot_value, const std::size_t offset,
    const std::span<TrendMetricAggregate> output, const std::size_t metric_index,
    TrendMetricOccupancy* const occupancy) const noexcept {
  if (metric_index >= kTrendMetricCount) {
    return TrendHistoryStatus::out_of_range;
  }
  const auto status = check_range(snapshot_value, offset, output.size());
  if (status != TrendHistoryStatus::ok) {
    return status;
  }
  for (std::size_t index = 0U; index < output.size(); ++index) {
    const std::size_t captured_offset = offset + index;
    if (snapshot_value.has_active_bucket && captured_offset + 1U == snapshot_value.bucket_count) {
      const auto& active = snapshot_value.active_bucket.metrics;
      output[index] = active[metric_index];
      if (occupancy != nullptr) {
        for (std::size_t metric = 0U; metric < kTrendMetricCount; ++metric) {
          (*occupancy)[metric] = (*occupancy)[metric] || active[metric].has_samples;
        }
      }
      continue;
    }
    const auto number = snapshot_value.oldest_bucket_number + captured_offset;
    const auto current_offset = static_cast<std::size_t>(number - oldest_bucket_number_);
    const auto& stored = storage_.buckets_[physical_index(current_offset)];
    output[index] = unpack_metric(stored, metric_index);
    if (occupancy != nullptr) {
      for (std::size_t metric = 0U; metric < kTrendMetricCount; ++metric) {
        (*occupancy)[metric] =
            (*occupancy)[metric] || (stored.counts_and_flags[metric] & kSampleCountMask) != 0U;
      }
    }
  }
  return TrendHistoryStatus::ok;
}

void TrendHistoryService::copy_stored_bucket(const std::uint64_t number, const StoredBucket& stored,
                                             TrendBucket& output) noexcept {
  output = {};
  output.start_ms = number * kTrendBucketDurationMs;
  output.end_ms = core::monotonic_deadline_after(output.start_ms, kTrendBucketDurationMs);
  for (std::size_t metric_index = 0; metric_index < kTrendMetricCount; ++metric_index) {
    output.metrics[metric_index] = unpack_metric(stored, metric_index);
  }
}

TrendMetricAggregate TrendHistoryService::unpack_metric(const StoredBucket& stored,
                                                        const std::size_t index) noexcept {
  const std::uint16_t encoded = stored.counts_and_flags[index];
  const std::uint16_t count = encoded & kSampleCountMask;
  const bool source_changed = (encoded & kSourceChangedFlag) != 0U;
  if (count == 0U) {
    return {.source_changed = source_changed};
  }
  return {.mean = stored.means[index],
          .minimum = stored.minimums[index],
          .maximum = stored.maximums[index],
          .sample_count = count,
          .worst_quality = stored.worst_qualities[index],
          .worst_reason = stored.worst_reasons[index],
          .has_samples = true,
          .source_changed = source_changed};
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

bool TrendHistoryService::add_reading(const std::size_t metric_index, StoredBucket& bucket,
                                      const TrendPublication::Reading& reading) noexcept {
  std::uint16_t& encoded = bucket.counts_and_flags[metric_index];
  const std::uint16_t count = encoded & kSampleCountMask;
  if (count >= kTrendMaximumSamplesPerMetricBucket) {
    return false;
  }

  const float value = reading.value;
  if (count == 0U) {
    ++populated_bucket_counts_[metric_index];
    bucket.means[metric_index] = value;
    bucket.minimums[metric_index] = value;
    bucket.maximums[metric_index] = value;
    bucket.worst_qualities[metric_index] = reading.quality;
    bucket.worst_reasons[metric_index] = reading.reason;
  } else {
    const float next_count = static_cast<float>(count + 1U);
    bucket.means[metric_index] += (value - bucket.means[metric_index]) / next_count;
    bucket.minimums[metric_index] = std::min(bucket.minimums[metric_index], value);
    bucket.maximums[metric_index] = std::max(bucket.maximums[metric_index], value);
    if (worse_than(reading.quality, reading.reason, bucket.worst_qualities[metric_index],
                   bucket.worst_reasons[metric_index])) {
      bucket.worst_qualities[metric_index] = reading.quality;
      bucket.worst_reasons[metric_index] = reading.reason;
    }
  }

  encoded = static_cast<std::uint16_t>((encoded & kSourceChangedFlag) | (count + 1U));
  static_cast<void>(record_source(metric_index, reading.source, bucket));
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
    case TrendHistoryStatus::deferred:
      return "deferred";
    case TrendHistoryStatus::pending_full:
      return "pending_full";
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
