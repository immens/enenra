#pragma once

/// @file
/// @brief ESP-IDF NVS adapter for the accepted-inventory ownership domain.

#include <cstddef>
#include <cstdint>
#include <span>

#include "enenra/core/inventory.h"
#include "nvs.h"
#include "platform/project_nvs_partition.h"

namespace enenra::station {

/// Stores each complete A/B inventory generation in the project-owned NVS partition.
class NvsInventoryStorage final : public core::IInventoryStorage {
 public:
  explicit NvsInventoryStorage(ProjectNvsPartition& partition) noexcept : partition_(&partition) {}
  ~NvsInventoryStorage() override;

  [[nodiscard]] bool initialize() noexcept;
  void close() noexcept;
  [[nodiscard]] std::uint32_t initialization_detail() const noexcept {
    return initialization_detail_;
  }

  [[nodiscard]] core::InventoryStorageReadResult read_slot(
      std::size_t slot, std::span<std::uint8_t> output) noexcept override;
  [[nodiscard]] core::InventoryStorageResult write_slot(
      std::size_t slot, std::span<const std::uint8_t> bytes) noexcept override;
  [[nodiscard]] core::InventoryStorageResult erase_domain() noexcept override;

 private:
  NvsInventoryStorage(const NvsInventoryStorage&) noexcept = delete;
  NvsInventoryStorage& operator=(const NvsInventoryStorage&) noexcept = delete;

  [[nodiscard]] static const char* slot_key(std::size_t slot) noexcept;

  ProjectNvsPartition* partition_{};
  nvs_handle_t handle_{};
  std::uint32_t initialization_detail_{};
};

}  // namespace enenra::station
