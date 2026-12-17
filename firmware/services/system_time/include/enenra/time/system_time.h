#pragma once

/// @file
/// @brief Shared UTC wall-clock and system-time-zone contract.

#include <cstdint>
#include <ctime>
#include <string_view>

#include "enenra/core/bounded_text.h"
#include "enenra/core/metric.h"
#include "enenra/time/time_zone_catalog.h"

namespace enenra::time {

using TimeZoneName = core::BoundedText<kMaximumTimeZoneNameBytes>;

enum class WallClockValidity : std::uint8_t {
  unavailable,
  valid,
};

enum class WallClockSource : std::uint8_t {
  none,
  sntp,
  manual,
};

enum class WallClockSynchronizationResult : std::uint8_t {
  none,
  success,
  failed,
};

enum class TimeZoneApplyStatus : std::uint8_t {
  applied,
  unknown_identifier,
  platform_error,
};

inline constexpr std::int64_t kMinimumManualUtcUnixSeconds = 946'684'800;
inline constexpr std::int64_t kMaximumManualUtcUnixSeconds = 7'258'118'399;

enum class ManualTimeSynchronizationStatus : std::uint8_t {
  none,
  applied,
  invalid_time,
  platform_error,
};

struct TimePlatformResult {
  bool ok{};
  std::uint32_t detail{};
};

class IWallClockPlatform {
 public:
  virtual ~IWallClockPlatform() = default;
  [[nodiscard]] virtual TimePlatformResult apply_time_zone(
      std::string_view posix_rule) noexcept = 0;
  [[nodiscard]] virtual TimePlatformResult set_utc_unix_seconds(
      std::int64_t utc_unix_seconds) noexcept = 0;
};

struct ManualTimeSynchronizationResult {
  ManualTimeSynchronizationStatus status{ManualTimeSynchronizationStatus::none};
  std::uint32_t detail{};
};

struct WallClockSnapshot {
  WallClockValidity validity{WallClockValidity::unavailable};
  WallClockSource source{WallClockSource::none};
  WallClockSynchronizationResult last_result{WallClockSynchronizationResult::none};
  WallClockSource last_attempt_source{WallClockSource::none};
  TimeZoneName time_zone{};
  std::int64_t utc_unix_seconds{};
  std::int64_t last_sync_unix_seconds{};
  core::MonotonicTimeMs captured_ms{};
  core::MonotonicTimeMs last_sync_ms{};
  core::MonotonicTimeMs last_attempt_ms{};
  core::MonotonicTimeMs synchronization_age_ms{};
  core::MonotonicTimeMs last_attempt_age_ms{};
  std::uint32_t last_detail{};
};

/// Projects the active station zone into civil date/time fields for display and scheduling.
/// Call with a current snapshot on the task that applies the platform time zone.
[[nodiscard]] bool local_calendar(const WallClockSnapshot& clock, std::tm& calendar) noexcept;

struct WallClockSynchronizationObservation {
  WallClockSource source{WallClockSource::none};
  std::int64_t utc_unix_seconds{};
  core::MonotonicTimeMs observed_ms{};
};

struct WallClockSynchronizationFailure {
  WallClockSource source{WallClockSource::none};
  std::uint32_t detail{};
  core::MonotonicTimeMs observed_ms{};
};

/// Owns bounded wall-clock validity/source state without creating a task, timer, or allocation.
class WallClockService final {
 public:
  explicit WallClockService(IWallClockPlatform& platform) noexcept : platform_(&platform) {}

  [[nodiscard]] TimeZoneApplyStatus apply_time_zone(std::string_view iana_name) noexcept;
  [[nodiscard]] ManualTimeSynchronizationResult synchronize_manual(
      std::int64_t utc_unix_seconds, core::MonotonicTimeMs now_ms) noexcept;
  [[nodiscard]] bool observe_synchronization(
      const WallClockSynchronizationObservation& observation) noexcept;
  [[nodiscard]] bool observe_failure(const WallClockSynchronizationFailure& failure) noexcept;
  [[nodiscard]] WallClockSnapshot snapshot(core::MonotonicTimeMs now_ms) const noexcept;

 private:
  IWallClockPlatform* platform_{};
  TimeZoneName time_zone_{};
  WallClockValidity validity_{WallClockValidity::unavailable};
  WallClockSource source_{WallClockSource::none};
  WallClockSynchronizationResult last_result_{WallClockSynchronizationResult::none};
  WallClockSource last_attempt_source_{WallClockSource::none};
  std::int64_t synchronized_utc_seconds_{};
  core::MonotonicTimeMs synchronized_at_ms_{};
  core::MonotonicTimeMs last_attempt_ms_{};
  std::uint32_t last_detail_{};
};

[[nodiscard]] std::string_view to_string(WallClockValidity value) noexcept;
[[nodiscard]] std::string_view to_string(WallClockSource value) noexcept;
[[nodiscard]] std::string_view to_string(WallClockSynchronizationResult value) noexcept;
[[nodiscard]] std::string_view to_string(ManualTimeSynchronizationStatus value) noexcept;

}  // namespace enenra::time
