#pragma once

/// @file
/// @brief Bounded presentation-independent inventory-rescan control state.

#include <cstdint>

#include "enenra/core/inventory.h"

namespace enenra::core {

/// System-control state serviced serially by the station orchestration task.
enum class SystemControlState : std::uint8_t {
  idle,
  rescan_requested,
  rescanning,
  awaiting_rescan_decision,
  accept_requested,
  restart_required,
};

/// Typed outcome retained for diagnostics independently of presentation text.
enum class SystemControlStatus : std::uint8_t {
  ok,
  unchanged,
  invalid_state,
  no_authoritative_inventory,
  invalid_proposal,
  reconciliation_failed,
  discovery_failed,
  storage_error,
};

/// Work requested from target orchestration. The state machine performs no platform I/O itself.
enum class SystemControlAction : std::uint8_t {
  none,
  perform_rescan,
  commit_rescan_proposal,
  restart,
};

struct RescanCompletion {
  MonotonicTimeMs completed_ms{};
  std::uint64_t proposal_id{};
};

/// Fixed diagnostic view. A proposal pointer, when available, remains owned by SystemControl.
struct SystemControlSnapshot {
  SystemControlState state{SystemControlState::idle};
  SystemControlStatus last_status{SystemControlStatus::ok};
  std::uint64_t base_generation{};
  std::uint64_t proposal_id{};
  MonotonicTimeMs expires_ms{};
  std::size_t proposed_device_count{};
  std::size_t matched_count{};
  std::size_t missing_count{};
  std::size_t replaced_count{};
  std::size_t additional_count{};
  bool has_proposal{};
};

/// Owns one bounded rescan proposal and serializes local system-control transactions.
///
/// All methods shall be called from the station orchestration task. A future local input adapter
/// submits requests; target composition executes action() and reports completion. Newly discovered
/// identities have no authority until the complete proposal is committed against the retained base
/// generation.
class SystemControl final {
 public:
  [[nodiscard]] SystemControlStatus request_rescan() noexcept;
  [[nodiscard]] SystemControlStatus begin_rescan() noexcept;
  /// Supply the monotonic completion time and a fresh nonzero JSON-safe ID for this scan.
  [[nodiscard]] SystemControlStatus complete_rescan(const AcceptedInventory& proposal,
                                                    const AcceptedInventory* authoritative,
                                                    RescanCompletion scan) noexcept;
  /// Service before taking decisions on every station pass, including while no browser is open.
  [[nodiscard]] bool expire_proposal(MonotonicTimeMs now_ms) noexcept;
  [[nodiscard]] bool acquisition_allowed() const noexcept {
    return state_ == SystemControlState::idle ||
           state_ == SystemControlState::awaiting_rescan_decision;
  }
  [[nodiscard]] SystemControlStatus fail_rescan() noexcept;

  [[nodiscard]] SystemControlStatus request_accept() noexcept;
  [[nodiscard]] SystemControlStatus complete_accept(InventoryCommitStatus status) noexcept;
  [[nodiscard]] SystemControlStatus request_reject() noexcept;

  [[nodiscard]] SystemControlAction action() const noexcept;
  [[nodiscard]] SystemControlSnapshot snapshot() const noexcept;
  [[nodiscard]] const AcceptedInventory* proposal() const noexcept;
  /// Returns the proposal only while acceptance is requested against the unchanged base generation.
  [[nodiscard]] const AcceptedInventory* proposal_for_commit(
      const AcceptedInventory* authoritative) const noexcept;

 private:
  void clear_proposal() noexcept;
  [[nodiscard]] SystemControlStatus finish_with_restart(SystemControlStatus status) noexcept;

  AcceptedInventory proposal_{};
  InventoryReconciliation reconciliation_{};
  SystemControlState state_{SystemControlState::idle};
  SystemControlStatus last_status_{SystemControlStatus::ok};
  std::uint64_t base_generation_{};
  std::uint64_t proposal_id_{};
  MonotonicTimeMs expires_ms_{};
  bool has_proposal_{};
};

[[nodiscard]] std::string_view to_string(SystemControlState state) noexcept;
[[nodiscard]] std::string_view to_string(SystemControlStatus status) noexcept;

}  // namespace enenra::core
