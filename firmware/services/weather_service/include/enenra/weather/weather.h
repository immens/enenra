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
#include "enenra/weather/weather_condition.h"
#include "enenra/weather/weather_configuration.h"

namespace enenra::weather {

inline constexpr std::size_t kForecastHourCount = 6U;
inline constexpr std::uint32_t kWeatherHourSeconds = 3'600U;
inline constexpr std::int64_t kForecastWindowSeconds =
    static_cast<std::int64_t>(kForecastHourCount) * kWeatherHourSeconds;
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
  authentication_failed,
  rate_limited,
  quota_exhausted,
  unsupported_profile,
  location_unavailable,
  response_too_large,
  payload_invalid,
  cancelled,
  internal_error,
  provider_error,
};

enum class ProviderPollStatus : std::uint8_t {
  idle,
  pending,
  complete,
};

enum class WeatherOrigin : std::uint8_t { unknown, observation, model, mixed };

enum class WeatherField : std::uint8_t {
  condition,
  air_temperature,
  apparent_temperature,
  relative_humidity,
  dew_point,
  precipitation_amount,
  wind_speed,
  wind_direction,
  wind_gusts,
  visibility,
  any_probability,
  rain_probability,
  snow_probability,
};

using WeatherFields = std::uint16_t;

[[nodiscard]] constexpr WeatherFields field_bit(const WeatherField field) noexcept {
  return static_cast<WeatherFields>(1U << static_cast<unsigned>(field));
}

[[nodiscard]] constexpr bool has_field(const WeatherFields fields,
                                       const WeatherField field) noexcept {
  return (fields & field_bit(field)) != 0U;
}

/// Static potential fields and policy for one admitted access profile.
struct WeatherProfile {
  std::string_view id;
  std::string_view access_profile;
  std::string_view name;
  std::string_view attribution_url;
  core::MonotonicTimeMs minimum_refresh_ms{};
  core::MonotonicTimeMs current_retention_ms{kCurrentExpiryMs};
  core::MonotonicTimeMs forecast_retention_ms{kForecastExpiryMs};
  std::uint32_t forecast_resolution_seconds{};
  std::uint8_t forecast_horizon_hours{};
  std::uint8_t maximum_requests{};
  WeatherFields current_fields{};
  WeatherFields forecast_fields{};
  bool requires_key{};
  bool fixed_refresh_interval{};  ///< Use minimum_refresh_ms instead of the shared preference.
  core::MonotonicTimeMs minimum_attempt_interval_ms{};
};

/// UTC interval for period-valued fields in a record. Zero endpoints indicate unavailable.
struct WeatherPeriod {
  std::int64_t start_utc_seconds{};
  std::int64_t end_utc_seconds{};
};

struct CurrentWeather {
  std::int64_t utc_unix_seconds{};
  WeatherPeriod period{};
  float air_temperature_c{};
  float apparent_temperature_c{};
  float relative_humidity_percent{};
  float dew_point_c{};
  float precipitation_mm{};
  float wind_speed_kmh{};
  float wind_direction_degrees{};
  float wind_gusts_kmh{};
  float visibility_m{};
  std::uint32_t resolution_seconds{};
  WeatherFields fields{};
  WeatherCondition condition{};
  WeatherOrigin origin{};
};

struct ForecastWeather {
  std::int64_t utc_unix_seconds{};
  WeatherPeriod period{};
  float air_temperature_c{};
  float precipitation_mm{};
  std::uint32_t resolution_seconds{};
  WeatherFields fields{};
  WeatherCondition condition{};
  WeatherOrigin origin{};
  std::uint8_t any_probability_percent{};
  std::uint8_t rain_probability_percent{};
  std::uint8_t snow_probability_percent{};
};

struct WeatherData {
  CurrentWeather current{};
  std::array<ForecastWeather, kForecastHourCount> forecast{};
  std::int64_t forecast_start_utc_seconds{};
  std::int64_t provider_issued_utc_seconds{};
  std::uint8_t forecast_count{};
};

[[nodiscard]] bool has_usable_weather(const WeatherData& data) noexcept;

struct ForecastQuery {
  std::int32_t latitude_e6{};
  std::int32_t longitude_e6{};
  /// Valid wall-clock observation at refresh start; forecast begins at the following UTC hour.
  std::int64_t reference_utc_seconds{};
};

struct ForecastRequest {
  ForecastQuery query{};
  WeatherApiKey api_key{};
  ProviderId provider{};
  std::uint32_t generation{};
};

/// First UTC slot strictly after a nonnegative, validated wall-clock reference.
[[nodiscard]] constexpr std::int64_t forecast_start(
    const std::int64_t reference_utc_seconds) noexcept {
  return (reference_utc_seconds / kWeatherHourSeconds + 1) * kWeatherHourSeconds;
}

/// Provider-native error evidence, never certificate/hostname or request/credential contents.
struct TransportError {
  std::int32_t tls_code{};            ///< Signed TLS-library error; zero when none was captured.
  std::uint32_t certificate_flags{};  ///< TLS-library certificate-verification bitmask.
  std::int32_t socket_errno{};        ///< Observed errno; may be from a nonblocking retry.
};

/// Relative to the worker's request deadline origin. No request or response content.
struct TransferProgress {
  static constexpr std::uint32_t kAbsent = std::numeric_limits<std::uint32_t>::max();
  static constexpr std::uint16_t kAbsentMs = std::numeric_limits<std::uint16_t>::max();
  /// Offsets inside a 15 s transfer. Keep the final elapsed time full width for overruns.
  [[nodiscard]] static constexpr std::uint16_t offset_ms(std::uint64_t ms) noexcept {
    return ms < kAbsentMs ? static_cast<std::uint16_t>(ms) : kAbsentMs - 1U;
  }
  std::uint32_t elapsed_ms{kAbsent};
  std::uint16_t sent_ms{kAbsentMs};
  std::uint16_t first_byte_ms{kAbsentMs};
  std::uint16_t headers_complete_ms{kAbsentMs};
  std::uint16_t first_body_ms{kAbsentMs};
  std::uint16_t last_byte_ms{kAbsentMs};
  std::uint16_t socket_last_byte_ms{kAbsentMs};
  /// Between TLS read attempts, including retries without new data.
  std::uint32_t max_poll_gap_ms{};
  std::uint32_t read_waits{};
  std::uint32_t received_bytes{};  ///< Plain HTTP bytes including headers and chunk framing.
  std::uint32_t body_bytes{};
  std::uint32_t content_length{kAbsent};
  std::uint32_t minimum_free_stack_bytes{kAbsent};
  /// Ciphertext reads after sending, excluding connection setup. Absent without observation.
  std::uint32_t socket_bytes{kAbsent};
  std::uint32_t socket_bytes_since_http{};
  std::uint16_t socket_waits{};
  std::uint16_t socket_want_bytes{};
  bool complete{};
};

struct StartupAttempt {
  TransferProgress transfer{};
  ProviderResultStatus status{};
  std::uint16_t http_status{};
};

/// Keep two startup failures and the following retry visible even after recovery.
using StartupAttempts = core::BoundedVector<StartupAttempt, 3>;

struct ProviderResult {
  WeatherData data{};
  ProviderResultStatus status{ProviderResultStatus::none};
  std::uint32_t detail{};
  TransportError transport_error{};
  std::uint32_t retry_after_seconds{};
  std::uint16_t http_status{};
  std::uint32_t generation{};
  TransferProgress transfer{};
};

/// Caller-owned volatile cache and mailbox receive scratch, placed in PSRAM on target.
struct WeatherStorage {
  WeatherData data{};
  ProviderResult provider_scratch{};
  StartupAttempts startup_attempts{};
};

class IWeatherProvider {
 public:
  virtual ~IWeatherProvider() = default;
  /// Returns a static descriptor for an admitted provider, or nullptr.
  [[nodiscard]] virtual const WeatherProfile* profile(ProviderId provider) const noexcept = 0;
  [[nodiscard]] virtual bool start(const ForecastRequest& request) noexcept = 0;
  [[nodiscard]] virtual ProviderPollStatus poll(ProviderResult& output) noexcept = 0;
  virtual void cancel() noexcept = 0;
};

struct WeatherSnapshot {
  WeatherData data{};
  StartupAttempts startup_attempts{};
  const WeatherProfile* profile{};
  ProviderId provider_id{};
  location::LocationConfiguration location{};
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
  core::MonotonicTimeMs current_expiry_ms{};
  core::MonotonicTimeMs forecast_expiry_ms{};
  core::MonotonicTimeMs effective_refresh_ms{};
  std::uint32_t last_detail{};
  TransportError transport_error{};
  std::uint32_t retry_after_seconds{};
  std::uint16_t last_http_status{};
  std::uint8_t consecutive_failures{};
  /// At least one successful acquisition for the active configuration, even after expiry.
  bool has_acquisition{};
};

/// Fixed-state owner of weather pacing, retry, freshness, and the one volatile Forecast cache.
class WeatherService final {
 public:
  WeatherService(IWeatherProvider& provider, WeatherStorage& storage) noexcept
      : provider_(&provider),
        storage_(&storage),
        profile_(provider.profile(ProviderId::open_meteo)) {}

  [[nodiscard]] bool apply_configuration(const WeatherConfiguration& configuration,
                                         core::MonotonicTimeMs now_ms) noexcept;
  void service(core::MonotonicTimeMs now_ms, bool network_available,
               const time::WallClockSnapshot& wall_clock) noexcept;
  [[nodiscard]] WeatherSnapshot snapshot(core::MonotonicTimeMs now_ms) const noexcept;
  [[nodiscard]] bool enabled() const noexcept { return configuration_.enabled; }
  [[nodiscard]] std::uint64_t revision() const noexcept { return revision_; }
  [[nodiscard]] core::MonotonicTimeMs next_action_ms() const noexcept { return next_action_ms_; }

 private:
  [[nodiscard]] core::MonotonicTimeMs effective_refresh_ms() const noexcept;
  void wait_for_dependencies() noexcept;
  void clear_data() noexcept;
  void expire_data(core::MonotonicTimeMs now_ms,
                   const time::WallClockSnapshot& wall_clock) noexcept;
  [[nodiscard]] WeatherFreshness current_freshness(core::MonotonicTimeMs now_ms) const noexcept;
  [[nodiscard]] WeatherFreshness forecast_freshness(core::MonotonicTimeMs now_ms) const noexcept;
  void process_result(const ProviderResult& result, core::MonotonicTimeMs now_ms,
                      const time::WallClockSnapshot& wall_clock) noexcept;
  void schedule_success() noexcept;
  void schedule_failure(core::MonotonicTimeMs now_ms) noexcept;
  [[nodiscard]] static core::MonotonicTimeMs retry_delay_ms(std::uint8_t failure_count) noexcept;

  IWeatherProvider* provider_{};
  WeatherStorage* storage_{};
  const WeatherProfile* profile_{};
  WeatherConfiguration configuration_{};
  ProviderResultStatus last_result_{ProviderResultStatus::none};
  WeatherServiceState state_{WeatherServiceState::disabled};
  core::MonotonicTimeMs acquired_ms_{};
  core::MonotonicTimeMs current_expiry_ms_{};
  core::MonotonicTimeMs forecast_expiry_ms_{};
  core::MonotonicTimeMs next_action_ms_{std::numeric_limits<core::MonotonicTimeMs>::max()};
  std::array<core::MonotonicTimeMs, kWeatherProviderCount> provider_not_before_{};
  std::int64_t acquired_utc_seconds_{};
  std::uint64_t revision_{};
  std::uint32_t last_detail_{};
  TransportError transport_error_{};
  std::uint32_t retry_after_seconds_{};
  std::uint32_t generation_{};
  std::uint16_t last_http_status_{};
  std::uint8_t consecutive_failures_{};
  bool has_data_{};
  bool request_pending_{};
  bool dependencies_available_{};
};

[[nodiscard]] std::string_view to_string(WeatherServiceState value) noexcept;
[[nodiscard]] std::string_view to_string(WeatherFreshness value) noexcept;
[[nodiscard]] std::string_view to_string(ProviderResultStatus value) noexcept;
[[nodiscard]] std::string_view to_string(WeatherCondition value) noexcept;
[[nodiscard]] std::string_view to_string(WeatherOrigin value) noexcept;
[[nodiscard]] std::string_view to_string(WeatherField value) noexcept;

}  // namespace enenra::weather
