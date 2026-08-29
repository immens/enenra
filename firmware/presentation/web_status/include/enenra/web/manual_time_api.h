#pragma once

/// @file
/// @brief Bounded authorized Web handoff for manual UTC synchronization.

#include <cstddef>
#include <cstdint>
#include <span>

#include "enenra/core/metric.h"
#include "enenra/time/system_time.h"
#include "enenra/web/status_api.h"

namespace enenra::web {

inline constexpr std::size_t kMaximumManualTimeRequestBytes = 256U;

enum class ManualTimeParseStatus : std::uint8_t {
  ok,
  malformed_json,
  invalid_schema,
  decoded_value_too_long,
  invalid_value,
};

struct ParsedManualTimeRequest {
  std::span<const std::uint8_t> owner_password;
  std::int64_t utc_unix_seconds{};
  std::uint64_t client_request_id{};
};

[[nodiscard]] ManualTimeParseStatus parse_manual_time_request(
    std::span<std::uint8_t> body, ParsedManualTimeRequest& output) noexcept;

struct ManualTimeSubmissionRequest {
  std::uint64_t request_id{};
  std::uint64_t client_request_id{};
  std::int64_t utc_unix_seconds{};
};

enum class ManualTimeSubmissionState : std::uint8_t {
  idle,
  queued,
  running,
  succeeded,
  warning,
  failed,
};

enum class ManualTimeSubmitStatus : std::uint8_t {
  accepted,
  busy,
};

struct ManualTimeSubmitResult {
  ManualTimeSubmitStatus status{ManualTimeSubmitStatus::busy};
  std::uint64_t request_id{};
};

struct ManualTimeSubmissionSnapshot {
  ManualTimeSubmissionState state{ManualTimeSubmissionState::idle};
  time::ManualTimeSynchronizationStatus status{time::ManualTimeSynchronizationStatus::none};
  std::uint64_t request_id{};
  std::uint64_t client_request_id{};
  std::int64_t requested_utc_unix_seconds{};
  core::MonotonicTimeMs started_ms{};
  core::MonotonicTimeMs completed_ms{};
  std::uint32_t detail{};
};

/// Fixed depth-one mailbox; synchronization is supplied by the target adapter.
class ManualTimeMailbox final {
 public:
  [[nodiscard]] ManualTimeSubmitResult submit(std::int64_t utc_unix_seconds,
                                              std::uint64_t client_request_id) noexcept;
  [[nodiscard]] bool release_to_station(std::uint64_t request_id) noexcept;
  [[nodiscard]] bool cancel_submission(std::uint64_t request_id) noexcept;
  [[nodiscard]] bool take(ManualTimeSubmissionRequest& output,
                          core::MonotonicTimeMs now_ms) noexcept;
  void publish_result(std::uint64_t request_id, const time::ManualTimeSynchronizationResult& result,
                      core::MonotonicTimeMs now_ms) noexcept;

  [[nodiscard]] const ManualTimeSubmissionSnapshot& snapshot() const noexcept { return snapshot_; }

 private:
  ManualTimeSubmissionRequest pending_{};
  ManualTimeSubmissionSnapshot snapshot_{};
  std::uint64_t last_request_id_{};
  bool pending_reserved_{};
  bool pending_available_{};
};

static_assert(sizeof(ManualTimeMailbox) <= 128U);

[[nodiscard]] WebStatusApiStatus stream_manual_time_operation_json(
    const ManualTimeSubmissionSnapshot& snapshot, JsonChunkSink sink) noexcept;

[[nodiscard]] const char* to_string(ManualTimeParseStatus status) noexcept;
[[nodiscard]] const char* to_string(ManualTimeSubmissionState state) noexcept;
[[nodiscard]] const char* to_string(ManualTimeSubmitStatus status) noexcept;

}  // namespace enenra::web
