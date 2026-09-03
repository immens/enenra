#pragma once

/// @file
/// @brief Presentation-neutral bounded external-weather service contract.

#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <string_view>

#include "enenra/core/metric.h"
#include "enenra/weather/weather_configuration.h"

namespace enenra::weather {

inline constexpr std::size_t kForecastHourCount = 6U;
inline constexpr std::string_view kProviderId = "open_meteo";
inline constexpr std::string_view kProviderName = "Open-Meteo.com";
inline constexpr std::string_view kProviderAttributionUrl = "https://open-meteo.com/";
inline constexpr core::MonotonicTimeMs kCurrentFreshMs =
    core::MonotonicTimeMs{3U} * 60U * 60U * 1'000U;
inline constexpr core::MonotonicTimeMs kCurrentExpiryMs =
    core::MonotonicTimeMs{6U} * 60U * 60U * 1'000U;
inline constexpr core::MonotonicTimeMs kForecastFreshMs =
    core::MonotonicTimeMs{24U} * 60U * 60U * 1'000U;
inline constexpr core::MonotonicTimeMs kForecastExpiryMs =
    core::MonotonicTimeMs{48U} * 60U * 60U * 1'000U;

enum class WeatherServiceState : std::uint8_t {
  disabled,
  unconfigured,
  waiting_for_dependencies,
  fetching,
  ready,
  stale,
  provider_failed,
};

enum class WeatherFreshness : std::uint8_t {
  unavailable,
  fresh,
  stale,
  expired,
};

enum class ProviderResultStatus : std::uint8_t {
  none,
  success,
  busy,
  dns_failed,
  connection_failed,
  tls_failed,
  timeout,
  http_error,
  rate_limited,
  response_too_large,
  payload_invalid,
  cancelled,
  internal_error,
};

enum class ProviderPollStatus : std::uint8_t {
  idle,
  pending,
  complete,
};

struct CurrentWeather {
  std::int64_t utc_unix_seconds{};
  float air_temperature_c{};
  float apparent_temperature_c{};
  float relative_humidity_percent{};
  float dew_point_c{};
  float precipitation_mm{};
  float wind_speed_kmh{};
  float wind_direction_degrees{};
  float wind_gusts_kmh{};
  float visibility_m{};
  std::uint16_t weather_code{};
};

struct HourlyWeather {
  std::int64_t utc_unix_seconds{};
  float air_temperature_c{};
  float precipitation_mm{};
  std::uint16_t weather_code{};
  std::uint8_t precipitation_probability_percent{};
};

struct WeatherData {
  CurrentWeather current{};
  std::array<HourlyWeather, kForecastHourCount> hourly{};
  std::uint8_t hourly_count{};
  bool current_present{};
};

/// Caller-owned bulk volatile cache storage.
///
/// The maintained target places this object in static PSRAM. WeatherService retains only a
/// non-owning pointer and keeps its frequently accessed control state internally.
struct ForecastRequest {
  std::int32_t latitude_e6{};
  std::int32_t longitude_e6{};
  /// Valid wall-clock observation at refresh start; forecast begins at the following UTC hour.
  std::int64_t reference_utc_seconds{};
};

struct ProviderResult {
  WeatherData data{};
  ProviderResultStatus status{ProviderResultStatus::none};
  std::uint32_t detail{};
  std::uint32_t retry_after_seconds{};
  std::uint16_t http_status{};
};

struct WeatherStorage {
  WeatherData data{};
  ProviderResult provider_scratch{};
};

class IWeatherProvider {
 public:
  virtual ~IWeatherProvider() = default;
  [[nodiscard]] virtual bool start(const ForecastRequest& request) noexcept = 0;
  [[nodiscard]] virtual ProviderPollStatus poll(ProviderResult& output) noexcept = 0;
  virtual void cancel() noexcept = 0;
};

struct WeatherSnapshot {
  WeatherData data{};
  location::LocationLabel location_label{};
  time::TimeZoneName time_zone{};
  ProviderResultStatus last_result{ProviderResultStatus::none};
  WeatherServiceState state{WeatherServiceState::disabled};
  WeatherFreshness current_freshness{WeatherFreshness::unavailable};
  WeatherFreshness forecast_freshness{WeatherFreshness::unavailable};
  RefreshInterval refresh_interval{RefreshInterval::hour_1};
  std::uint64_t revision{};
  std::int64_t acquired_utc_seconds{};
  core::MonotonicTimeMs captured_ms{};
  core::MonotonicTimeMs acquired_ms{};
  core::MonotonicTimeMs next_action_ms{std::numeric_limits<core::MonotonicTimeMs>::max()};
  core::MonotonicTimeMs age_ms{};
  std::int32_t latitude_e6{};
  std::int32_t longitude_e6{};
  std::uint32_t last_detail{};
  std::uint32_t retry_after_seconds{};
  std::uint16_t last_http_status{};
  std::uint8_t consecutive_failures{};
};

/// Fixed-state owner of weather pacing, retry, freshness, and the one volatile Forecast cache.
class WeatherService final {
 public:
  WeatherService(IWeatherProvider& provider, WeatherStorage& storage) noexcept
      : provider_(&provider), storage_(&storage) {}

  [[nodiscard]] bool apply_configuration(const WeatherConfiguration& configuration,
                                         core::MonotonicTimeMs now_ms) noexcept;
  void service(core::MonotonicTimeMs now_ms, bool network_available,
               const time::WallClockSnapshot& wall_clock) noexcept;
  [[nodiscard]] WeatherSnapshot snapshot(core::MonotonicTimeMs now_ms) const noexcept;
  [[nodiscard]] core::MonotonicTimeMs next_action_ms() const noexcept { return next_action_ms_; }

 private:
  void clear_data() noexcept;
  void process_result(const ProviderResult& result, core::MonotonicTimeMs now_ms,
                      const time::WallClockSnapshot& wall_clock) noexcept;
  void schedule_failure(const ProviderResult& result, core::MonotonicTimeMs now_ms) noexcept;
  [[nodiscard]] static core::MonotonicTimeMs retry_delay_ms(std::uint8_t failure_count) noexcept;

  IWeatherProvider* provider_{};
  WeatherStorage* storage_{};
  WeatherConfiguration configuration_{};
  ProviderResultStatus last_result_{ProviderResultStatus::none};
  WeatherServiceState state_{WeatherServiceState::disabled};
  core::MonotonicTimeMs acquired_ms_{};
  core::MonotonicTimeMs next_action_ms_{std::numeric_limits<core::MonotonicTimeMs>::max()};
  std::int64_t acquired_utc_seconds_{};
  std::uint64_t revision_{};
  std::uint32_t last_detail_{};
  std::uint32_t retry_after_seconds_{};
  std::uint16_t last_http_status_{};
  std::uint8_t consecutive_failures_{};
  bool has_data_{};
  bool request_pending_{};
  bool dependencies_were_available_{};
};

[[nodiscard]] std::string_view to_string(WeatherServiceState value) noexcept;
[[nodiscard]] std::string_view to_string(WeatherFreshness value) noexcept;
[[nodiscard]] std::string_view to_string(ProviderResultStatus value) noexcept;

}  // namespace enenra::weather
