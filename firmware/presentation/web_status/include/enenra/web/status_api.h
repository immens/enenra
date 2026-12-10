#pragma once

/// @file
/// @brief Allocation-free JSON projection for the private read-only Web API.

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>

#include "enenra/core/configuration.h"
#include "enenra/core/station_model.h"
#include "enenra/history/trend_history.h"
#include "enenra/json/json.h"
#include "enenra/time/system_time.h"

namespace enenra::web {

inline constexpr std::size_t kWebJsonChunkBytes = json::kChunkBytes;

struct WebEntityTag {
  static constexpr std::size_t kCapacity = 152U;
  std::array<char, kCapacity> value{};
  std::uint8_t length{};

  [[nodiscard]] std::string_view view() const noexcept {
    return std::string_view{value.data(), length};
  }

  /// Returns the guaranteed null-terminated representation required by ESP-IDF HTTP headers.
  [[nodiscard]] const char* c_str() const noexcept { return value.data(); }
};

/// Non-owning synchronous destination for one bounded encoded chunk.
///
/// The pointed-to bytes remain valid only for the duration of write(). A false result aborts
/// serialization immediately. The callback must not retain the view or call the serializer again.
using JsonChunkSink = json::ChunkSink;

/// Short externally serialized history access used by the streaming encoder.
///
/// snapshot() and read_metric_batch() may acquire and release a target mutex independently. They
/// shall not hold that mutex while JsonChunkSink::write performs network I/O.
struct TrendHistoryReader {
  void* context{};
  bool (*snapshot)(void* context, history::TrendHistorySnapshot& output) noexcept {};
  history::TrendHistoryStatus (*read_metric_batch)(
      void* context, const history::TrendHistorySnapshot& snapshot, std::size_t offset,
      std::size_t metric_index, std::span<history::TrendMetricAggregate> output,
      history::TrendMetricOccupancy* occupancy) noexcept {};
};

inline constexpr std::size_t kHistoryCatalogueMetricIndex = history::kTrendMetricCount;

/// One strict private history-route projection.
///
/// The catalogue projection uses metric_index=kHistoryCatalogueMetricIndex and requires
/// maximum_bucket_count=0. A selected metric may optionally restrict the newest returned suffix.
struct HistoryRequest {
  std::size_t metric_index{kHistoryCatalogueMetricIndex};
  std::size_t maximum_bucket_count{};

  [[nodiscard]] bool includes_series() const noexcept {
    return metric_index < history::kTrendMetricCount;
  }
};

struct HistoryProfileBands {
  std::uint64_t configuration_revision{};
  std::optional<std::array<float, 3>> lower{std::nullopt};
  std::optional<std::array<float, 3>> upper{std::nullopt};
};

[[nodiscard]] HistoryProfileBands history_profile_bands(
    const core::ConfigurationSnapshot& configuration, const HistoryRequest& request) noexcept;

enum class WebStatusApiStatus : std::uint8_t {
  ok,
  invalid_argument,
  write_failed,
  history_unavailable,
  history_snapshot_expired,
  diagnostic_events_unavailable,
  diagnostic_event_snapshot_expired,
};

[[nodiscard]] WebEntityTag station_entity_tag(std::uint64_t boot_id,
                                              std::uint64_t generation) noexcept;
[[nodiscard]] WebEntityTag history_entity_tag(std::uint64_t boot_id,
                                              const history::TrendHistorySnapshot& snapshot,
                                              const HistoryRequest& request,
                                              const time::WallClockSnapshot& wall_time,
                                              std::uint64_t configuration_revision = 0U) noexcept;
[[nodiscard]] bool entity_tag_matches(std::string_view request_value,
                                      const WebEntityTag& current) noexcept;

/// Parses the complete raw query for the private history route.
///
/// Empty input selects the catalogue. A series requires one known metric=<stable-id>; an optional
/// buckets=1..288 may appear once in either order. Unknown, duplicate, empty, or catalogue-range
/// parameters are rejected.
[[nodiscard]] bool parse_history_query(std::string_view query, HistoryRequest& output) noexcept;

/// Serializes one caller-owned stable StationSnapshot copy, or the explicit startup state.
///
/// The caller shall copy the current model under its publication lock before this call. The
/// serializer performs no locking, allocation, logging, or I/O other than invoking the synchronous
/// chunk sink.
[[nodiscard]] WebStatusApiStatus stream_station_devices_json(const core::StationSnapshot& snapshot,
                                                             core::MonotonicTimeMs now_ms,
                                                             JsonChunkSink sink) noexcept;

[[nodiscard]] WebStatusApiStatus stream_station_json(const core::StationSnapshot* snapshot,
                                                     core::MonotonicTimeMs now_ms,
                                                     JsonChunkSink sink) noexcept;

/// Streams the six domain results from the caller's stable station copy, or the startup state.
/// Borrows the snapshot only for this call and performs no evaluation or allocation.
[[nodiscard]] WebStatusApiStatus stream_assessment_diagnostics_json(
    const core::AttentionSnapshot* snapshot, JsonChunkSink sink) noexcept;

/// Streams the fixed metric catalogue and optionally one selected series without a response buffer.
///
/// A captured active bucket is immutable inside TrendHistorySnapshot. Older completed buckets are
/// copied through short reader calls and expire only after overwrite or when the history epoch
/// changes. The catalogue reports whether each fixed capability has samples in the captured range;
/// a selected series preserves explicit gaps and may select its newest bounded suffix.
[[nodiscard]] WebStatusApiStatus stream_history_json(
    const TrendHistoryReader& reader, const time::WallClockSnapshot* wall_time, JsonChunkSink sink,
    const HistoryRequest& request, const HistoryProfileBands& bands = {}) noexcept;

[[nodiscard]] const char* to_string(WebStatusApiStatus status) noexcept;

}  // namespace enenra::web
