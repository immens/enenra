#include "enenra/core/system_control.h"

namespace enenra::core {

SystemControlStatus SystemControl::request_rescan() noexcept {
  if (state_ != SystemControlState::idle) {
    return last_status_ = SystemControlStatus::invalid_state;
  }
  clear_proposal();
  state_ = SystemControlState::rescan_requested;
  return last_status_ = SystemControlStatus::ok;
}

SystemControlStatus SystemControl::begin_rescan() noexcept {
  if (state_ != SystemControlState::rescan_requested) {
    return last_status_ = SystemControlStatus::invalid_state;
  }
  state_ = SystemControlState::rescanning;
  return last_status_ = SystemControlStatus::ok;
}

SystemControlStatus SystemControl::complete_rescan(
    const AcceptedInventory& proposal, const AcceptedInventory* const authoritative) noexcept {
  if (state_ != SystemControlState::rescanning) {
    return last_status_ = SystemControlStatus::invalid_state;
  }
  if (authoritative == nullptr || authoritative->generation == 0U ||
      validate_inventory(*authoritative) != InventoryBuildStatus::ok) {
    return finish_with_restart(SystemControlStatus::no_authoritative_inventory);
  }
  if (validate_inventory(proposal) != InventoryBuildStatus::ok) {
    return finish_with_restart(SystemControlStatus::invalid_proposal);
  }

  reconciliation_ = reconcile_inventory(*authoritative, proposal.devices.values());
  if (reconciliation_.status != InventoryReconciliationStatus::ok) {
    return finish_with_restart(SystemControlStatus::reconciliation_failed);
  }
  base_generation_ = authoritative->generation;
  if (reconciliation_.unchanged()) {
    return finish_with_restart(SystemControlStatus::unchanged);
  }

  proposal_ = proposal;
  proposal_.generation = 0U;
  has_proposal_ = true;
  state_ = SystemControlState::awaiting_rescan_decision;
  return last_status_ = SystemControlStatus::ok;
}

SystemControlStatus SystemControl::fail_rescan() noexcept {
  if (state_ != SystemControlState::rescanning) {
    return last_status_ = SystemControlStatus::invalid_state;
  }
  return finish_with_restart(SystemControlStatus::discovery_failed);
}

SystemControlStatus SystemControl::request_accept() noexcept {
  if (state_ != SystemControlState::awaiting_rescan_decision || !has_proposal_) {
    return last_status_ = SystemControlStatus::invalid_state;
  }
  state_ = SystemControlState::accept_requested;
  return last_status_ = SystemControlStatus::ok;
}

SystemControlStatus SystemControl::complete_accept(const InventoryCommitStatus status) noexcept {
  if (state_ != SystemControlState::accept_requested || !has_proposal_) {
    return last_status_ = SystemControlStatus::invalid_state;
  }
  if (status == InventoryCommitStatus::committed) {
    clear_proposal();
    state_ = SystemControlState::restart_required;
    return last_status_ = SystemControlStatus::ok;
  }
  state_ = SystemControlState::awaiting_rescan_decision;
  if (status == InventoryCommitStatus::invalid_record) {
    return last_status_ = SystemControlStatus::invalid_proposal;
  }
  if (status == InventoryCommitStatus::no_authoritative_base) {
    return last_status_ = SystemControlStatus::no_authoritative_inventory;
  }
  return last_status_ = SystemControlStatus::storage_error;
}

SystemControlStatus SystemControl::request_reject() noexcept {
  if (state_ != SystemControlState::awaiting_rescan_decision || !has_proposal_) {
    return last_status_ = SystemControlStatus::invalid_state;
  }
  clear_proposal();
  state_ = SystemControlState::restart_required;
  return last_status_ = SystemControlStatus::ok;
}

SystemControlStatus SystemControl::request_factory_reset(
    const FactoryResetConfirmation confirmation) noexcept {
  if (confirmation != FactoryResetConfirmation::confirmed) {
    return last_status_ = SystemControlStatus::confirmation_required;
  }
  if (state_ != SystemControlState::idle) {
    return last_status_ = SystemControlStatus::invalid_state;
  }
  clear_proposal();
  state_ = SystemControlState::factory_reset_requested;
  return last_status_ = SystemControlStatus::ok;
}

SystemControlStatus SystemControl::complete_factory_reset(const bool erased) noexcept {
  if (state_ != SystemControlState::factory_reset_requested) {
    return last_status_ = SystemControlStatus::invalid_state;
  }
  state_ = SystemControlState::restart_required;
  return last_status_ = erased ? SystemControlStatus::ok : SystemControlStatus::storage_error;
}

SystemControlAction SystemControl::action() const noexcept {
  switch (state_) {
    case SystemControlState::rescan_requested:
      return SystemControlAction::perform_rescan;
    case SystemControlState::accept_requested:
      return SystemControlAction::commit_rescan_proposal;
    case SystemControlState::factory_reset_requested:
      return SystemControlAction::erase_application_storage;
    case SystemControlState::restart_required:
      return SystemControlAction::restart;
    case SystemControlState::idle:
    case SystemControlState::rescanning:
    case SystemControlState::awaiting_rescan_decision:
      return SystemControlAction::none;
  }
  return SystemControlAction::none;
}

SystemControlSnapshot SystemControl::snapshot() const noexcept {
  return {
      .state = state_,
      .last_status = last_status_,
      .base_generation = base_generation_,
      .proposed_device_count = has_proposal_ ? proposal_.devices.size() : 0U,
      .matched_count = reconciliation_.matched_count,
      .missing_count = reconciliation_.missing_count,
      .replaced_count = reconciliation_.replaced_count,
      .additional_count = reconciliation_.new_found_indices.size(),
      .has_proposal = has_proposal_,
  };
}

const AcceptedInventory* SystemControl::proposal() const noexcept {
  return has_proposal_ ? &proposal_ : nullptr;
}

const AcceptedInventory* SystemControl::proposal_for_commit(
    const AcceptedInventory* const authoritative) const noexcept {
  if (state_ != SystemControlState::accept_requested || !has_proposal_ ||
      authoritative == nullptr || authoritative->generation != base_generation_) {
    return nullptr;
  }
  return &proposal_;
}

void SystemControl::clear_proposal() noexcept {
  proposal_ = {};
  reconciliation_ = {};
  base_generation_ = 0U;
  has_proposal_ = false;
}

SystemControlStatus SystemControl::finish_with_restart(const SystemControlStatus status) noexcept {
  proposal_ = {};
  has_proposal_ = false;
  state_ = SystemControlState::restart_required;
  return last_status_ = status;
}

std::string_view to_string(const SystemControlState state) noexcept {
  switch (state) {
    case SystemControlState::idle:
      return "idle";
    case SystemControlState::rescan_requested:
      return "rescan_requested";
    case SystemControlState::rescanning:
      return "rescanning";
    case SystemControlState::awaiting_rescan_decision:
      return "awaiting_rescan_decision";
    case SystemControlState::accept_requested:
      return "accept_requested";
    case SystemControlState::factory_reset_requested:
      return "factory_reset_requested";
    case SystemControlState::restart_required:
      return "restart_required";
  }
  return "unknown";
}

std::string_view to_string(const SystemControlStatus status) noexcept {
  switch (status) {
    case SystemControlStatus::ok:
      return "ok";
    case SystemControlStatus::unchanged:
      return "unchanged";
    case SystemControlStatus::invalid_state:
      return "invalid_state";
    case SystemControlStatus::confirmation_required:
      return "confirmation_required";
    case SystemControlStatus::no_authoritative_inventory:
      return "no_authoritative_inventory";
    case SystemControlStatus::invalid_proposal:
      return "invalid_proposal";
    case SystemControlStatus::reconciliation_failed:
      return "reconciliation_failed";
    case SystemControlStatus::discovery_failed:
      return "discovery_failed";
    case SystemControlStatus::storage_error:
      return "storage_error";
  }
  return "unknown";
}

}  // namespace enenra::core
