#include "enenra/time/system_time.h"

#include <limits>

namespace enenra::time {
namespace {

[[nodiscard]] constexpr core::MonotonicTimeMs elapsed(const core::MonotonicTimeMs now,
                                                      const core::MonotonicTimeMs then) noexcept {
  return now >= then ? now - then : 0U;
}

}  // namespace

bool local_calendar(const WallClockSnapshot& clock, std::tm& calendar) noexcept {
  if (clock.validity != WallClockValidity::valid || clock.time_zone.view().empty()) {
    return false;
  }
  auto timestamp = static_cast<std::time_t>(clock.utc_unix_seconds);
  // tzdb 2026f skips Cuba's November 2026 rollback. The recurring rule catches up
  // on 2027-03-14 at 05:00 UTC. Convert directly to avoid crossing that transition.
  if (timestamp >= 1'793'509'200 && timestamp < 1'805'000'400 &&
      (clock.time_zone.view() == "America/Havana" || clock.time_zone.view() == "Cuba")) {
    timestamp -= 4LL * 3'600;
    return gmtime_r(&timestamp, &calendar) != nullptr;
  }
  return localtime_r(&timestamp, &calendar) != nullptr;
}

TimeZoneApplyStatus WallClockService::apply_time_zone(const std::string_view iana_name) noexcept {
  const TimeZoneLookup lookup = lookup_time_zone(iana_name);
  if (!lookup.found) {
    return TimeZoneApplyStatus::unknown_identifier;
  }
  const TimePlatformResult applied = platform_->apply_time_zone(lookup.posix_rule);
  if (!applied.ok || !time_zone_.assign(lookup.iana_name)) {
    return TimeZoneApplyStatus::platform_error;
  }
  return TimeZoneApplyStatus::applied;
}

ManualTimeSynchronizationResult WallClockService::synchronize_manual(
    const std::int64_t utc_unix_seconds, const core::MonotonicTimeMs now_ms) noexcept {
  if (utc_unix_seconds < kMinimumManualUtcUnixSeconds ||
      utc_unix_seconds > kMaximumManualUtcUnixSeconds) {
    return {.status = ManualTimeSynchronizationStatus::invalid_time};
  }

  const TimePlatformResult applied = platform_->set_utc_unix_seconds(utc_unix_seconds);
  if (!applied.ok) {
    static_cast<void>(observe_failure({
        .source = WallClockSource::manual,
        .detail = applied.detail,
        .observed_ms = now_ms,
    }));
    return {.status = ManualTimeSynchronizationStatus::platform_error, .detail = applied.detail};
  }

  static_cast<void>(observe_synchronization({
      .source = WallClockSource::manual,
      .utc_unix_seconds = utc_unix_seconds,
      .observed_ms = now_ms,
  }));
  return {.status = ManualTimeSynchronizationStatus::applied};
}

bool WallClockService::observe_synchronization(
    const WallClockSynchronizationObservation& observation) noexcept {
  if (observation.source == WallClockSource::none || observation.utc_unix_seconds < 0) {
    return false;
  }
  if (validity_ == WallClockValidity::valid && source_ == observation.source &&
      synchronized_utc_seconds_ == observation.utc_unix_seconds &&
      synchronized_at_ms_ == observation.observed_ms) {
    return false;
  }
  validity_ = WallClockValidity::valid;
  source_ = observation.source;
  last_result_ = WallClockSynchronizationResult::success;
  last_attempt_source_ = observation.source;
  synchronized_utc_seconds_ = observation.utc_unix_seconds;
  synchronized_at_ms_ = observation.observed_ms;
  last_attempt_ms_ = observation.observed_ms;
  last_detail_ = 0U;
  return true;
}

bool WallClockService::observe_failure(const WallClockSynchronizationFailure& failure) noexcept {
  if (failure.source == WallClockSource::none) {
    return false;
  }
  const bool changed = last_result_ != WallClockSynchronizationResult::failed ||
                       last_attempt_source_ != failure.source || last_detail_ != failure.detail;
  last_result_ = WallClockSynchronizationResult::failed;
  last_attempt_source_ = failure.source;
  last_attempt_ms_ = failure.observed_ms;
  last_detail_ = failure.detail;
  return changed;
}

WallClockSnapshot WallClockService::snapshot(const core::MonotonicTimeMs now_ms) const noexcept {
  WallClockSnapshot result{
      .validity = validity_,
      .source = source_,
      .last_result = last_result_,
      .last_attempt_source = last_attempt_source_,
      .time_zone = time_zone_,
      .captured_ms = now_ms,
      .last_sync_ms = synchronized_at_ms_,
      .last_attempt_ms = last_attempt_ms_,
      .last_detail = last_detail_,
  };
  if (validity_ == WallClockValidity::valid) {
    result.last_sync_unix_seconds = synchronized_utc_seconds_;
    result.synchronization_age_ms = elapsed(now_ms, synchronized_at_ms_);
    const std::uint64_t delta_seconds = result.synchronization_age_ms / 1'000U;
    const auto maximum_delta = static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max() -
                                                          synchronized_utc_seconds_);
    result.utc_unix_seconds =
        delta_seconds <= maximum_delta
            ? synchronized_utc_seconds_ + static_cast<std::int64_t>(delta_seconds)
            : std::numeric_limits<std::int64_t>::max();
  }
  if (last_result_ != WallClockSynchronizationResult::none) {
    result.last_attempt_age_ms = elapsed(now_ms, last_attempt_ms_);
  }
  return result;
}

std::string_view to_string(const WallClockValidity value) noexcept {
  switch (value) {
    case WallClockValidity::unavailable:
      return "unavailable";
    case WallClockValidity::valid:
      return "valid";
  }
  return "unknown";
}

std::string_view to_string(const WallClockSource value) noexcept {
  switch (value) {
    case WallClockSource::none:
      return "none";
    case WallClockSource::sntp:
      return "sntp";
    case WallClockSource::manual:
      return "manual";
  }
  return "unknown";
}

std::string_view to_string(const WallClockSynchronizationResult value) noexcept {
  switch (value) {
    case WallClockSynchronizationResult::none:
      return "none";
    case WallClockSynchronizationResult::success:
      return "success";
    case WallClockSynchronizationResult::failed:
      return "failed";
  }
  return "unknown";
}

std::string_view to_string(const ManualTimeSynchronizationStatus value) noexcept {
  switch (value) {
    case ManualTimeSynchronizationStatus::none:
      return "none";
    case ManualTimeSynchronizationStatus::applied:
      return "applied";
    case ManualTimeSynchronizationStatus::invalid_time:
      return "invalid_time";
    case ManualTimeSynchronizationStatus::platform_error:
      return "platform_error";
  }
  return "unknown";
}

}  // namespace enenra::time
