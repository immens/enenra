#pragma once

/// @file
/// @brief Allocation-free JSON projection for the private read-only Web API.

#include <array>
#include <cstddef>
#include <cstdint>
#include <string_view>

#include "enenra/core/station_model.h"
#include "enenra/history/trend_history.h"
#include "enenra/json/json.h"
#include "enenra/time/system_time.h"

namespace enenra::web {

inline constexpr std::size_t kWebJsonChunkBytes = json::kChunkBytes;

struct WebEntityTag {
  std::array<char, 32> value{};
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
/// snapshot() and read_bucket() may acquire and release a target mutex independently. They shall
/// not hold that mutex while JsonChunkSink::write performs network I/O.
struct TrendHistoryReader {
  void* context{};
  bool (*snapshot)(void* context, history::TrendHistorySnapshot& output) noexcept {};
  history::TrendHistoryStatus (*read_bucket)(void* context,
                                             const history::TrendHistorySnapshot& snapshot,
                                             std::size_t offset,
                                             history::TrendBucket& output) noexcept {};
};

enum class WebStatusApiStatus : std::uint8_t {
  ok,
  invalid_argument,
  write_failed,
  history_unavailable,
  history_snapshot_expired,
  diagnostic_events_unavailable,
  diagnostic_event_snapshot_expired,
};

[[nodiscard]] WebEntityTag station_entity_tag(std::uint64_t generation) noexcept;
[[nodiscard]] WebEntityTag history_entity_tag(std::uint64_t revision) noexcept;
[[nodiscard]] bool entity_tag_matches(std::string_view request_value,
                                      const WebEntityTag& current) noexcept;

/// Serializes one caller-owned stable StationSnapshot copy, or the explicit startup state.
///
/// The caller shall copy the current model and optional driver-owned raw trace under the same
/// publication lock before this call. The trace is matched to the device instance ID, not embedded
/// in StationModel. The serializer performs no locking, allocation, logging, or I/O other than
/// invoking the synchronous chunk sink.
[[nodiscard]] WebStatusApiStatus stream_station_json(
    const core::StationSnapshot* snapshot, core::MonotonicTimeMs now_ms, JsonChunkSink sink,
    const core::RawUnavailableTrace* trace = nullptr) noexcept;

/// Streams the fixed history profile one bucket at a time without a response-sized buffer.
///
/// A captured active bucket is immutable inside TrendHistorySnapshot. Older completed buckets are
/// copied through short reader calls and expire only after overwrite or when the history epoch
/// changes.
[[nodiscard]] WebStatusApiStatus stream_history_json(const TrendHistoryReader& reader,
                                                     const time::WallClockSnapshot* wall_time,
                                                     JsonChunkSink sink) noexcept;

[[nodiscard]] const char* to_string(WebStatusApiStatus status) noexcept;

}  // namespace enenra::web
