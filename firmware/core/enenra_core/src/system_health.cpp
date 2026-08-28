#include "enenra/core/system_health.h"

namespace enenra::core {
namespace {

[[nodiscard]] bool is_failed(const SystemSubsystemStatus status) noexcept {
  return status == SystemSubsystemStatus::failed;
}

}  // namespace

SystemHealthSummary summarize_system_health(const SystemHealthSnapshot& snapshot) noexcept {
  if (is_failed(snapshot.project_storage.status)) {
    return {.status = SystemSubsystemStatus::failed,
            .issue = SystemHealthIssue::project_storage_unavailable};
  }
  if (is_failed(snapshot.configuration.status)) {
    return {.status = SystemSubsystemStatus::failed,
            .issue = SystemHealthIssue::configuration_unavailable};
  }
  if (is_failed(snapshot.authentication.status)) {
    return {.status = SystemSubsystemStatus::failed,
            .issue = SystemHealthIssue::authentication_unavailable};
  }
  if (is_failed(snapshot.inventory.status)) {
    return {.status = SystemSubsystemStatus::failed,
            .issue = SystemHealthIssue::inventory_unavailable};
  }
  if (is_failed(snapshot.station)) {
    return {.status = SystemSubsystemStatus::failed,
            .issue = SystemHealthIssue::station_unavailable};
  }
  if (snapshot.configuration.status == SystemSubsystemStatus::degraded) {
    return {.status = SystemSubsystemStatus::degraded,
            .issue = SystemHealthIssue::configuration_safe_defaults};
  }
  if (snapshot.inventory.status == SystemSubsystemStatus::degraded) {
    return {.status = SystemSubsystemStatus::degraded,
            .issue = SystemHealthIssue::inventory_mismatch};
  }
  if (snapshot.project_storage.status == SystemSubsystemStatus::starting ||
      snapshot.configuration.status == SystemSubsystemStatus::starting ||
      snapshot.authentication.status == SystemSubsystemStatus::starting ||
      snapshot.inventory.status == SystemSubsystemStatus::starting ||
      snapshot.station == SystemSubsystemStatus::starting) {
    return {};
  }
  return {.status = SystemSubsystemStatus::healthy, .issue = SystemHealthIssue::none};
}

std::string_view to_string(const SystemSubsystemStatus status) noexcept {
  switch (status) {
    case SystemSubsystemStatus::starting:
      return "starting";
    case SystemSubsystemStatus::healthy:
      return "healthy";
    case SystemSubsystemStatus::degraded:
      return "degraded";
    case SystemSubsystemStatus::failed:
      return "failed";
  }
  return "unknown";
}

std::string_view to_string(const SystemHealthIssue issue) noexcept {
  switch (issue) {
    case SystemHealthIssue::none:
      return "none";
    case SystemHealthIssue::project_storage_unavailable:
      return "project_storage_unavailable";
    case SystemHealthIssue::configuration_unavailable:
      return "configuration_unavailable";
    case SystemHealthIssue::configuration_safe_defaults:
      return "configuration_safe_defaults";
    case SystemHealthIssue::authentication_unavailable:
      return "authentication_unavailable";
    case SystemHealthIssue::inventory_unavailable:
      return "inventory_unavailable";
    case SystemHealthIssue::inventory_mismatch:
      return "inventory_mismatch";
    case SystemHealthIssue::station_unavailable:
      return "station_unavailable";
  }
  return "unknown";
}

std::string_view to_string(const AuthenticationAuthorityState state) noexcept {
  switch (state) {
    case AuthenticationAuthorityState::starting:
      return "starting";
    case AuthenticationAuthorityState::open:
      return "open";
    case AuthenticationAuthorityState::configured:
      return "configured";
    case AuthenticationAuthorityState::failed_closed:
      return "failed_closed";
  }
  return "unknown";
}

}  // namespace enenra::core
