#pragma once

/// @file
/// @brief ESP-IDF NVS adapter for the user-configuration ownership domain.

#include <cstddef>
#include <cstdint>
#include <span>

#include "enenra/core/configuration.h"
#include "nvs.h"
#include "platform/project_nvs_partition.h"

namespace enenra::station {

/// Stores one complete versioned configuration generation in project-owned NVS.
/// The application partition shall be initialized before initialize() is called.
class NvsConfigurationStorage final : public core::IConfigurationStorage {
 public:
  explicit NvsConfigurationStorage(ProjectNvsPartition& partition) noexcept
      : partition_(&partition) {}
  ~NvsConfigurationStorage() override;

  [[nodiscard]] bool initialize() noexcept;
  void close() noexcept;
  [[nodiscard]] std::uint32_t initialization_detail() const noexcept {
    return initialization_detail_;
  }

  [[nodiscard]] core::ConfigurationStorageReadResult read(
      std::span<std::uint8_t> output) noexcept override;
  [[nodiscard]] core::ConfigurationStorageResult write(
      std::span<const std::uint8_t> bytes) noexcept override;
  [[nodiscard]] core::ConfigurationStorageResult erase_domain() noexcept override;

 private:
  NvsConfigurationStorage(const NvsConfigurationStorage&) noexcept = delete;
  NvsConfigurationStorage& operator=(const NvsConfigurationStorage&) noexcept = delete;

  ProjectNvsPartition* partition_{};
  nvs_handle_t handle_{};
  std::uint32_t initialization_detail_{};
};

}  // namespace enenra::station
