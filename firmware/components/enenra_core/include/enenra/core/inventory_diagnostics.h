#pragma once

/// @file
/// @brief Fixed-capacity accepted-versus-observed inventory diagnostics.

#include <cstdint>
#include <string_view>

#include "enenra/core/inventory.h"
#include "enenra/core/system_control.h"

namespace enenra::core {

/// Meaning of the complete non-authoritative device set carried by a snapshot.
enum class InventoryObservationKind : std::uint8_t {
  current_discovery,
  rescan_proposal,
};

/// Construction outcome for one coherent diagnostics publication.
enum class InventoryDiagnosticsBuildStatus : std::uint8_t {
  ok,
  inconsistent_repository,
  invalid_accepted,
  invalid_observed,
  invalid_control_state,
  reconciliation_failed,
};

/// Self-contained read-only inventory view copied between station and presentation tasks.
///
/// `accepted` is authoritative only when `accepted_available` is true. `observed` is always a
/// complete discovery result and never a partial scan. A rescan proposal remains non-authoritative
/// until the separately owned SystemControl transaction commits it.
struct InventoryDiagnosticsSnapshot {
  MonotonicTimeMs captured_ms{};
  InventoryLoadStatus load{InventoryLoadStatus::not_loaded};
  std::uint32_t storage_detail{};
  AcceptedInventory accepted{};
  AcceptedInventory observed{};
  InventoryReconciliation reconciliation{};
  SystemControlSnapshot control{};
  InventoryObservationKind observation_kind{InventoryObservationKind::current_discovery};
  bool accepted_available{};
  bool observed_available{};
  bool reconciliation_available{};
};

/// Named inputs used to avoid confusing authoritative and non-authoritative device sets.
struct InventoryDiagnosticsInput {
  MonotonicTimeMs captured_ms{};
  InventoryLoadStatus load{InventoryLoadStatus::not_loaded};
  std::uint32_t storage_detail{};
  const AcceptedInventory* accepted{};
  const AcceptedInventory* observed{};
  InventoryObservationKind observation_kind{InventoryObservationKind::current_discovery};
  SystemControlSnapshot control{};
};

/// Builds one complete copy without retaining repository, driver, or SystemControl storage.
///
/// A null accepted inventory is valid only while the repository is not valid. A null observed set
/// means that no complete discovery result is available. Proposal metadata must agree with the
/// supplied complete proposal; otherwise no partial or inconsistent snapshot is published.
[[nodiscard]] InventoryDiagnosticsBuildStatus build_inventory_diagnostics_snapshot(
    const InventoryDiagnosticsInput& input, InventoryDiagnosticsSnapshot& output) noexcept;

[[nodiscard]] std::string_view to_string(InventoryObservationKind kind) noexcept;
[[nodiscard]] std::string_view to_string(InventoryDiagnosticsBuildStatus status) noexcept;

}  // namespace enenra::core
