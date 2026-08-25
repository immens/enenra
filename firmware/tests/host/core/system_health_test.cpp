#include "enenra/core/system_health.h"

#include <doctest/doctest.h>

namespace {

namespace core = enenra::core;

[[nodiscard]] core::SystemHealthSnapshot healthy_snapshot() noexcept {
  core::SystemHealthSnapshot result{};
  result.revision = 3U;
  result.project_storage.status = core::SystemSubsystemStatus::healthy;
  result.configuration.status = core::SystemSubsystemStatus::healthy;
  result.authentication.status = core::SystemSubsystemStatus::healthy;
  result.authentication.authority = core::AuthenticationAuthorityState::configured;
  result.inventory.status = core::SystemSubsystemStatus::healthy;
  result.station = core::SystemSubsystemStatus::healthy;
  return result;
}

}  // namespace

TEST_CASE("system health remains separate from environmental and sensor state") {
  const core::SystemHealthSummary summary = core::summarize_system_health(healthy_snapshot());
  CHECK_EQ(summary.status, core::SystemSubsystemStatus::healthy);
  CHECK_EQ(summary.issue, core::SystemHealthIssue::none);
}

TEST_CASE("safe configuration defaults remain an actionable degraded system state") {
  core::SystemHealthSnapshot snapshot = healthy_snapshot();
  snapshot.configuration.status = core::SystemSubsystemStatus::degraded;
  snapshot.configuration.initialization = core::ConfigurationInitializeStatus::ready_safe_defaults;
  snapshot.configuration.initialization_available = true;
  snapshot.configuration.load = core::ConfigurationLoadStatus::incompatible;

  const core::SystemHealthSummary summary = core::summarize_system_health(snapshot);
  CHECK_EQ(summary.status, core::SystemSubsystemStatus::degraded);
  CHECK_EQ(summary.issue, core::SystemHealthIssue::configuration_safe_defaults);
}

TEST_CASE("blocking startup faults outrank degraded but usable subsystems") {
  core::SystemHealthSnapshot snapshot = healthy_snapshot();
  snapshot.configuration.status = core::SystemSubsystemStatus::degraded;
  snapshot.inventory.status = core::SystemSubsystemStatus::failed;
  snapshot.station = core::SystemSubsystemStatus::failed;

  core::SystemHealthSummary summary = core::summarize_system_health(snapshot);
  CHECK_EQ(summary.status, core::SystemSubsystemStatus::failed);
  CHECK_EQ(summary.issue, core::SystemHealthIssue::inventory_unavailable);

  snapshot.project_storage.status = core::SystemSubsystemStatus::failed;
  summary = core::summarize_system_health(snapshot);
  CHECK_EQ(summary.issue, core::SystemHealthIssue::project_storage_unavailable);
}

TEST_CASE("open owner authority is healthy while failed-closed authorization is blocking") {
  core::SystemHealthSnapshot snapshot = healthy_snapshot();
  snapshot.authentication.authority = core::AuthenticationAuthorityState::open;
  CHECK_EQ(core::summarize_system_health(snapshot).status, core::SystemSubsystemStatus::healthy);

  snapshot.authentication.status = core::SystemSubsystemStatus::failed;
  snapshot.authentication.authority = core::AuthenticationAuthorityState::failed_closed;
  const core::SystemHealthSummary summary = core::summarize_system_health(snapshot);
  CHECK_EQ(summary.status, core::SystemSubsystemStatus::failed);
  CHECK_EQ(summary.issue, core::SystemHealthIssue::authentication_unavailable);
}

TEST_CASE("inventory mismatch and incomplete startup have distinct summaries") {
  core::SystemHealthSnapshot snapshot = healthy_snapshot();
  snapshot.inventory.status = core::SystemSubsystemStatus::degraded;
  core::SystemHealthSummary summary = core::summarize_system_health(snapshot);
  CHECK_EQ(summary.status, core::SystemSubsystemStatus::degraded);
  CHECK_EQ(summary.issue, core::SystemHealthIssue::inventory_mismatch);

  snapshot = {};
  summary = core::summarize_system_health(snapshot);
  CHECK_EQ(summary.status, core::SystemSubsystemStatus::starting);
  CHECK_EQ(summary.issue, core::SystemHealthIssue::none);
}
