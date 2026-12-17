#pragma once

/// @file
/// @brief Bounded authorized Web handoff for controlled inventory operations.

#include <cstddef>
#include <cstdint>
#include <span>

#include "enenra/core/system_control.h"
#include "enenra/web/detail/mutation_slot.h"
#include "enenra/web/status_api.h"

namespace enenra::web {

inline constexpr std::size_t kMaximumInventoryControlRequestBytes = 512U;

enum class InventoryControlCommand : std::uint8_t {
  rescan,
  accept,
  reject,
};

enum class InventoryControlParseStatus : std::uint8_t {
  ok,
  malformed_json,
  invalid_schema,
  decoded_value_too_long,
  invalid_value,
};

struct ParsedInventoryControlRequest {
  std::span<const std::uint8_t> owner_password;
  std::uint64_t expected_generation{};
  std::uint64_t client_request_id{};
  std::uint64_t proposal_id{};
};

[[nodiscard]] InventoryControlParseStatus parse_inventory_control_request(
    std::span<std::uint8_t> body, ParsedInventoryControlRequest& output) noexcept;

struct InventoryControlSubmissionRequest {
  InventoryControlCommand command{InventoryControlCommand::rescan};
  std::uint64_t request_id{};
  std::uint64_t expected_generation{};
  std::uint64_t client_request_id{};
  std::uint64_t proposal_id{};
};

enum class InventoryControlSubmissionState : std::uint8_t {
  idle,
  queued,
  accepted,
  rejected,
};

enum class InventoryControlExecutionStatus : std::uint8_t {
  none,
  accepted,
  generation_conflict,
  invalid_state,
  no_authoritative_inventory,
};

enum class InventoryControlSubmitStatus : std::uint8_t {
  accepted,
  busy,
};

struct InventoryControlSubmitResult {
  InventoryControlSubmitStatus status{InventoryControlSubmitStatus::busy};
  std::uint64_t request_id{};
};

struct InventoryControlSubmissionSnapshot {
  InventoryControlCommand command{InventoryControlCommand::rescan};
  InventoryControlSubmissionState state{InventoryControlSubmissionState::idle};
  InventoryControlExecutionStatus status{InventoryControlExecutionStatus::none};
  std::uint64_t request_id{};
  std::uint64_t client_request_id{};
  std::uint64_t expected_generation{};
};

/// Applies one correlated command to the shared control state in its owning station task.
/// This function performs no discovery, persistence, restart, or HTTP work.
[[nodiscard]] InventoryControlExecutionStatus execute_inventory_control_request(
    core::SystemControl& control, const core::AcceptedInventory* authoritative,
    const InventoryControlSubmissionRequest& request) noexcept;

/// Fixed depth-one mailbox; synchronization is supplied by the target adapter.
class InventoryControlMailbox final {
 public:
  [[nodiscard]] InventoryControlSubmitResult submit(InventoryControlCommand command,
                                                    std::uint64_t expected_generation,
                                                    std::uint64_t client_request_id,
                                                    std::uint64_t proposal_id = 0) noexcept;
  [[nodiscard]] bool release_to_station(std::uint64_t request_id) noexcept;
  [[nodiscard]] bool cancel_submission(std::uint64_t request_id) noexcept;
  [[nodiscard]] bool take(InventoryControlSubmissionRequest& output) noexcept;
  void publish_result(std::uint64_t request_id, InventoryControlExecutionStatus status) noexcept;

  [[nodiscard]] const InventoryControlSubmissionSnapshot& snapshot() const noexcept {
    return snapshot_;
  }

 private:
  detail::MutationSlot<InventoryControlSubmissionRequest> pending_{};
  InventoryControlSubmissionSnapshot snapshot_{};
};

static_assert(sizeof(InventoryControlMailbox) <= 128U);

[[nodiscard]] WebStatusApiStatus stream_inventory_control_operation_json(
    const InventoryControlSubmissionSnapshot& snapshot, JsonChunkSink sink) noexcept;

[[nodiscard]] const char* to_string(InventoryControlCommand command) noexcept;
[[nodiscard]] const char* to_string(InventoryControlParseStatus status) noexcept;
[[nodiscard]] const char* to_string(InventoryControlSubmissionState state) noexcept;
[[nodiscard]] const char* to_string(InventoryControlExecutionStatus status) noexcept;
[[nodiscard]] const char* to_string(InventoryControlSubmitStatus status) noexcept;

}  // namespace enenra::web
