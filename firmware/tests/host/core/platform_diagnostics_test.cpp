#include "enenra/core/platform_diagnostics.h"

#include <string_view>

#include "doctest/doctest.h"

namespace enenra::test {
namespace {

using namespace std::literals;

TEST_CASE("bounded diagnostic text owns accepted content and rejects overflow") {
  core::DiagnosticIdentityText text{};
  CHECK(text.assign("enenra"sv));
  CHECK_EQ(text.view(), "enenra"sv);
  CHECK_EQ(text.c_str()[text.size()], '\0');

  constexpr std::string_view oversized{"123456789012345678901234567890123"};
  CHECK_FALSE(text.assign(oversized));
  CHECK_EQ(text.view(), "enenra"sv);
}

TEST_CASE("resource percentages are rounded, bounded, and explicit for absent capacity") {
  CHECK_EQ(core::used_percent_hundredths(0U, 0U), 0U);
  CHECK_EQ(core::used_percent_hundredths(1'000U, 750U), 2'500U);
  CHECK_EQ(core::used_percent_hundredths(3U, 2U), 3'333U);
  CHECK_EQ(core::used_percent_hundredths(100U, 200U), 0U);
  CHECK_EQ(core::used_percent_hundredths(100U, 0U), 10'000U);
}

TEST_CASE("platform reset reasons use stable symbolic diagnostics") {
  CHECK_EQ(core::to_string(core::PlatformResetReason::power_on), "power_on"sv);
  CHECK_EQ(core::to_string(core::PlatformResetReason::brownout), "brownout"sv);
  CHECK_EQ(core::to_string(static_cast<core::PlatformResetReason>(0xFFU)), "unknown"sv);
}

TEST_CASE("station loop diagnostics publishes bounded windows without claiming CPU use") {
  core::StationLoopDiagnostics diagnostics;
  CHECK_FALSE(diagnostics.observe({
      .scheduled_deadline_ms = 1'000U,
      .cycle_started_us = 1'002'000U,
      .cycle_finished_us = 1'003'000U,
  }));
  CHECK_FALSE(diagnostics.snapshot().available);
  CHECK(diagnostics.observe({
      .scheduled_deadline_ms = 30'000U,
      .cycle_started_us = 31'002'000U,
      .cycle_finished_us = 31'005'000U,
  }));

  const core::StationLoopDiagnosticsSnapshot& snapshot = diagnostics.snapshot();
  CHECK(snapshot.available);
  CHECK_EQ(snapshot.cycle_count, 2U);
  CHECK_EQ(snapshot.window_duration_ms, 30'003U);
  CHECK_EQ(snapshot.cycle_wall_total_us, 4'000U);
  CHECK_EQ(snapshot.cycle_wall_max_us, 3'000U);
  CHECK_EQ(snapshot.scheduler_late_max_ms, 1'002U);
  CHECK_EQ(snapshot.cycle_wall_share_percent_hundredths, 1U);

  CHECK_FALSE(diagnostics.observe({
      .scheduled_deadline_ms = 100U,
      .cycle_started_us = 200U,
      .cycle_finished_us = 100U,
  }));
  CHECK_EQ(diagnostics.snapshot(), snapshot);
}

}  // namespace
}  // namespace enenra::test
