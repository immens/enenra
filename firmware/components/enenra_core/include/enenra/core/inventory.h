#pragma once

/// @file
/// @brief Fixed-capacity accepted-inventory, reconciliation, and storage contracts.

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

#include "enenra/core/profile_capacity.h"
#include "enenra/core/sensor_driver.h"

namespace enenra::core {

inline constexpr std::uint16_t kAcceptedInventorySchemaVersion = 1;
inline constexpr std::size_t kInventoryIdentityTextCapacity = 32;
inline constexpr std::size_t kInventorySlotCount = 2;
inline constexpr std::size_t kInventoryEntryEncodedSize = 162;
inline constexpr std::size_t kInventoryHeaderEncodedSize = 20;
inline constexpr std::size_t kInventoryChecksumEncodedSize = 4;
inline constexpr std::size_t kInventoryBlobCapacity =
    kInventoryHeaderEncodedSize + (kAcceptedInventoryCapacity * kInventoryEntryEncodedSize) +
    kInventoryChecksumEncodedSize;
inline constexpr std::size_t kNoInventoryIndex = static_cast<std::size_t>(-1);

/// Self-owned, NUL-terminated bounded text used by persistent identity records.
template <std::size_t Capacity>
class InventoryText final {
 public:
  [[nodiscard]] constexpr bool assign(const std::string_view value) noexcept {
    if (value.size() > Capacity) {
      return false;
    }
    storage_ = {};
    for (std::size_t index = 0; index < value.size(); ++index) {
      storage_[index] = value[index];
    }
    length_ = static_cast<std::uint8_t>(value.size());
    return true;
  }

  [[nodiscard]] constexpr std::string_view view() const noexcept {
    return {storage_.data(), length_};
  }
  [[nodiscard]] constexpr const char* c_str() const noexcept { return storage_.data(); }
  [[nodiscard]] constexpr std::uint8_t size() const noexcept { return length_; }
  [[nodiscard]] constexpr const std::array<char, Capacity + 1>& storage() const noexcept {
    return storage_;
  }

  friend constexpr bool operator==(const InventoryText&, const InventoryText&) noexcept = default;

 private:
  std::array<char, Capacity + 1> storage_{};
  std::uint8_t length_{};
};

using InventoryIdentityText = InventoryText<kInventoryIdentityTextCapacity>;

/// One self-contained accepted physical-device identity and its declared source capabilities.
struct InventoryDevice {
  InventoryIdentityText driver_type{};
  InventoryIdentityText manufacturer{};
  InventoryIdentityText model{};
  ManufacturerSerial manufacturer_serial{};
  FirmwareVersion firmware_version{};
  CapabilityMask capabilities{};
  std::uint64_t instance_id{};
  std::uint8_t bus_id{};
  std::uint8_t address{};

  [[nodiscard]] DriverIdentity identity_view() const noexcept;
  friend constexpr bool operator==(const InventoryDevice&,
                                   const InventoryDevice&) noexcept = default;
};

/// One complete accepted generation. Storage generation is repository-owned.
struct AcceptedInventory {
  std::uint64_t generation{};
  BoundedVector<InventoryDevice, kAcceptedInventoryCapacity> devices{};

  [[nodiscard]] CapabilityMask expected_capabilities() const noexcept;
};

enum class InventoryBuildStatus : std::uint8_t {
  ok,
  invalid_identity,
  invalid_capability,
  duplicate_device,
  capacity_exceeded,
};

/// Appends one validated, self-contained device record constructed from a live driver.
[[nodiscard]] InventoryBuildStatus append_inventory_device(
    AcceptedInventory& inventory, const DriverIdentity& identity,
    std::span<const SourceCapabilityDescriptor> capabilities) noexcept;
[[nodiscard]] InventoryBuildStatus validate_inventory(const AcceptedInventory& inventory) noexcept;
[[nodiscard]] bool equivalent_inventory(const AcceptedInventory& left,
                                        const AcceptedInventory& right,
                                        bool compare_generation = true) noexcept;
[[nodiscard]] bool same_inventory_association(const InventoryDevice& accepted,
                                              const InventoryDevice& found) noexcept;

enum class InventoryCodecStatus : std::uint8_t {
  ok,
  invalid_record,
  capacity_exceeded,
  corrupt,
  incompatible,
};

struct InventoryBlob {
  std::array<std::uint8_t, kInventoryBlobCapacity> bytes{};
  std::size_t size{};
};

/// Serializes without relying on compiler layout, padding, or host byte order.
[[nodiscard]] InventoryCodecStatus encode_inventory(const AcceptedInventory& inventory,
                                                    InventoryBlob& output) noexcept;
/// Validates magic, schema, exact length, content, and CRC before publishing a record.
[[nodiscard]] InventoryCodecStatus decode_inventory(std::span<const std::uint8_t> bytes,
                                                    AcceptedInventory& output) noexcept;
[[nodiscard]] std::uint32_t inventory_crc32(std::span<const std::uint8_t> bytes) noexcept;

enum class InventoryStorageStatus : std::uint8_t {
  ok,
  not_found,
  capacity_exceeded,
  io_error,
};

struct InventoryStorageReadResult {
  InventoryStorageStatus status{InventoryStorageStatus::io_error};
  std::size_t size{};
  std::uint32_t detail{};
};

struct InventoryStorageResult {
  InventoryStorageStatus status{InventoryStorageStatus::io_error};
  std::uint32_t detail{};
};

/// Narrow two-slot storage adapter. A successful slot write is atomic for one complete blob.
class IInventoryStorage {
 public:
  virtual ~IInventoryStorage() = default;
  [[nodiscard]] virtual InventoryStorageReadResult read_slot(
      std::size_t slot, std::span<std::uint8_t> output) noexcept = 0;
  [[nodiscard]] virtual InventoryStorageResult write_slot(
      std::size_t slot, std::span<const std::uint8_t> bytes) noexcept = 0;
  [[nodiscard]] virtual InventoryStorageResult erase_domain() noexcept = 0;
};

enum class InventoryLoadStatus : std::uint8_t {
  not_loaded,
  valid,
  absent,
  corrupt,
  incompatible,
  storage_error,
};

enum class InventoryCommitStatus : std::uint8_t {
  committed,
  invalid_record,
  no_authoritative_base,
  generation_exhausted,
  storage_error,
};

enum class InventoryEraseStatus : std::uint8_t {
  erased,
  storage_error,
};

/// Owns A/B generation selection and verified atomic inventory replacement.
class InventoryRepository final {
 public:
  explicit InventoryRepository(IInventoryStorage& storage) noexcept : storage_(&storage) {}

  [[nodiscard]] InventoryLoadStatus load() noexcept;
  [[nodiscard]] InventoryCommitStatus commit(const AcceptedInventory& candidate) noexcept;
  [[nodiscard]] InventoryEraseStatus erase() noexcept;

  [[nodiscard]] const AcceptedInventory* current() const noexcept;
  [[nodiscard]] InventoryLoadStatus load_status() const noexcept { return load_status_; }
  [[nodiscard]] std::uint32_t last_storage_detail() const noexcept { return last_storage_detail_; }
  [[nodiscard]] std::size_t encoded_size() const noexcept { return encoded_size_; }

 private:
  IInventoryStorage* storage_{};
  AcceptedInventory current_{};
  AcceptedInventory candidate_{};
  InventoryBlob scratch_{};
  InventoryLoadStatus load_status_{InventoryLoadStatus::not_loaded};
  std::uint32_t last_storage_detail_{};
  std::size_t encoded_size_{};
  std::size_t current_slot_{kNoInventoryIndex};
};

enum class InventoryDeviceMatch : std::uint8_t {
  matched,
  missing,
  replaced,
};

/// Builds the presentation-facing health for an accepted device that could not become live.
/// A provider omitted from the firmware is distinct from absent or replaced physical hardware.
[[nodiscard]] DriverDiagnosticSnapshot unavailable_inventory_device_health(
    InventoryDeviceMatch match, bool provider_available) noexcept;

enum class InventoryReconciliationStatus : std::uint8_t {
  ok,
  invalid_accepted,
  invalid_found,
  capacity_exceeded,
};

/// Index-only reconciliation result; accepted/found records remain caller-owned.
struct InventoryReconciliation {
  InventoryReconciliationStatus status{InventoryReconciliationStatus::invalid_accepted};
  std::array<InventoryDeviceMatch, kAcceptedInventoryCapacity> accepted_states{};
  std::array<std::size_t, kAcceptedInventoryCapacity> found_indices{};
  BoundedVector<std::size_t, kAcceptedInventoryCapacity> new_found_indices{};
  std::size_t accepted_count{};
  std::size_t found_count{};
  std::size_t matched_count{};
  std::size_t missing_count{};
  std::size_t replaced_count{};

  [[nodiscard]] bool unchanged() const noexcept;
};

/// Compares a complete discovered candidate with the authoritative accepted generation.
[[nodiscard]] InventoryReconciliation reconcile_inventory(
    const AcceptedInventory& accepted, std::span<const InventoryDevice> found) noexcept;

[[nodiscard]] std::string_view to_string(InventoryLoadStatus status) noexcept;
[[nodiscard]] std::string_view to_string(InventoryCommitStatus status) noexcept;

}  // namespace enenra::core
