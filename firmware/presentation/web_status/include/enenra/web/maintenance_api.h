#pragma once

/// @file
/// @brief Bounded diagnostics and authorized Web handoff for sensor maintenance.

#include <cstddef>
#include <cstdint>
#include <span>

#include "enenra/core/maintenance.h"
#include "enenra/web/status_api.h"

namespace enenra::web {

inline constexpr std::size_t kMaximumMaintenanceRequestBytes = 512U;

enum class MaintenanceParseStatus : std::uint8_t {
  ok,
  malformed_json,
  invalid_schema,
  decoded_value_too_long,
  invalid_value,
};

struct ParsedMaintenanceRequest {
  std::span<const std::uint8_t> owner_password;
  std::uint64_t instance_id{};
  core::MaintenanceOperation operation{core::MaintenanceOperation::none};
  std::uint64_t client_request_id{};
  core::MaintenanceParameters parameters{};
};

[[nodiscard]] MaintenanceParseStatus parse_maintenance_request(
    std::span<std::uint8_t> body, ParsedMaintenanceRequest& output) noexcept;

struct MaintenanceSubmissionRequest {
  std::uint64_t request_id{};
  std::uint64_t client_request_id{};
  std::uint64_t instance_id{};
  core::MaintenanceOperation operation{core::MaintenanceOperation::none};
  core::MaintenanceParameters parameters{};
};

enum class MaintenanceSubmissionState : std::uint8_t {
  idle,
  queued,
  accepted,
  running,
  succeeded,
  failed,
  busy,
  unavailable,
};

enum class MaintenanceSubmitStatus : std::uint8_t {
  accepted,
  busy,
};

struct MaintenanceSubmitResult {
  MaintenanceSubmitStatus status{MaintenanceSubmitStatus::busy};
  std::uint64_t request_id{};
};

struct MaintenanceSubmissionSnapshot {
  MaintenanceSubmissionState state{MaintenanceSubmissionState::idle};
  core::OperationError result{};
  std::uint64_t request_id{};
  std::uint64_t client_request_id{};
  std::uint64_t instance_id{};
  core::MaintenanceOperation operation{core::MaintenanceOperation::none};
  core::MonotonicTimeMs requested_ms{};
  core::MonotonicTimeMs started_ms{};
  core::MonotonicTimeMs completed_ms{};
  core::MonotonicTimeMs deadline_ms{};
  bool outcome_uncertain{};
};

/// Fixed depth-one mailbox; synchronization is supplied by the target adapter.
class MaintenanceMailbox final {
 public:
  [[nodiscard]] MaintenanceSubmitResult submit(
      std::uint64_t instance_id, core::MaintenanceOperation operation,
      std::uint64_t client_request_id, core::MaintenanceParameters parameters = {}) noexcept;
  [[nodiscard]] bool release_to_station(std::uint64_t request_id) noexcept;
  [[nodiscard]] bool cancel_submission(std::uint64_t request_id) noexcept;
  [[nodiscard]] bool take(MaintenanceSubmissionRequest& output) noexcept;
  void publish_admission(std::uint64_t request_id, core::OperationStatus status,
                         core::MonotonicTimeMs now_ms) noexcept;
  void publish_progress(std::uint64_t request_id,
                        const core::MaintenanceDiagnostic& diagnostic) noexcept;

  [[nodiscard]] const MaintenanceSubmissionSnapshot& snapshot() const noexcept { return snapshot_; }

 private:
  MaintenanceSubmissionRequest pending_{};
  MaintenanceSubmissionSnapshot snapshot_{};
  std::uint64_t last_request_id_{};
  bool pending_reserved_{};
  bool pending_available_{};
};

static_assert(sizeof(MaintenanceMailbox) <= 192U);

[[nodiscard]] WebStatusApiStatus stream_maintenance_diagnostics_json(
    const core::MaintenanceDiagnosticsSnapshot* diagnostics, const core::StationSnapshot* station,
    const MaintenanceSubmissionSnapshot& submission, JsonChunkSink sink) noexcept;

[[nodiscard]] const char* to_string(MaintenanceParseStatus status) noexcept;
[[nodiscard]] const char* to_string(MaintenanceSubmissionState state) noexcept;
[[nodiscard]] const char* to_string(MaintenanceSubmitStatus status) noexcept;

}  // namespace enenra::web
