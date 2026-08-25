#pragma once

/// @file
/// @brief ESP-IDF NVS adapter for the owner-verifier storage domain.

#include <cstdint>
#include <span>

#include "enenra/auth/owner_auth.h"
#include "nvs.h"
#include "platform/project_nvs_partition.h"

namespace enenra::station {

class NvsOwnerCredentialStorage final : public auth::IOwnerCredentialStorage {
 public:
  explicit NvsOwnerCredentialStorage(ProjectNvsPartition& partition) noexcept
      : partition_(&partition) {}
  ~NvsOwnerCredentialStorage() override;

  [[nodiscard]] bool initialize() noexcept;
  void close() noexcept;
  [[nodiscard]] std::uint32_t initialization_detail() const noexcept {
    return initialization_detail_;
  }

  [[nodiscard]] auth::OwnerCredentialStorageReadResult read(
      std::span<std::uint8_t> output) noexcept override;
  [[nodiscard]] auth::OwnerCredentialStorageResult write(
      std::span<const std::uint8_t> bytes) noexcept override;
  [[nodiscard]] auth::OwnerCredentialStorageResult erase() noexcept override;

  NvsOwnerCredentialStorage(const NvsOwnerCredentialStorage&) noexcept = delete;
  NvsOwnerCredentialStorage& operator=(const NvsOwnerCredentialStorage&) noexcept = delete;

 private:
  ProjectNvsPartition* partition_{};
  nvs_handle_t handle_{};
  std::uint32_t initialization_detail_{};
};

}  // namespace enenra::station
