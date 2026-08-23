#pragma once

/// @file
/// @brief Bounded presentation-independent rescan and factory-reset control state.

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
  factory_reset_requested,
  restart_required,
};

/// Typed outcome retained for diagnostics independently of presentation text.
enum class SystemControlStatus : std::uint8_t {
  ok,
  unchanged,
  invalid_state,
  confirmation_required,
  no_authoritative_inventory,
  invalid_proposal,
  reconciliation_failed,
  discovery_failed,
  storage_error,
};

/// Explicit destructive-operation confirmation; callers shall not substitute an unchecked bool.
enum class FactoryResetConfirmation : std::uint8_t {
  absent,
  confirmed,
};

/// Work requested from target orchestration. The state machine performs no platform I/O itself.
enum class SystemControlAction : std::uint8_t {
  none,
  perform_rescan,
  commit_rescan_proposal,
  erase_application_storage,
  restart,
};

/// Fixed diagnostic view. A proposal pointer, when available, remains owned by SystemControl.
struct SystemControlSnapshot {
  SystemControlState state{SystemControlState::idle};
  SystemControlStatus last_status{SystemControlStatus::ok};
  std::uint64_t base_generation{};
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
  [[nodiscard]] SystemControlStatus complete_rescan(
      const AcceptedInventory& proposal, const AcceptedInventory* authoritative) noexcept;
  [[nodiscard]] SystemControlStatus fail_rescan() noexcept;

  [[nodiscard]] SystemControlStatus request_accept() noexcept;
  [[nodiscard]] SystemControlStatus complete_accept(InventoryCommitStatus status) noexcept;
  [[nodiscard]] SystemControlStatus request_reject() noexcept;

  [[nodiscard]] SystemControlStatus request_factory_reset(
      FactoryResetConfirmation confirmation) noexcept;
  [[nodiscard]] SystemControlStatus complete_factory_reset(bool erased) noexcept;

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
  bool has_proposal_{};
};

[[nodiscard]] std::string_view to_string(SystemControlState state) noexcept;
[[nodiscard]] std::string_view to_string(SystemControlStatus status) noexcept;

}  // namespace enenra::core
