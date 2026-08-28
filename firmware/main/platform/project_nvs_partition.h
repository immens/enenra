#pragma once

/// @file
/// @brief Single initialization and erase owner for the project-owned NVS partition.

#include <cstdint>
#include <string_view>

namespace enenra::station {

inline constexpr char kProjectNvsPartitionName[] = "enenra_data";

enum class ProjectNvsProtection : std::uint8_t {
  plaintext_development,
  hmac_efuse,
};

enum class ProjectNvsStatus : std::uint8_t {
  not_initialized,
  ready,
  hmac_key_missing,
  hmac_key_wrong_purpose,
  hmac_key_not_read_protected,
  security_provider_error,
  key_derivation_error,
  partition_error,
  erase_error,
};

struct ProjectNvsSnapshot {
  ProjectNvsProtection protection{ProjectNvsProtection::plaintext_development};
  ProjectNvsStatus status{ProjectNvsStatus::not_initialized};
  std::uint32_t detail{};
  std::int8_t hmac_key_id{-1};

  [[nodiscard]] bool ready() const noexcept { return status == ProjectNvsStatus::ready; }
};

[[nodiscard]] constexpr std::string_view to_string(const ProjectNvsProtection protection) noexcept {
  switch (protection) {
    case ProjectNvsProtection::plaintext_development:
      return "plaintext_development";
    case ProjectNvsProtection::hmac_efuse:
      return "hmac_efuse";
  }
  return "unknown";
}

[[nodiscard]] constexpr std::string_view to_string(const ProjectNvsStatus status) noexcept {
  switch (status) {
    case ProjectNvsStatus::not_initialized:
      return "not_initialized";
    case ProjectNvsStatus::ready:
      return "ready";
    case ProjectNvsStatus::hmac_key_missing:
      return "hmac_key_missing";
    case ProjectNvsStatus::hmac_key_wrong_purpose:
      return "hmac_key_wrong_purpose";
    case ProjectNvsStatus::hmac_key_not_read_protected:
      return "hmac_key_not_read_protected";
    case ProjectNvsStatus::security_provider_error:
      return "security_provider_error";
    case ProjectNvsStatus::key_derivation_error:
      return "key_derivation_error";
    case ProjectNvsStatus::partition_error:
      return "partition_error";
    case ProjectNvsStatus::erase_error:
      return "erase_error";
  }
  return "unknown";
}

/// Initializes exactly one plaintext-development or HMAC-protected project NVS partition.
///
/// The protected path consumes only a previously provisioned, read-protected HMAC_UP eFuse key.
/// It never generates or writes a key. Namespace adapters may open only while ready() is true.
class ProjectNvsPartition final {
 public:
  ProjectNvsPartition() noexcept = default;
  ~ProjectNvsPartition();

  [[nodiscard]] bool initialize() noexcept;
  [[nodiscard]] bool erase() noexcept;
  [[nodiscard]] bool ready() const noexcept { return snapshot_.ready(); }
  [[nodiscard]] const ProjectNvsSnapshot& snapshot() const noexcept { return snapshot_; }

 private:
  ProjectNvsPartition(const ProjectNvsPartition&) noexcept = delete;
  ProjectNvsPartition& operator=(const ProjectNvsPartition&) noexcept = delete;

  void deinitialize() noexcept;

  ProjectNvsSnapshot snapshot_{};
  bool initialized_{};
};

}  // namespace enenra::station
