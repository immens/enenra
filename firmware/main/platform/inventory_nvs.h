#pragma once

/// @file
/// @brief ESP-IDF NVS adapter for the accepted-inventory ownership domain.

#include <cstddef>
#include <cstdint>
#include <span>

#include "enenra/core/inventory.h"
#include "nvs.h"

namespace enenra::station {

/// Stores each complete A/B inventory generation in the project-owned NVS partition.
class NvsInventoryStorage final : public core::IInventoryStorage {
 public:
  NvsInventoryStorage() noexcept = default;
  ~NvsInventoryStorage() override;

  [[nodiscard]] bool initialize() noexcept;
  [[nodiscard]] std::uint32_t initialization_detail() const noexcept {
    return initialization_detail_;
  }

  [[nodiscard]] core::InventoryStorageReadResult read_slot(
      std::size_t slot, std::span<std::uint8_t> output) noexcept override;
  [[nodiscard]] core::InventoryStorageResult write_slot(
      std::size_t slot, std::span<const std::uint8_t> bytes) noexcept override;
  [[nodiscard]] core::InventoryStorageResult erase_domain() noexcept override;

  /// Closes and erases the complete project-owned NVS partition for confirmed factory reset.
  /// A caller shall restart the MCU after this operation, regardless of its result.
  [[nodiscard]] core::InventoryStorageResult erase_application_partition() noexcept;

 private:
  NvsInventoryStorage(const NvsInventoryStorage&) noexcept = delete;
  NvsInventoryStorage& operator=(const NvsInventoryStorage&) noexcept = delete;

  [[nodiscard]] static const char* slot_key(std::size_t slot) noexcept;

  nvs_handle_t handle_{};
  std::uint32_t initialization_detail_{};
};

}  // namespace enenra::station
