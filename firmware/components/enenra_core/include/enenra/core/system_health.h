#pragma once

/// @file
/// @brief Fixed presentation-neutral startup and persistent-subsystem health snapshot.

#include <cstddef>
#include <cstdint>
#include <string_view>

#include "enenra/core/configuration.h"
#include "enenra/core/inventory.h"

namespace enenra::core {

enum class SystemSubsystemStatus : std::uint8_t {
  starting,
  healthy,
  degraded,
  failed,
};

enum class SystemHealthIssue : std::uint8_t {
  none,
  project_storage_unavailable,
  configuration_unavailable,
  configuration_safe_defaults,
  inventory_unavailable,
  inventory_mismatch,
  station_unavailable,
};

struct ProjectStorageHealth {
  SystemSubsystemStatus status{SystemSubsystemStatus::starting};
  std::uint32_t detail{};
};

struct ConfigurationHealth {
  SystemSubsystemStatus status{SystemSubsystemStatus::starting};
  ConfigurationInitializeStatus initialization{ConfigurationInitializeStatus::apply_failed};
  ConfigurationLoadStatus load{ConfigurationLoadStatus::not_loaded};
  std::uint64_t generation{};
  std::uint32_t storage_detail{};
  bool initialization_available{};
};

struct InventoryHealth {
  SystemSubsystemStatus status{SystemSubsystemStatus::starting};
  InventoryLoadStatus load{InventoryLoadStatus::not_loaded};
  InventoryReconciliationStatus reconciliation{InventoryReconciliationStatus::invalid_accepted};
  std::uint64_t generation{};
  std::uint32_t storage_detail{};
  std::size_t accepted_count{};
  std::size_t found_count{};
  std::size_t matched_count{};
  std::size_t missing_count{};
  std::size_t replaced_count{};
  std::size_t additional_count{};
  bool reconciliation_available{};
};

/// This state is deliberately separate from StationModel. It describes startup and project-owned
/// persistent subsystems, not environmental quality, metric validity, or a sensor lifecycle.
struct SystemHealthSnapshot {
  std::uint64_t revision{};
  ProjectStorageHealth project_storage{};
  ConfigurationHealth configuration{};
  InventoryHealth inventory{};
  SystemSubsystemStatus station{SystemSubsystemStatus::starting};
};

struct SystemHealthSummary {
  SystemSubsystemStatus status{SystemSubsystemStatus::starting};
  SystemHealthIssue issue{SystemHealthIssue::none};
};

[[nodiscard]] SystemHealthSummary summarize_system_health(
    const SystemHealthSnapshot& snapshot) noexcept;
[[nodiscard]] std::string_view to_string(SystemSubsystemStatus status) noexcept;
[[nodiscard]] std::string_view to_string(SystemHealthIssue issue) noexcept;

}  // namespace enenra::core
