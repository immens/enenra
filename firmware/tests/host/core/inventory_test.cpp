#include "enenra/core/inventory.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

#include "enenra/core/crc32.h"
#include "enenra/core/inventory_diagnostics.h"
#include "enenra/core/system_control.h"

namespace {

using enenra::core::AcceptedInventory;
using enenra::core::CapabilityId;
using enenra::core::DriverIdentity;
using enenra::core::InventoryBlob;
using enenra::core::InventoryBuildStatus;
using enenra::core::InventoryCodecStatus;
using enenra::core::InventoryCommitStatus;
using enenra::core::InventoryDeviceMatch;
using enenra::core::InventoryLoadStatus;
using enenra::core::InventoryRepository;
using enenra::core::InventoryStorageReadResult;
using enenra::core::InventoryStorageResult;
using enenra::core::InventoryStorageStatus;
using enenra::core::ManufacturerSerial;
using enenra::core::SourceCapabilityDescriptor;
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
      .firmware_version = {.major = 1, .minor = 2, .available = true},
      .bus_id = 0,
      .address = address,
      .instance_id = serial,
  };
}

[[nodiscard]] AcceptedInventory inventory_with(
    const std::span<const DriverIdentity> identities) noexcept {
  AcceptedInventory inventory{};
  for (const DriverIdentity& current : identities) {
    const InventoryBuildStatus status =
        enenra::core::append_inventory_device(inventory, current, kTemperatureCapability);
    if (status != InventoryBuildStatus::ok) {
      return {};
    }
  }
  return inventory;
}

enum class WriteBehavior : std::uint8_t {
  success,
  fail_before_atomic_write,
  commit_then_report_error,
  commit_then_fail_readback,
};

class FakeInventoryStorage final : public enenra::core::IInventoryStorage {
 public:
  [[nodiscard]] InventoryStorageReadResult read_slot(
      const std::size_t slot, const std::span<std::uint8_t> output) noexcept override {
    if (fail_readback_) {
      return {.status = InventoryStorageStatus::io_error, .detail = 0x1003U};
    }
    if (slot >= slots_.size()) {
      return {.status = InventoryStorageStatus::io_error, .detail = 0xBAD0U};
    }
    if (!present_[slot]) {
      return {.status = InventoryStorageStatus::not_found};
    }
    if (slots_[slot].size > output.size()) {
      return {.status = InventoryStorageStatus::capacity_exceeded, .size = slots_[slot].size};
    }
    std::copy_n(slots_[slot].bytes.begin(), slots_[slot].size, output.begin());
    return {.status = InventoryStorageStatus::ok, .size = slots_[slot].size};
  }

  [[nodiscard]] InventoryStorageResult write_slot(
      const std::size_t slot, const std::span<const std::uint8_t> bytes) noexcept override {
    if (slot >= slots_.size() || bytes.size() > slots_[slot].bytes.size()) {
      return {.status = InventoryStorageStatus::io_error, .detail = 0xBAD1U};
    }
    if (write_behavior_ == WriteBehavior::fail_before_atomic_write) {
      return {.status = InventoryStorageStatus::io_error, .detail = 0x1001U};
    }
    slots_[slot] = {};
    std::copy(bytes.begin(), bytes.end(), slots_[slot].bytes.begin());
    slots_[slot].size = bytes.size();
    present_[slot] = true;
    fail_readback_ = write_behavior_ == WriteBehavior::commit_then_fail_readback;
    if (write_behavior_ == WriteBehavior::commit_then_report_error) {
      return {.status = InventoryStorageStatus::io_error, .detail = 0x1002U};
    }
    return {.status = InventoryStorageStatus::ok};
  }

  void set_write_behavior(const WriteBehavior behavior) noexcept { write_behavior_ = behavior; }
  void restore_reads() noexcept { fail_readback_ = false; }
  [[nodiscard]] InventoryBlob& slot(const std::size_t index) noexcept { return slots_[index]; }
  void set_present(const std::size_t index, const bool present) noexcept {
    present_[index] = present;
  }

 private:
  std::array<InventoryBlob, enenra::core::kInventorySlotCount> slots_{};
  std::array<bool, enenra::core::kInventorySlotCount> present_{};
  WriteBehavior write_behavior_{WriteBehavior::success};
  bool fail_readback_{};
};

void rewrite_crc(InventoryBlob& blob) noexcept {
  const std::size_t crc_offset = blob.size - enenra::core::kInventoryChecksumEncodedSize;
  const std::uint32_t crc = enenra::core::crc32_ieee({blob.bytes.data(), crc_offset});
  blob.bytes[crc_offset] = static_cast<std::uint8_t>(crc);
  blob.bytes[crc_offset + 1U] = static_cast<std::uint8_t>(crc >> 8U);
  blob.bytes[crc_offset + 2U] = static_cast<std::uint8_t>(crc >> 16U);
  blob.bytes[crc_offset + 3U] = static_cast<std::uint8_t>(crc >> 24U);
}

}  // namespace

TEST_CASE("shared IEEE CRC32 matches the standard check value") {
  constexpr std::array<std::uint8_t, 9> input{'1', '2', '3', '4', '5', '6', '7', '8', '9'};
  CHECK_EQ(enenra::core::crc32_ieee(input), 0xCBF4'3926U);
}

TEST_CASE("accepted inventory codec preserves complete bounded identity") {
  constexpr std::array identities{identity("fake_a", 0x1234'5678'9ABC'DEF0ULL, 0x40)};
  AcceptedInventory source = inventory_with(identities);
  source.generation = 7;
  InventoryBlob encoded{};
  CHECK_EQ(enenra::core::encode_inventory(source, encoded), InventoryCodecStatus::ok);
  CHECK(encoded.size <= encoded.bytes.size());

  AcceptedInventory decoded{};
  CHECK_EQ(enenra::core::decode_inventory({encoded.bytes.data(), encoded.size}, decoded),
           InventoryCodecStatus::ok);
  CHECK(enenra::core::equivalent_inventory(source, decoded));
  CHECK_EQ(decoded.devices.size(), 1);
  if (decoded.devices.size() != 1U) {
    return;
  }
  CHECK_EQ(decoded.devices[0].driver_type.view(), std::string_view{"fake_a"});
  CHECK_EQ(decoded.devices[0].manufacturer_serial.numeric_value, 0x1234'5678'9ABC'DEF0ULL);
  CHECK_EQ(decoded.expected_capabilities(),
           enenra::core::capability_bit(CapabilityId::temperature));
}

TEST_CASE("repository distinguishes absence corruption and incompatible schema") {
  constexpr std::array identities{identity("fake_a", 1, 0x40)};
  const AcceptedInventory candidate = inventory_with(identities);
  FakeInventoryStorage storage;
  InventoryRepository repository(storage);
  CHECK_EQ(repository.load(), InventoryLoadStatus::absent);
  CHECK_EQ(repository.commit(candidate), InventoryCommitStatus::committed);
  CHECK_EQ(repository.load(), InventoryLoadStatus::valid);

  storage.slot(0).bytes[enenra::core::kInventoryHeaderEncodedSize] ^= 0x01U;
  CHECK_EQ(repository.load(), InventoryLoadStatus::corrupt);

  storage.slot(0) = {};
  AcceptedInventory encoded_source = candidate;
  encoded_source.generation = 1;
  CHECK_EQ(enenra::core::encode_inventory(encoded_source, storage.slot(0)),
           InventoryCodecStatus::ok);
  if (storage.slot(0).size == 0U) {
    return;
  }
  storage.set_present(0, true);
  storage.slot(0).bytes[4] = 0xFFU;
  storage.slot(0).bytes[5] = 0x7FU;
  rewrite_crc(storage.slot(0));
  CHECK_EQ(repository.load(), InventoryLoadStatus::incompatible);
}

TEST_CASE("first enrollment interruption selects absence or the complete new generation") {
  constexpr std::array identities{identity("fake_a", 1, 0x40)};
  const AcceptedInventory candidate = inventory_with(identities);

  FakeInventoryStorage storage;
  InventoryRepository repository(storage);
  CHECK_EQ(repository.load(), InventoryLoadStatus::absent);
  storage.set_write_behavior(WriteBehavior::fail_before_atomic_write);
  CHECK_EQ(repository.commit(candidate), InventoryCommitStatus::storage_error);
  InventoryRepository rebooted_after_failure(storage);
  CHECK_EQ(rebooted_after_failure.load(), InventoryLoadStatus::absent);

  storage.set_write_behavior(WriteBehavior::commit_then_report_error);
  CHECK_EQ(rebooted_after_failure.commit(candidate), InventoryCommitStatus::committed);
  InventoryRepository rebooted_after_commit(storage);
  CHECK_EQ(rebooted_after_commit.load(), InventoryLoadStatus::valid);
  CHECK(rebooted_after_commit.current() != nullptr);
  if (rebooted_after_commit.current() == nullptr) {
    return;
  }
  CHECK(enenra::core::equivalent_inventory(*rebooted_after_commit.current(), candidate, false));
}

TEST_CASE("replacement interruption preserves the old or complete new generation") {
  constexpr std::array old_identities{identity("fake_a", 1, 0x40)};
  constexpr std::array new_identities{identity("fake_a", 2, 0x40)};
  const AcceptedInventory old_inventory = inventory_with(old_identities);
  const AcceptedInventory new_inventory = inventory_with(new_identities);

  FakeInventoryStorage storage;
  InventoryRepository repository(storage);
  CHECK_EQ(repository.load(), InventoryLoadStatus::absent);
  CHECK_EQ(repository.commit(old_inventory), InventoryCommitStatus::committed);
  storage.set_write_behavior(WriteBehavior::fail_before_atomic_write);
  CHECK_EQ(repository.commit(new_inventory), InventoryCommitStatus::storage_error);
  InventoryRepository rebooted_old(storage);
  CHECK_EQ(rebooted_old.load(), InventoryLoadStatus::valid);
  CHECK(rebooted_old.current() != nullptr);
  if (rebooted_old.current() == nullptr) {
    return;
  }
  CHECK(enenra::core::equivalent_inventory(*rebooted_old.current(), old_inventory, false));

  storage.set_write_behavior(WriteBehavior::commit_then_report_error);
  CHECK_EQ(rebooted_old.commit(new_inventory), InventoryCommitStatus::committed);
  InventoryRepository rebooted_new(storage);
  CHECK_EQ(rebooted_new.load(), InventoryLoadStatus::valid);
  CHECK(rebooted_new.current() != nullptr);
  if (rebooted_new.current() == nullptr) {
    return;
  }
  CHECK(enenra::core::equivalent_inventory(*rebooted_new.current(), new_inventory, false));
  CHECK_EQ(rebooted_new.current()->generation, 2);
}

TEST_CASE("REC-001: unreadable acceptance verification restarts without repeating the write") {
  using enenra::core::SystemControl;
  using enenra::core::SystemControlAction;
  using enenra::core::SystemControlStatus;
  constexpr std::array old_identities{identity("fake_a", 1, 0x40)};
  constexpr std::array new_identities{identity("fake_a", 2, 0x40)};
  FakeInventoryStorage storage;
  InventoryRepository repository(storage);
  CHECK_EQ(repository.load(), InventoryLoadStatus::absent);
  CHECK_EQ(repository.commit(inventory_with(old_identities)), InventoryCommitStatus::committed);

  SystemControl control;
  CHECK_EQ(control.request_rescan(), SystemControlStatus::ok);
  CHECK_EQ(control.begin_rescan(), SystemControlStatus::ok);
  CHECK_EQ(control.complete_rescan(inventory_with(new_identities), repository.current()),
           SystemControlStatus::ok);
  CHECK_EQ(control.request_accept(), SystemControlStatus::ok);
  const auto* proposal = control.proposal_for_commit(repository.current());
  CHECK(proposal != nullptr);
  if (proposal == nullptr) {
    return;
  }
  storage.set_write_behavior(WriteBehavior::commit_then_fail_readback);
  const auto result = repository.commit(*proposal);
  CHECK_EQ(result, InventoryCommitStatus::verification_unavailable);
  CHECK_EQ(repository.last_storage_detail(), 0x1003U);
  CHECK(repository.current() == nullptr);
  CHECK_EQ(control.complete_accept(result), SystemControlStatus::storage_error);
  CHECK_EQ(control.action(), SystemControlAction::restart);
  CHECK(control.proposal() == nullptr);

  storage.restore_reads();
  InventoryRepository rebooted(storage);
  CHECK_EQ(rebooted.load(), InventoryLoadStatus::valid);
  CHECK(rebooted.current() != nullptr);
  if (rebooted.current() == nullptr) {
    return;
  }
  CHECK_EQ(rebooted.current()->generation, 2U);
  CHECK(equivalent_inventory(*rebooted.current(), inventory_with(new_identities), false));
}

TEST_CASE("a corrupt newest slot falls back to the previous complete generation") {
  constexpr std::array old_identities{identity("fake_a", 1, 0x40)};
  constexpr std::array new_identities{identity("fake_a", 2, 0x40)};
  const AcceptedInventory old_inventory = inventory_with(old_identities);
  const AcceptedInventory new_inventory = inventory_with(new_identities);

  FakeInventoryStorage storage;
  InventoryRepository repository(storage);
  CHECK_EQ(repository.load(), InventoryLoadStatus::absent);
  CHECK_EQ(repository.commit(old_inventory), InventoryCommitStatus::committed);
  CHECK_EQ(repository.commit(new_inventory), InventoryCommitStatus::committed);

  storage.slot(1).bytes[enenra::core::kInventoryHeaderEncodedSize] ^= 0x01U;
  InventoryRepository rebooted(storage);
  CHECK_EQ(rebooted.load(), InventoryLoadStatus::valid);
  CHECK(rebooted.current() != nullptr);
  if (rebooted.current() == nullptr) {
    return;
  }
  CHECK_EQ(rebooted.current()->generation, 1);
  CHECK(enenra::core::equivalent_inventory(*rebooted.current(), old_inventory, false));
}

TEST_CASE("reconciliation classifies unchanged missing replaced and new devices") {
  constexpr std::array accepted_identities{identity("fake_a", 1, 0x40),
                                           identity("fake_b", 2, 0x41)};
  constexpr std::array found_identities{identity("fake_a", 1, 0x40), identity("fake_b", 22, 0x41),
                                        identity("fake_c", 3, 0x42)};
  const AcceptedInventory accepted = inventory_with(accepted_identities);
  const AcceptedInventory found = inventory_with(found_identities);

  const auto result = enenra::core::reconcile_inventory(accepted, found.devices.values());
  CHECK_EQ(result.status, enenra::core::InventoryReconciliationStatus::ok);
  CHECK_FALSE(result.unchanged());
  CHECK_EQ(result.matched_count, 1);
  CHECK_EQ(result.missing_count, 0);
  CHECK_EQ(result.replaced_count, 1);
  CHECK_EQ(result.new_found_indices.size(), 1);
  CHECK_EQ(result.accepted_states[0], InventoryDeviceMatch::matched);
  CHECK_EQ(result.accepted_states[1], InventoryDeviceMatch::replaced);

  const std::array only_first{found.devices[0]};
  const auto missing = enenra::core::reconcile_inventory(accepted, only_first);
  CHECK_EQ(missing.matched_count, 1);
  CHECK_EQ(missing.missing_count, 1);
  CHECK_EQ(missing.accepted_states[1], InventoryDeviceMatch::missing);
}

TEST_CASE("accepted device remains distinguishable when its provider is omitted") {
  const auto omitted =
      enenra::core::unavailable_inventory_device_health(InventoryDeviceMatch::missing, false);
  CHECK_EQ(omitted.state, enenra::core::DriverState::unavailable);
  CHECK_EQ(omitted.last_error.status, enenra::core::OperationStatus::unsupported);
  CHECK_EQ(omitted.last_error.context, enenra::core::OperationContext::identity);

  const auto physically_missing =
      enenra::core::unavailable_inventory_device_health(InventoryDeviceMatch::missing, true);
  CHECK_EQ(physically_missing.last_error.status, enenra::core::OperationStatus::no_match);

  const auto replaced =
      enenra::core::unavailable_inventory_device_health(InventoryDeviceMatch::replaced, true);
  CHECK_EQ(replaced.last_error.status, enenra::core::OperationStatus::configuration_mismatch);
}

TEST_CASE("controlled rescan changes authority only after explicit acceptance") {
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
  const auto difference =
      enenra::core::reconcile_inventory(*repository.current(), proposed.devices.values());
  CHECK_EQ(difference.replaced_count, 1);
  CHECK_EQ(difference.new_found_indices.size(), 1);

  InventoryRepository after_rejection(storage);
  CHECK_EQ(after_rejection.load(), InventoryLoadStatus::valid);
  CHECK(after_rejection.current() != nullptr);
  if (after_rejection.current() == nullptr) {
    return;
  }
  CHECK(enenra::core::equivalent_inventory(*after_rejection.current(), accepted, false));

  CHECK_EQ(after_rejection.commit(proposed), InventoryCommitStatus::committed);
  InventoryRepository after_acceptance(storage);
  CHECK_EQ(after_acceptance.load(), InventoryLoadStatus::valid);
  CHECK(after_acceptance.current() != nullptr);
  if (after_acceptance.current() == nullptr) {
    return;
  }
  CHECK(enenra::core::equivalent_inventory(*after_acceptance.current(), proposed, false));
}

TEST_CASE("inventory diagnostics retain one complete accepted-versus-observed reconciliation") {
  constexpr std::array accepted_identities{identity("fake_a", 1, 0x40), identity("fake_b", 2, 0x41),
                                           identity("fake_d", 4, 0x43)};
  constexpr std::array observed_identities{
      identity("fake_a", 1, 0x40), identity("fake_b", 22, 0x41), identity("fake_c", 3, 0x42)};
  AcceptedInventory accepted = inventory_with(accepted_identities);
  AcceptedInventory observed = inventory_with(observed_identities);
  accepted.generation = 7U;

  enenra::core::InventoryDiagnosticsSnapshot snapshot{};
  CHECK_EQ(enenra::core::build_inventory_diagnostics_snapshot({.captured_ms = 1234U,
                                                               .load = InventoryLoadStatus::valid,
                                                               .storage_detail = 0x55U,
                                                               .accepted = &accepted,
                                                               .observed = &observed},
                                                              snapshot),
           enenra::core::InventoryDiagnosticsBuildStatus::ok);
  CHECK(snapshot.accepted_available);
  CHECK(snapshot.observed_available);
  CHECK(snapshot.reconciliation_available);
  CHECK_EQ(snapshot.accepted.generation, 7U);
  CHECK_EQ(snapshot.storage_detail, 0x55U);
  CHECK_EQ(snapshot.reconciliation.matched_count, 1U);
  CHECK_EQ(snapshot.reconciliation.missing_count, 1U);
  CHECK_EQ(snapshot.reconciliation.replaced_count, 1U);
  CHECK_EQ(snapshot.reconciliation.new_found_indices.size(), 1U);
  CHECK_EQ(snapshot.reconciliation.accepted_states[0], InventoryDeviceMatch::matched);
  CHECK_EQ(snapshot.reconciliation.accepted_states[1], InventoryDeviceMatch::replaced);
  CHECK_EQ(snapshot.reconciliation.accepted_states[2], InventoryDeviceMatch::missing);

  accepted.devices[0].model = {};
  observed.devices[0].model = {};
  CHECK_EQ(snapshot.accepted.devices[0].model.view(), "Test Model");
  CHECK_EQ(snapshot.observed.devices[0].model.view(), "Test Model");
}

TEST_CASE("inventory diagnostics validate a complete non-authoritative rescan proposal") {
  constexpr std::array accepted_identities{identity("fake_a", 1, 0x40)};
  constexpr std::array proposal_identities{identity("fake_a", 2, 0x40),
                                           identity("fake_b", 3, 0x41)};
  AcceptedInventory accepted = inventory_with(accepted_identities);
  const AcceptedInventory proposal = inventory_with(proposal_identities);
  accepted.generation = 4U;

  enenra::core::SystemControl control;
  CHECK_EQ(control.request_rescan(), enenra::core::SystemControlStatus::ok);
  CHECK_EQ(control.begin_rescan(), enenra::core::SystemControlStatus::ok);
  CHECK_EQ(control.complete_rescan(proposal, &accepted), enenra::core::SystemControlStatus::ok);

  enenra::core::InventoryDiagnosticsSnapshot snapshot{};
  CHECK_EQ(enenra::core::build_inventory_diagnostics_snapshot(
               {.captured_ms = 99U,
                .load = InventoryLoadStatus::valid,
                .accepted = &accepted,
                .observed = control.proposal(),
                .observation_kind = enenra::core::InventoryObservationKind::rescan_proposal,
                .control = control.snapshot()},
               snapshot),
           enenra::core::InventoryDiagnosticsBuildStatus::ok);
  CHECK_EQ(snapshot.control.state, enenra::core::SystemControlState::awaiting_rescan_decision);
  CHECK(snapshot.control.has_proposal);
  CHECK_EQ(snapshot.observation_kind, enenra::core::InventoryObservationKind::rescan_proposal);
  CHECK_EQ(snapshot.reconciliation.replaced_count, 1U);
  CHECK_EQ(snapshot.reconciliation.new_found_indices.size(), 1U);
}

TEST_CASE("inventory diagnostics represent repository failure without inventing a device set") {
  enenra::core::InventoryDiagnosticsSnapshot snapshot{};
  CHECK_EQ(
      enenra::core::build_inventory_diagnostics_snapshot(
          {.captured_ms = 42U, .load = InventoryLoadStatus::corrupt, .storage_detail = 0xCAFEU},
          snapshot),
      enenra::core::InventoryDiagnosticsBuildStatus::ok);
  CHECK_FALSE(snapshot.accepted_available);
  CHECK_FALSE(snapshot.observed_available);
  CHECK_FALSE(snapshot.reconciliation_available);
  CHECK_EQ(snapshot.load, InventoryLoadStatus::corrupt);
  CHECK_EQ(snapshot.storage_detail, 0xCAFEU);
}

TEST_CASE("inventory diagnostics reject inconsistent repository and proposal state") {
  constexpr std::array identities{identity("fake_a", 1, 0x40)};
  AcceptedInventory accepted = inventory_with(identities);
  AcceptedInventory observed = inventory_with(identities);
  accepted.generation = 2U;
  enenra::core::InventoryDiagnosticsSnapshot snapshot{};

  CHECK_EQ(enenra::core::build_inventory_diagnostics_snapshot(
               {.captured_ms = 1U, .load = InventoryLoadStatus::valid}, snapshot),
           enenra::core::InventoryDiagnosticsBuildStatus::inconsistent_repository);

  enenra::core::SystemControlSnapshot inconsistent_control{};
  inconsistent_control.has_proposal = true;
  inconsistent_control.base_generation = accepted.generation;
  inconsistent_control.proposed_device_count = observed.devices.size();
  CHECK_EQ(enenra::core::build_inventory_diagnostics_snapshot({.captured_ms = 1U,
                                                               .load = InventoryLoadStatus::valid,
                                                               .accepted = &accepted,
                                                               .observed = &observed,
                                                               .control = inconsistent_control},
                                                              snapshot),
           enenra::core::InventoryDiagnosticsBuildStatus::invalid_control_state);

  observed.devices[0].instance_id = 0U;
  CHECK_EQ(enenra::core::build_inventory_diagnostics_snapshot({.captured_ms = 1U,
                                                               .load = InventoryLoadStatus::valid,
                                                               .accepted = &accepted,
                                                               .observed = &observed},
                                                              snapshot),
           enenra::core::InventoryDiagnosticsBuildStatus::invalid_observed);
}
