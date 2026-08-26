#include "enenra/core/inventory_diagnostics.h"

namespace enenra::core {
namespace {

void reset_snapshot(InventoryDiagnosticsSnapshot& output) noexcept {
  output.captured_ms = 0U;
  output.load = InventoryLoadStatus::not_loaded;
  output.storage_detail = 0U;
  output.accepted.generation = 0U;
  output.accepted.devices.clear();
  output.observed.generation = 0U;
  output.observed.devices.clear();
  output.reconciliation.status = InventoryReconciliationStatus::invalid_accepted;
  output.reconciliation.accepted_states.fill(InventoryDeviceMatch::matched);
  output.reconciliation.found_indices.fill(0U);
  output.reconciliation.new_found_indices.clear();
  output.reconciliation.accepted_count = 0U;
  output.reconciliation.found_count = 0U;
  output.reconciliation.matched_count = 0U;
  output.reconciliation.missing_count = 0U;
  output.reconciliation.replaced_count = 0U;
  output.control = {};
  output.observation_kind = InventoryObservationKind::current_discovery;
  output.accepted_available = false;
  output.observed_available = false;
  output.reconciliation_available = false;
}

[[nodiscard]] bool proposal_metadata_matches(
    const SystemControlSnapshot& control, const AcceptedInventory& accepted,
    const AcceptedInventory& observed, const InventoryReconciliation& reconciliation) noexcept {
  return control.base_generation == accepted.generation &&
         control.proposed_device_count == observed.devices.size() &&
         control.matched_count == reconciliation.matched_count &&
         control.missing_count == reconciliation.missing_count &&
         control.replaced_count == reconciliation.replaced_count &&
         control.additional_count == reconciliation.new_found_indices.size();
}

}  // namespace

InventoryDiagnosticsBuildStatus build_inventory_diagnostics_snapshot(
    const InventoryDiagnosticsInput& input, InventoryDiagnosticsSnapshot& output) noexcept {
  reset_snapshot(output);
  output.captured_ms = input.captured_ms;
  output.load = input.load;
  output.storage_detail = input.storage_detail;
  output.control = input.control;
  output.observation_kind = input.observation_kind;

  if ((input.load == InventoryLoadStatus::valid) != (input.accepted != nullptr)) {
    reset_snapshot(output);
    return InventoryDiagnosticsBuildStatus::inconsistent_repository;
  }
  if (input.accepted != nullptr) {
    if (input.accepted->generation == 0U ||
        validate_inventory(*input.accepted) != InventoryBuildStatus::ok) {
      reset_snapshot(output);
      return InventoryDiagnosticsBuildStatus::invalid_accepted;
    }
    output.accepted = *input.accepted;
    output.accepted_available = true;
  }

  if (input.observed != nullptr) {
    if (validate_inventory(*input.observed) != InventoryBuildStatus::ok) {
      reset_snapshot(output);
      return InventoryDiagnosticsBuildStatus::invalid_observed;
    }
    output.observed = *input.observed;
    output.observed_available = true;
  }

  if (input.control.has_proposal !=
      (input.observation_kind == InventoryObservationKind::rescan_proposal)) {
    reset_snapshot(output);
    return InventoryDiagnosticsBuildStatus::invalid_control_state;
  }
  if (input.control.has_proposal && (!output.accepted_available || !output.observed_available)) {
    reset_snapshot(output);
    return InventoryDiagnosticsBuildStatus::invalid_control_state;
  }

  if (output.accepted_available && output.observed_available) {
    output.reconciliation = reconcile_inventory(output.accepted, output.observed.devices.values());
    if (output.reconciliation.status != InventoryReconciliationStatus::ok) {
      reset_snapshot(output);
      return InventoryDiagnosticsBuildStatus::reconciliation_failed;
    }
    output.reconciliation_available = true;
  }
  if (input.control.has_proposal &&
      !proposal_metadata_matches(input.control, output.accepted, output.observed,
                                 output.reconciliation)) {
    reset_snapshot(output);
    return InventoryDiagnosticsBuildStatus::invalid_control_state;
  }
  return InventoryDiagnosticsBuildStatus::ok;
}

std::string_view to_string(const InventoryObservationKind kind) noexcept {
  switch (kind) {
    case InventoryObservationKind::current_discovery:
      return "current_discovery";
    case InventoryObservationKind::rescan_proposal:
      return "rescan_proposal";
  }
  return "unknown";
}

std::string_view to_string(const InventoryDiagnosticsBuildStatus status) noexcept {
  switch (status) {
    case InventoryDiagnosticsBuildStatus::ok:
      return "ok";
    case InventoryDiagnosticsBuildStatus::inconsistent_repository:
      return "inconsistent_repository";
    case InventoryDiagnosticsBuildStatus::invalid_accepted:
      return "invalid_accepted";
    case InventoryDiagnosticsBuildStatus::invalid_observed:
      return "invalid_observed";
    case InventoryDiagnosticsBuildStatus::invalid_control_state:
      return "invalid_control_state";
    case InventoryDiagnosticsBuildStatus::reconciliation_failed:
      return "reconciliation_failed";
  }
  return "unknown";
}

}  // namespace enenra::core
