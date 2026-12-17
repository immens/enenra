#include "enenra/core/system_control.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

namespace {

using enenra::core::AcceptedInventory;
using enenra::core::CapabilityId;
using enenra::core::DriverIdentity;
using enenra::core::InventoryBlob;
using enenra::core::InventoryBuildStatus;
using enenra::core::InventoryCommitStatus;
using enenra::core::InventoryLoadStatus;
using enenra::core::InventoryRepository;
using enenra::core::InventoryStorageReadResult;
using enenra::core::InventoryStorageResult;
using enenra::core::InventoryStorageStatus;
using enenra::core::InventoryWriteStatus;
using enenra::core::ManufacturerSerial;
using enenra::core::SourceCapabilityDescriptor;
using enenra::core::SystemControl;
using enenra::core::SystemControlAction;
using enenra::core::SystemControlState;
using enenra::core::SystemControlStatus;
using enenra::core::ValueType;

constexpr std::array<SourceCapabilityDescriptor, 1> kTemperatureCapability{{{
    .capability = CapabilityId::temperature,
    .source_id = "test.temperature",
    .value_type = ValueType::float32,
    .freshness_ms = 5'000,
    .evidence_id = "test",
}}};

[[nodiscard]] constexpr DriverIdentity identity(const char* const driver_type,
                                                const std::uint64_t serial,
                                                const std::uint8_t address) noexcept {
  return {
      .driver_type = driver_type,
      .manufacturer = "Test Manufacturer",
      .model = "Test Model",
      .manufacturer_serial = ManufacturerSerial::from_numeric(serial),
      .bus_id = 0,
      .address = address,
      .instance_id = serial,
  };
}

[[nodiscard]] AcceptedInventory inventory_with(
    const std::span<const DriverIdentity> identities) noexcept {
  AcceptedInventory inventory{};
  for (const DriverIdentity& current : identities) {
    if (enenra::core::append_inventory_device(inventory, current, kTemperatureCapability) !=
        InventoryBuildStatus::ok) {
      return {};
    }
  }
  return inventory;
}

class FakeInventoryStorage final : public enenra::core::IInventoryStorage {
 public:
  [[nodiscard]] InventoryStorageReadResult read_slot(
      const std::size_t slot, const std::span<std::uint8_t> output) noexcept override {
    if (slot >= slots_.size()) {
      return {.status = InventoryStorageStatus::io_error};
    }
    if (!present_[slot]) {
      return {.status = InventoryStorageStatus::not_found};
    }
    std::copy_n(slots_[slot].bytes.begin(), slots_[slot].size, output.begin());
    return {.status = InventoryStorageStatus::ok, .size = slots_[slot].size};
  }

  [[nodiscard]] InventoryStorageResult write_slot(
      const std::size_t slot, const std::span<const std::uint8_t> bytes) noexcept override {
    if (fail_writes_ || slot >= slots_.size() || bytes.size() > slots_[slot].bytes.size()) {
      return {.status = InventoryWriteStatus::rejected, .detail = 0x1001U};
    }
    slots_[slot] = {};
    std::copy(bytes.begin(), bytes.end(), slots_[slot].bytes.begin());
    slots_[slot].size = bytes.size();
    present_[slot] = true;
    return {.status = InventoryWriteStatus::ok};
  }

  void fail_writes(const bool fail) noexcept { fail_writes_ = fail; }

 private:
  std::array<InventoryBlob, enenra::core::kInventorySlotCount> slots_{};
  std::array<bool, enenra::core::kInventorySlotCount> present_{};
  bool fail_writes_{};
};

}  // namespace

TEST_CASE("rescan proposal remains non-authoritative until explicit acceptance") {
  constexpr std::array accepted_identities{identity("fake_a", 1, 0x40)};
  constexpr std::array proposed_identities{identity("fake_a", 2, 0x40),
                                           identity("fake_b", 3, 0x41)};
  const AcceptedInventory accepted = inventory_with(accepted_identities);
  const AcceptedInventory proposed = inventory_with(proposed_identities);

  FakeInventoryStorage storage;
  InventoryRepository repository(storage);
  CHECK_EQ(repository.load(), InventoryLoadStatus::absent);
  CHECK_EQ(repository.commit(accepted), InventoryCommitStatus::committed);
  CHECK(repository.current() != nullptr);
  if (repository.current() == nullptr) {
    return;
  }

  SystemControl control;
  CHECK_EQ(control.request_rescan(), SystemControlStatus::ok);
  CHECK_EQ(control.action(), SystemControlAction::perform_rescan);
  CHECK_EQ(control.begin_rescan(), SystemControlStatus::ok);
  CHECK_EQ(control.complete_rescan(proposed, repository.current(),
                                   {.completed_ms = 10, .proposal_id = 41}),
           SystemControlStatus::ok);
  CHECK_EQ(control.action(), SystemControlAction::none);
  CHECK_EQ(control.snapshot().state, SystemControlState::awaiting_rescan_decision);
  CHECK(control.snapshot().has_proposal);
  CHECK_EQ(control.snapshot().replaced_count, 1);
  CHECK_EQ(control.snapshot().additional_count, 1);
  CHECK(enenra::core::equivalent_inventory(*repository.current(), accepted, false));

  CHECK_EQ(control.request_accept(), SystemControlStatus::ok);
  CHECK_EQ(control.action(), SystemControlAction::commit_rescan_proposal);
  CHECK(control.proposal() != nullptr);
  if (control.proposal() == nullptr) {
    return;
  }
  AcceptedInventory changed_base = *repository.current();
  ++changed_base.generation;
  CHECK(control.proposal_for_commit(&changed_base) == nullptr);
  CHECK_EQ(control.proposal_for_commit(repository.current()), control.proposal());
  CHECK_EQ(control.snapshot().base_generation, repository.current()->generation);
  const InventoryCommitStatus commit = repository.commit(*control.proposal());
  CHECK_EQ(control.complete_accept(commit), SystemControlStatus::ok);
  CHECK_EQ(control.action(), SystemControlAction::restart);
  CHECK(repository.current() != nullptr);
  if (repository.current() == nullptr) {
    return;
  }
  CHECK(enenra::core::equivalent_inventory(*repository.current(), proposed, false));
}

TEST_CASE("rescan rejection and expiry preserve accepted inventory and acquisition") {
  constexpr std::array accepted_identities{identity("fake_a", 1, 0x40)};
  constexpr std::array proposed_identities{identity("fake_a", 2, 0x40)};
  const AcceptedInventory accepted = inventory_with(accepted_identities);
  const AcceptedInventory proposed = inventory_with(proposed_identities);

  FakeInventoryStorage storage;
  InventoryRepository repository(storage);
  CHECK_EQ(repository.load(), InventoryLoadStatus::absent);
  CHECK_EQ(repository.commit(accepted), InventoryCommitStatus::committed);
  CHECK(repository.current() != nullptr);
  if (repository.current() == nullptr) {
    return;
  }

  SystemControl control;
  CHECK_EQ(control.request_rescan(), SystemControlStatus::ok);
  CHECK_EQ(control.begin_rescan(), SystemControlStatus::ok);
  CHECK_EQ(control.complete_rescan(proposed, repository.current(),
                                   {.completed_ms = 10, .proposal_id = 41}),
           SystemControlStatus::ok);
  CHECK(control.acquisition_allowed());
  CHECK_FALSE(control.expire_proposal(300'009));
  CHECK(control.expire_proposal(300'010));
  CHECK_EQ(control.action(), SystemControlAction::none);
  CHECK(control.acquisition_allowed());
  CHECK(control.proposal() == nullptr);
  CHECK_EQ(control.request_accept(), SystemControlStatus::invalid_state);
  CHECK_EQ(control.request_rescan(), SystemControlStatus::ok);
  CHECK_EQ(control.begin_rescan(), SystemControlStatus::ok);
  CHECK_FALSE(control.acquisition_allowed());
  CHECK_EQ(control.complete_rescan(proposed, repository.current(),
                                   {.completed_ms = 310'000, .proposal_id = 42}),
           SystemControlStatus::ok);
  CHECK_EQ(control.snapshot().proposal_id, 42);
  CHECK_EQ(control.request_reject(), SystemControlStatus::ok);
  CHECK_EQ(control.action(), SystemControlAction::none);
  CHECK(control.acquisition_allowed());
  CHECK_FALSE(control.snapshot().has_proposal);
  CHECK(enenra::core::equivalent_inventory(*repository.current(), accepted, false));
}

TEST_CASE("unchanged rescan needs no decision and restores the runtime") {
  constexpr std::array identities{identity("fake_a", 1, 0x40)};
  const AcceptedInventory accepted = inventory_with(identities);

  FakeInventoryStorage storage;
  InventoryRepository repository(storage);
  CHECK_EQ(repository.load(), InventoryLoadStatus::absent);
  CHECK_EQ(repository.commit(accepted), InventoryCommitStatus::committed);
  CHECK(repository.current() != nullptr);
  if (repository.current() == nullptr) {
    return;
  }

  SystemControl control;
  CHECK_EQ(control.request_rescan(), SystemControlStatus::ok);
  CHECK_EQ(control.begin_rescan(), SystemControlStatus::ok);
  CHECK_EQ(control.complete_rescan(accepted, repository.current(),
                                   {.completed_ms = 10, .proposal_id = 41}),
           SystemControlStatus::unchanged);
  CHECK_EQ(control.action(), SystemControlAction::none);
  CHECK(control.acquisition_allowed());
  CHECK_FALSE(control.snapshot().has_proposal);
  CHECK_EQ(control.snapshot().matched_count, 1);
}

TEST_CASE("failed proposal commit remains reviewable and preserves previous authority") {
  constexpr std::array accepted_identities{identity("fake_a", 1, 0x40)};
  constexpr std::array proposed_identities{identity("fake_a", 2, 0x40)};
  const AcceptedInventory accepted = inventory_with(accepted_identities);
  const AcceptedInventory proposed = inventory_with(proposed_identities);

  FakeInventoryStorage storage;
  InventoryRepository repository(storage);
  CHECK_EQ(repository.load(), InventoryLoadStatus::absent);
  CHECK_EQ(repository.commit(accepted), InventoryCommitStatus::committed);
  CHECK(repository.current() != nullptr);
  if (repository.current() == nullptr) {
    return;
  }

  SystemControl control;
  CHECK_EQ(control.request_rescan(), SystemControlStatus::ok);
  CHECK_EQ(control.begin_rescan(), SystemControlStatus::ok);
  CHECK_EQ(control.complete_rescan(proposed, repository.current(),
                                   {.completed_ms = 10, .proposal_id = 41}),
           SystemControlStatus::ok);
  CHECK_EQ(control.request_accept(), SystemControlStatus::ok);
  CHECK(control.proposal() != nullptr);
  if (control.proposal() == nullptr) {
    return;
  }

  const auto pending = control.snapshot();
  storage.fail_writes(true);
  const InventoryCommitStatus commit = repository.commit(*control.proposal());
  CHECK_EQ(commit, InventoryCommitStatus::storage_error);
  CHECK_EQ(control.complete_accept(commit), SystemControlStatus::storage_error);
  CHECK_EQ(control.snapshot().state, SystemControlState::awaiting_rescan_decision);
  CHECK(control.snapshot().has_proposal);
  CHECK_EQ(control.snapshot().proposal_id, pending.proposal_id);
  CHECK_EQ(control.snapshot().base_generation, pending.base_generation);
  CHECK_EQ(control.snapshot().expires_ms, pending.expires_ms);
  CHECK_EQ(control.request_reject(), SystemControlStatus::ok);
  CHECK_EQ(control.action(), SystemControlAction::none);
  CHECK(repository.current() != nullptr);
  if (repository.current() == nullptr) {
    return;
  }
  CHECK(enenra::core::equivalent_inventory(*repository.current(), accepted, false));
}

TEST_CASE("rescan failures and invalid command order retain typed outcomes") {
  SystemControl control;
  CHECK_EQ(control.begin_rescan(), SystemControlStatus::invalid_state);
  CHECK_EQ(control.request_accept(), SystemControlStatus::invalid_state);
  CHECK_EQ(control.request_reject(), SystemControlStatus::invalid_state);
  CHECK_EQ(control.request_rescan(), SystemControlStatus::ok);
  CHECK_EQ(control.begin_rescan(), SystemControlStatus::ok);
  CHECK_EQ(control.fail_rescan(), SystemControlStatus::discovery_failed);
  CHECK_EQ(control.action(), SystemControlAction::restart);
}
