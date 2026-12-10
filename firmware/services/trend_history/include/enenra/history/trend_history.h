#pragma once

/// @file
/// @brief Fixed-capacity volatile trend history over complete station generations.

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>

#include "enenra/core/station_model.h"

namespace enenra::history {

inline constexpr core::MonotonicTimeMs kTrendBucketDurationMs = 5ULL * 60ULL * 1'000ULL;
inline constexpr std::size_t kTrendBucketCapacity = 288U;
inline constexpr std::size_t kTrendMetricCount = 10U;
inline constexpr std::size_t kTrendHistoryMaximumStorageBytes = 48U * 1'024U;
inline constexpr std::size_t kTrendHistoryBackingStorageBytes = 46'080U;
inline constexpr std::size_t kTrendHistoryMaximumHotStateBytes = 1'024U;
// The upper bit stores source-change evidence. The remaining 15 bits still permit more than 109
// unique observations per second for one capability over five minutes; maintained producers are at
// most 1 Hz, so this is a defensive representation bound rather than a normal operating limit.
inline constexpr std::uint16_t kTrendMaximumSamplesPerMetricBucket = 0x7FFFU;

inline constexpr std::array<core::CapabilityId, kTrendMetricCount> kTrendCapabilities{
    core::CapabilityId::carbon_dioxide,
    core::CapabilityId::pm_mass_concentration_2_5,
    core::CapabilityId::pm_mass_concentration_10,
    core::CapabilityId::total_volatile_organic_compounds,
    core::CapabilityId::temperature,
    core::CapabilityId::relative_humidity,
    core::CapabilityId::atmospheric_pressure,
    core::CapabilityId::voc_index,
    core::CapabilityId::nox_index,
    core::CapabilityId::formaldehyde,
};

enum class TrendHistoryStatus : std::uint8_t {
  ok,
  deferred,
  pending_full,
  restarted_after_time_discontinuity,
  invalid_model,
  sample_capacity_exceeded,
  snapshot_expired,
  out_of_range,
};

/// Validated input copied from one complete model before taking the Web reader's lock.
class TrendPublication final {
 public:
  [[nodiscard]] static std::optional<TrendPublication> prepare(
      const core::StationSnapshot& model) noexcept;

 private:
  friend class TrendHistoryService;

  struct Reading {
    core::MonotonicTimeMs timestamp_ms{};
    std::uint64_t source{};
    float value{};
    core::MetricQuality quality{};
    core::QualityReason reason{};
  };

  core::MonotonicTimeMs created_at_ms_{};
  std::array<Reading, kTrendMetricCount> readings_{};
};

/// One presentation-neutral aggregate copied out of the fixed ring.
///
/// A gap has has_samples=false, sample_count=0, quality=unavailable, and
/// reason=no_current_input. source_changed covers a canonical source transition either within this
/// bucket or from the preceding accepted observation, including a transition at a bucket boundary.
struct TrendMetricAggregate {
  float mean{};
  float minimum{};
  float maximum{};
  std::uint16_t sample_count{};
  core::MetricQuality worst_quality{core::MetricQuality::unavailable};
  core::QualityReason worst_reason{core::QualityReason::no_current_input};
  bool has_samples{};
  bool source_changed{};
};

/// One five-minute bucket returned into caller-owned bounded storage.
struct TrendBucket {
  core::MonotonicTimeMs start_ms{};
  core::MonotonicTimeMs end_ms{};
  std::array<TrendMetricAggregate, kTrendMetricCount> metrics{};
};

using TrendMetricOccupancy = std::array<bool, kTrendMetricCount>;

/// Revision-bound range descriptor for subsequent read_bucket() calls.
///
/// It owns the captured active bucket but no completed ring data. Completed buckets remain readable
/// until overwritten. Late updates to a completed bucket, reset or a monotonic discontinuity
/// invalidate the complete snapshot epoch. Callers must serialize ingest(), reset(), snapshot(),
/// and each read_bucket() operation, but shall not retain a per-client copy or backlog.
struct TrendHistorySnapshot {
  std::uint64_t revision{};
  std::uint64_t epoch{};
  std::uint64_t oldest_bucket_number{};
  std::size_t bucket_count{};
  core::MonotonicTimeMs bucket_duration_ms{kTrendBucketDurationMs};
  TrendBucket active_bucket{};
  TrendMetricOccupancy has_samples{};
  bool has_active_bucket{};
};

class TrendHistoryService;

/// Fixed bulk storage supplied by target composition.
///
/// The maintained ESP32-S3 profile places one zero-initialized instance in external BSS. Host tests
/// value-initialize ordinary storage and exercise the same service contract. This type owns no
/// synchronization, allocation, or target-specific placement policy.
class TrendHistoryStorage final {
 public:
  TrendHistoryStorage() = default;
  TrendHistoryStorage(const TrendHistoryStorage&) = delete;
  TrendHistoryStorage& operator=(const TrendHistoryStorage&) = delete;
  TrendHistoryStorage(TrendHistoryStorage&&) = delete;
  TrendHistoryStorage& operator=(TrendHistoryStorage&&) = delete;

 private:
  friend class TrendHistoryService;

  struct StoredBucket {
    std::array<float, kTrendMetricCount> means;
    std::array<float, kTrendMetricCount> minimums;
    std::array<float, kTrendMetricCount> maximums;
    std::array<std::uint16_t, kTrendMetricCount> counts_and_flags;
    std::array<core::MetricQuality, kTrendMetricCount> worst_qualities;
    std::array<core::QualityReason, kTrendMetricCount> worst_reasons;
  };
  static_assert(sizeof(StoredBucket) == 160U,
                "Compact column storage is required to retain 24 hours below 48 KiB");

  std::array<StoredBucket, kTrendBucketCapacity> buckets_;
};

static_assert(sizeof(TrendHistoryStorage) == kTrendHistoryBackingStorageBytes,
              "The maintained trend backing store changed size");

/// Allocation-free 24-hour trend service defined by HIST-001 through HIST-007.
///
/// ingest() accepts only a complete published StationSnapshot. Bucket placement and duplicate
/// detection use metric/publication monotonic timestamps. Only current valid/degraded canonical
/// values contribute. A backward monotonic discontinuity safely discards the volatile ring and
/// starts another epoch; no wall-clock change can alter existing bucket placement.
class TrendHistoryService final {
 public:
  explicit TrendHistoryService(TrendHistoryStorage& storage) noexcept : storage_(storage) {}
  TrendHistoryService(const TrendHistoryService&) = delete;
  TrendHistoryService& operator=(const TrendHistoryService&) = delete;
  TrendHistoryService(TrendHistoryService&&) = delete;
  TrendHistoryService& operator=(TrendHistoryService&&) = delete;

  [[nodiscard]] TrendHistoryStatus ingest(const core::StationSnapshot& model) noexcept;
  [[nodiscard]] TrendHistoryStatus ingest(const TrendPublication& publication) noexcept;
  void reset() noexcept;

  [[nodiscard]] TrendHistorySnapshot snapshot() const noexcept;
  [[nodiscard]] std::uint64_t revision() const noexcept { return revision_; }
  [[nodiscard]] TrendHistoryStatus read_bucket(const TrendHistorySnapshot& snapshot,
                                               std::size_t offset,
                                               TrendBucket& output) const noexcept;
  /// Reads one metric over the caller's bounded span. Optionally accumulate occupancy for all
  /// metrics.
  [[nodiscard]] TrendHistoryStatus read_metric_batch(
      const TrendHistorySnapshot& snapshot, std::size_t offset,
      std::span<TrendMetricAggregate> output, std::size_t metric_index,
      TrendMetricOccupancy* occupancy) const noexcept;

 private:
  static constexpr std::uint16_t kSourceChangedFlag = 0x8000U;
  static constexpr std::uint16_t kSampleCountMask = 0x7FFFU;
  using StoredBucket = TrendHistoryStorage::StoredBucket;

  struct ObservationKey {
    core::MonotonicTimeMs timestamp_ms{};
    std::uint64_t source_instance_id{};
    std::size_t metric_index{};
  };

  [[nodiscard]] ObservationKey* observation_entry(std::size_t metric_index,
                                                  std::uint64_t source) noexcept;
  [[nodiscard]] std::size_t physical_index(std::size_t logical_offset) const noexcept;
  [[nodiscard]] TrendHistoryStatus check_range(const TrendHistorySnapshot& snapshot,
                                               std::size_t offset,
                                               std::size_t count) const noexcept;
  [[nodiscard]] static TrendMetricAggregate unpack_metric(const StoredBucket& stored,
                                                          std::size_t index) noexcept;
  static void copy_stored_bucket(std::uint64_t number, const StoredBucket& stored,
                                 TrendBucket& output) noexcept;
  void begin_at(std::uint64_t bucket_number) noexcept;
  void advance_to(std::uint64_t bucket_number) noexcept;
  [[nodiscard]] bool add_reading(std::size_t metric_index, StoredBucket& bucket,
                                 const TrendPublication::Reading& reading) noexcept;
  [[nodiscard]] bool record_source(std::size_t metric_index, std::uint64_t source,
                                   StoredBucket& bucket) noexcept;
  void bump_revision() noexcept;

  TrendHistoryStorage& storage_;
  std::array<ObservationKey, core::kSensorSourceCapacity> last_observations_{};
  std::array<std::uint64_t, kTrendMetricCount> last_sources_{};
  std::array<std::uint16_t, kTrendMetricCount> populated_bucket_counts_{};
  std::uint64_t oldest_bucket_number_{};
  std::uint64_t revision_{};
  std::uint64_t epoch_{};
  core::MonotonicTimeMs last_publication_ms_{};
  std::size_t oldest_index_{};
  std::size_t bucket_count_{};
  bool initialized_{};
  bool has_last_publication_{};
};

/// Station-owned retry storage. The reader lock must cover submit() only when writable is true.
class TrendHistoryWriter final {
 public:
  explicit TrendHistoryWriter(TrendHistoryService& service) noexcept : service_(service) {}
  [[nodiscard]] TrendHistoryStatus submit(const TrendPublication& publication,
                                          bool writable) noexcept;

 private:
  TrendHistoryService& service_;
  core::BoundedVector<TrendPublication, 2> pending_{};
};

static_assert(sizeof(TrendHistoryService) <= kTrendHistoryMaximumHotStateBytes,
              "The maintained trend hot state exceeded its internal-RAM budget");
static_assert(sizeof(TrendHistoryStorage) + sizeof(TrendHistoryService) +
                      sizeof(TrendHistoryWriter) <=
                  kTrendHistoryMaximumStorageBytes,
              "The maintained volatile history exceeds its complete storage budget");

[[nodiscard]] const char* to_string(TrendHistoryStatus status) noexcept;

}  // namespace enenra::history
