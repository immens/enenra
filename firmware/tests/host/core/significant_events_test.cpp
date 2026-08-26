#include "enenra/core/significant_events.h"

#include <doctest/doctest.h>

#include <cstddef>

namespace {

namespace core = enenra::core;

[[nodiscard]] core::SignificantEvent event(const core::MonotonicTimeMs timestamp_ms) noexcept {
  return {
      .timestamp_ms = timestamp_ms,
      .subject_instance_id = timestamp_ms + 100U,
      .kind = core::SignificantEventKind::sensor_state_changed,
      .previous_driver_state = core::DriverState::initializing,
      .current_driver_state = core::DriverState::operational,
  };
}

TEST_CASE("significant event ring preserves chronological order") {
  core::SignificantEventRing ring;
  CHECK_EQ(ring.append(event(10U)), core::SignificantEventRingStatus::ok);
  CHECK_EQ(ring.append(event(20U)), core::SignificantEventRingStatus::ok);

  const core::SignificantEventRingSnapshot snapshot = ring.snapshot();
  CHECK_EQ(snapshot.count, 2U);
  CHECK_EQ(snapshot.overwritten_count, 0U);

  core::SignificantEvent first{};
  core::SignificantEvent second{};
  CHECK_EQ(ring.read(snapshot, 0U, first), core::SignificantEventRingStatus::ok);
  CHECK_EQ(ring.read(snapshot, 1U, second), core::SignificantEventRingStatus::ok);
  CHECK_EQ(first.sequence, 1U);
  CHECK_EQ(first.timestamp_ms, 10U);
  CHECK_EQ(second.sequence, 2U);
  CHECK_EQ(second.timestamp_ms, 20U);
}

TEST_CASE("significant event ring overwrites oldest and counts every overwrite") {
  core::SignificantEventRing ring;
  for (std::size_t index = 0U; index < core::kSignificantEventCapacity + 3U; ++index) {
    CHECK_EQ(ring.append(event(index)), core::SignificantEventRingStatus::ok);
  }

  const core::SignificantEventRingSnapshot snapshot = ring.snapshot();
  CHECK_EQ(snapshot.count, core::kSignificantEventCapacity);
  CHECK_EQ(snapshot.overwritten_count, 3U);
  core::SignificantEvent oldest{};
  core::SignificantEvent newest{};
  CHECK_EQ(ring.read(snapshot, 0U, oldest), core::SignificantEventRingStatus::ok);
  CHECK_EQ(ring.read(snapshot, snapshot.count - 1U, newest), core::SignificantEventRingStatus::ok);
  CHECK_EQ(oldest.timestamp_ms, 3U);
  CHECK_EQ(newest.timestamp_ms, core::kSignificantEventCapacity + 2U);
}

TEST_CASE("significant event snapshots expire after an append") {
  core::SignificantEventRing ring;
  CHECK_EQ(ring.append(event(1U)), core::SignificantEventRingStatus::ok);
  const core::SignificantEventRingSnapshot stale = ring.snapshot();
  CHECK_EQ(ring.append(event(2U)), core::SignificantEventRingStatus::ok);
  core::SignificantEvent output{};
  CHECK_EQ(ring.read(stale, 0U, output), core::SignificantEventRingStatus::snapshot_expired);
  CHECK_EQ(ring.read(ring.snapshot(), 2U, output), core::SignificantEventRingStatus::out_of_range);
  CHECK_EQ(ring.append({}), core::SignificantEventRingStatus::invalid_event);
}

TEST_CASE("significant event taxonomy is stable and derives category and severity") {
  CHECK_EQ(core::to_string(core::SignificantEventKind::source_fallback), "source.fallback");
  CHECK_EQ(core::significant_event_category(core::SignificantEventKind::source_fallback),
           core::SignificantEventCategory::source_selection);
  CHECK_EQ(core::significant_event_severity({.kind = core::SignificantEventKind::source_fallback}),
           core::SignificantEventSeverity::warning);
  CHECK_EQ(core::significant_event_category(core::SignificantEventKind::recovery_succeeded),
           core::SignificantEventCategory::recovery);
  CHECK_EQ(
      core::significant_event_severity({.kind = core::SignificantEventKind::sensor_device_fault}),
      core::SignificantEventSeverity::error);
  CHECK_EQ(
      core::significant_event_severity({.kind = core::SignificantEventKind::sensor_state_changed,
                                        .current_driver_state = core::DriverState::degraded}),
      core::SignificantEventSeverity::warning);
}

TEST_CASE("a newly constructed ring contains no persisted event history") {
  core::SignificantEventRing ring;
  CHECK_EQ(ring.snapshot().count, 0U);
  CHECK_EQ(ring.snapshot().overwritten_count, 0U);
}

}  // namespace
