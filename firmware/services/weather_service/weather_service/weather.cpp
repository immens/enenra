#include "enenra/weather/weather.h"

#include <algorithm>
#include <limits>

namespace enenra::weather {
namespace {

constexpr core::MonotonicTimeMs kNoDeadline = std::numeric_limits<core::MonotonicTimeMs>::max();

struct FreshnessWindow {
  core::MonotonicTimeMs acquired_ms{};
  core::MonotonicTimeMs expiry_ms{};
  core::MonotonicTimeMs fresh_ms{};
  bool present{};
};

[[nodiscard]] WeatherFreshness freshness(const core::MonotonicTimeMs now_ms,
                                         const FreshnessWindow window) noexcept {
  if (window.expiry_ms == 0U) {
    return WeatherFreshness::unavailable;
  }
  if (now_ms > window.expiry_ms) {
    return WeatherFreshness::expired;
  }
  if (!window.present) {
    return WeatherFreshness::unavailable;
  }
  return core::monotonic_elapsed(now_ms, window.acquired_ms) <= window.fresh_ms
             ? WeatherFreshness::fresh
             : WeatherFreshness::stale;
}

}  // namespace

bool has_usable_weather(const WeatherData& data) noexcept {
  if (data.forecast_count > data.forecast.size()) {
    return false;
  }
  return (data.current.utc_unix_seconds > 0 &&
          has_field(data.current.fields, WeatherField::air_temperature)) ||
         std::ranges::any_of(std::span(data.forecast).first(data.forecast_count),
                             [](const ForecastWeather& record) {
                               return record.utc_unix_seconds > 0 &&
                                      has_field(record.fields, WeatherField::air_temperature);
                             });
}

bool WeatherService::apply_configuration(const WeatherConfiguration& configuration,
                                         const core::MonotonicTimeMs now_ms) noexcept {
  if (static_cast<std::size_t>(configuration.provider) >= kWeatherProviderCount) {
    return false;
  }
  const auto* profile = provider_->profile(configuration.provider);
  if (configuration.enabled && (configuration.location_label.view().empty() || profile == nullptr ||
                                profile->requires_key != !configuration.api_key.view().empty())) {
    return false;
  }
  if (configuration == configuration_) {
    return true;
  }
  const bool same_acquisition = configuration.enabled == configuration_.enabled &&
                                configuration.provider == configuration_.provider &&
                                configuration.latitude_e6 == configuration_.latitude_e6 &&
                                configuration.longitude_e6 == configuration_.longitude_e6 &&
                                configuration.api_key == configuration_.api_key;
  const bool interval_changed = configuration.refresh_interval != configuration_.refresh_interval;
  configuration_ = configuration;
  profile_ = profile;
  ++revision_;
  if (same_acquisition) {
    if (interval_changed && last_result_ == ProviderResultStatus::success) {
      schedule_success();
    }
    return true;
  }
  if (request_pending_) {
    provider_->cancel();
    request_pending_ = false;
  }
  clear_data();
  consecutive_failures_ = 0U;
  last_result_ = ProviderResultStatus::none;
  last_detail_ = 0U;
  transport_error_ = {};
  last_http_status_ = 0U;
  retry_after_seconds_ = 0U;
  dependencies_available_ = false;
  if (!configuration_.enabled) {
    state_ = WeatherServiceState::disabled;
    next_action_ms_ = kNoDeadline;
  } else {
    state_ = WeatherServiceState::waiting_for_dependencies;
    next_action_ms_ =
        std::max(now_ms, provider_not_before_[static_cast<std::size_t>(configuration_.provider)]);
  }
  return true;
}

void WeatherService::service(const core::MonotonicTimeMs now_ms, const bool network_available,
                             const time::WallClockSnapshot& wall_clock) noexcept {
  if (!configuration_.enabled) {
    state_ = WeatherServiceState::disabled;
    next_action_ms_ = kNoDeadline;
    return;
  }
  if (configuration_.location_label.view().empty()) {
    state_ = WeatherServiceState::unconfigured;
    next_action_ms_ = kNoDeadline;
    return;
  }

  expire_data(now_ms, wall_clock);
  const bool dependencies_available =
      network_available && wall_clock.validity == time::WallClockValidity::valid;
  if (!dependencies_available) {
    wait_for_dependencies();
    return;
  }
  if (!dependencies_available_) {
    dependencies_available_ = true;
    ++revision_;
  }
  if (request_pending_ &&
      provider_->poll(storage_->provider_scratch) == ProviderPollStatus::complete &&
      storage_->provider_scratch.generation == generation_) {
    request_pending_ = false;
    process_result(storage_->provider_scratch, now_ms, wall_clock);
    expire_data(now_ms, wall_clock);
  }
  if (request_pending_) {
    state_ = WeatherServiceState::fetching;
    return;
  }

  const auto current = current_freshness(now_ms);
  const auto forecast = forecast_freshness(now_ms);
  auto observed_state = state_;
  if (current == WeatherFreshness::stale || forecast == WeatherFreshness::stale) {
    observed_state = WeatherServiceState::stale;
  } else if (has_data_ && last_result_ == ProviderResultStatus::success) {
    observed_state = current == WeatherFreshness::fresh || forecast == WeatherFreshness::fresh
                         ? WeatherServiceState::ready
                         : WeatherServiceState::stale;
  } else if (last_result_ != ProviderResultStatus::none) {
    observed_state = WeatherServiceState::provider_failed;
  }
  if (state_ != observed_state) {
    state_ = observed_state;
    ++revision_;
  }
  if (now_ms < next_action_ms_) {
    return;
  }

  generation_ = generation_ == std::numeric_limits<std::uint32_t>::max() ? 1U : generation_ + 1U;
  const ForecastRequest request{
      .query = {.latitude_e6 = configuration_.latitude_e6,
                .longitude_e6 = configuration_.longitude_e6,
                .reference_utc_seconds = wall_clock.utc_unix_seconds},
      .api_key = configuration_.api_key,
      .provider = configuration_.provider,
      .generation = generation_,
  };
  if (!provider_->start(request)) {
    last_result_ = ProviderResultStatus::busy;
    last_detail_ = 0U;
    transport_error_ = {};
    last_http_status_ = 0U;
    retry_after_seconds_ = 0U;
    schedule_failure(now_ms);
    return;
  }
  if (profile_->minimum_attempt_interval_ms != 0U) {
    auto& not_before = provider_not_before_[static_cast<std::size_t>(configuration_.provider)];
    not_before = std::max(
        not_before, core::monotonic_deadline_after(now_ms, profile_->minimum_attempt_interval_ms));
  }
  request_pending_ = true;
  state_ = WeatherServiceState::fetching;
  next_action_ms_ = provider_not_before_[static_cast<std::size_t>(configuration_.provider)];
  ++revision_;
}

void WeatherService::wait_for_dependencies() noexcept {
  if (request_pending_) {
    provider_->cancel();
    request_pending_ = false;
  }
  if (state_ != WeatherServiceState::waiting_for_dependencies) {
    ++revision_;
  }
  state_ = WeatherServiceState::waiting_for_dependencies;
  dependencies_available_ = false;
}

core::MonotonicTimeMs WeatherService::effective_refresh_ms() const noexcept {
  const auto minimum = profile_ == nullptr ? 0U : profile_->minimum_refresh_ms;
  return profile_ != nullptr && profile_->fixed_refresh_interval
             ? minimum
             : std::max(refresh_interval_ms(configuration_.refresh_interval), minimum);
}

WeatherSnapshot WeatherService::snapshot(const core::MonotonicTimeMs now_ms) const noexcept {
  WeatherSnapshot result{};
  result.data = storage_->data;
  result.profile = profile_;
  result.provider_id = configuration_.provider;
  result.location_label = configuration_.location_label;
  result.time_zone = configuration_.time_zone;
  result.last_result = last_result_;
  result.state = state_;
  result.refresh_interval = configuration_.refresh_interval;
  result.revision = revision_;
  result.acquired_utc_seconds = acquired_utc_seconds_;
  result.captured_ms = now_ms;
  result.acquired_ms = acquired_ms_;
  result.next_action_ms =
      dependencies_available_ && !request_pending_ ? next_action_ms_ : kNoDeadline;
  result.latitude_e6 = configuration_.latitude_e6;
  result.longitude_e6 = configuration_.longitude_e6;
  result.last_detail = last_detail_;
  result.transport_error = transport_error_;
  result.retry_after_seconds = retry_after_seconds_;
  result.last_http_status = last_http_status_;
  result.consecutive_failures = consecutive_failures_;
  result.age_ms = has_data_ ? core::monotonic_elapsed(now_ms, acquired_ms_) : 0U;
  result.current_expiry_ms = current_expiry_ms_;
  result.forecast_expiry_ms = forecast_expiry_ms_;
  result.effective_refresh_ms = effective_refresh_ms();
  result.current_freshness = current_freshness(now_ms);
  result.forecast_freshness = forecast_freshness(now_ms);
  if (result.current_freshness == WeatherFreshness::expired) {
    result.data.current = {};
  }
  if (result.forecast_freshness == WeatherFreshness::expired) {
    result.data.forecast.fill({});
    result.data.forecast_count = 0U;
  }
  return result;
}

void WeatherService::clear_data() noexcept {
  storage_->data = {};
  acquired_ms_ = 0U;
  acquired_utc_seconds_ = 0;
  current_expiry_ms_ = 0U;
  forecast_expiry_ms_ = 0U;
  has_data_ = false;
}

WeatherFreshness WeatherService::current_freshness(
    const core::MonotonicTimeMs now_ms) const noexcept {
  return freshness(now_ms, {.acquired_ms = acquired_ms_,
                            .expiry_ms = current_expiry_ms_,
                            .fresh_ms = kCurrentFreshMs,
                            .present = storage_->data.current.fields != 0U});
}

WeatherFreshness WeatherService::forecast_freshness(
    const core::MonotonicTimeMs now_ms) const noexcept {
  return freshness(now_ms, {.acquired_ms = acquired_ms_,
                            .expiry_ms = forecast_expiry_ms_,
                            .fresh_ms = kForecastFreshMs,
                            .present = storage_->data.forecast_count != 0U});
}

void WeatherService::expire_data(const core::MonotonicTimeMs now_ms,
                                 const time::WallClockSnapshot& wall_clock) noexcept {
  if (!has_data_) {
    return;
  }
  auto& data = storage_->data;
  if (data.current.fields != 0U && now_ms > current_expiry_ms_) {
    data.current = {};
    ++revision_;
  }
  if (data.forecast_count == 0U) {
    return;
  }
  if (now_ms > forecast_expiry_ms_) {
    data.forecast.fill({});
    data.forecast_count = 0U;
    ++revision_;
    return;
  }

  // The monotonic projection keeps elapsed slots hidden across temporary wall-clock loss.
  const auto elapsed_seconds =
      static_cast<std::int64_t>(core::monotonic_elapsed(now_ms, acquired_ms_) / 1'000U);
  const auto projected_utc = acquired_utc_seconds_ + elapsed_seconds;
  const auto cutoff_utc = wall_clock.validity == time::WallClockValidity::valid
                              ? std::max(wall_clock.utc_unix_seconds, projected_utc)
                              : projected_utc;
  const auto retained = std::ranges::remove_if(
      std::span(data.forecast).first(data.forecast_count),
      [cutoff_utc](const ForecastWeather& record) {
        return std::max(record.utc_unix_seconds, record.period.end_utc_seconds) <= cutoff_utc;
      });
  if (!retained.empty()) {
    data.forecast_count -= static_cast<std::uint8_t>(retained.size());
    std::ranges::fill(retained, ForecastWeather{});
    ++revision_;
  }
}

void WeatherService::process_result(const ProviderResult& result,
                                    const core::MonotonicTimeMs now_ms,
                                    const time::WallClockSnapshot& wall_clock) noexcept {
  last_result_ = result.status;
  last_detail_ = result.detail;
  transport_error_ = result.transport_error;
  last_http_status_ = result.http_status;
  retry_after_seconds_ = result.retry_after_seconds;
  if (result.status != ProviderResultStatus::success || !has_usable_weather(result.data)) {
    if (result.status == ProviderResultStatus::success) {
      last_result_ = ProviderResultStatus::payload_invalid;
    }
    schedule_failure(now_ms);
    return;
  }
  storage_->data = result.data;
  acquired_ms_ = now_ms;
  acquired_utc_seconds_ = wall_clock.utc_unix_seconds;
  current_expiry_ms_ = result.data.current.fields != 0U
                           ? core::monotonic_deadline_after(
                                 now_ms, std::min(kCurrentExpiryMs, profile_->current_retention_ms))
                           : 0U;
  forecast_expiry_ms_ =
      result.data.forecast_count != 0U
          ? core::monotonic_deadline_after(
                now_ms, std::min(kForecastExpiryMs, profile_->forecast_retention_ms))
          : 0U;
  has_data_ = true;
  consecutive_failures_ = 0U;
  state_ = WeatherServiceState::ready;
  const auto provider_delay = static_cast<core::MonotonicTimeMs>(retry_after_seconds_) * 1'000U;
  auto& not_before = provider_not_before_[static_cast<std::size_t>(configuration_.provider)];
  not_before =
      std::max(not_before, core::monotonic_deadline_after(
                               now_ms, std::max(profile_->minimum_refresh_ms, provider_delay)));
  schedule_success();
  ++revision_;
}

void WeatherService::schedule_success() noexcept {
  const auto not_before = provider_not_before_[static_cast<std::size_t>(configuration_.provider)];
  next_action_ms_ =
      std::max(not_before, core::monotonic_deadline_after(acquired_ms_, effective_refresh_ms()));
}

void WeatherService::schedule_failure(const core::MonotonicTimeMs now_ms) noexcept {
  if (consecutive_failures_ != std::numeric_limits<std::uint8_t>::max()) {
    ++consecutive_failures_;
  }
  const core::MonotonicTimeMs provider_delay =
      static_cast<core::MonotonicTimeMs>(retry_after_seconds_) * 1'000U;
  const auto retry_floor = last_result_ == ProviderResultStatus::authentication_failed ||
                                   last_result_ == ProviderResultStatus::unsupported_profile ||
                                   last_http_status_ == 403U
                               ? retry_delay_ms(4U)
                               : retry_delay_ms(consecutive_failures_);
  auto& not_before = provider_not_before_[static_cast<std::size_t>(configuration_.provider)];
  not_before = std::max(
      not_before, core::monotonic_deadline_after(now_ms, std::max(retry_floor, provider_delay)));
  next_action_ms_ = not_before;
  state_ = current_freshness(now_ms) == WeatherFreshness::stale ||
                   forecast_freshness(now_ms) == WeatherFreshness::stale
               ? WeatherServiceState::stale
               : WeatherServiceState::provider_failed;
  ++revision_;
}

core::MonotonicTimeMs WeatherService::retry_delay_ms(const std::uint8_t failure_count) noexcept {
  switch (failure_count) {
    case 0U:
    case 1U:
      return core::MonotonicTimeMs{60U} * 1'000U;
    case 2U:
      return core::MonotonicTimeMs{5U} * 60U * 1'000U;
    case 3U:
      return core::MonotonicTimeMs{15U} * 60U * 1'000U;
    default:
      return core::MonotonicTimeMs{30U} * 60U * 1'000U;
  }
}

std::string_view to_string(const WeatherServiceState value) noexcept {
  switch (value) {
    case WeatherServiceState::disabled:
      return "disabled";
    case WeatherServiceState::unconfigured:
      return "unconfigured";
    case WeatherServiceState::waiting_for_dependencies:
      return "waiting_for_dependencies";
    case WeatherServiceState::fetching:
      return "fetching";
    case WeatherServiceState::ready:
      return "ready";
    case WeatherServiceState::stale:
      return "stale";
    case WeatherServiceState::provider_failed:
      return "provider_failed";
  }
  return "invalid";
}

std::string_view to_string(const WeatherFreshness value) noexcept {
  switch (value) {
    case WeatherFreshness::unavailable:
      return "unavailable";
    case WeatherFreshness::fresh:
      return "fresh";
    case WeatherFreshness::stale:
      return "stale";
    case WeatherFreshness::expired:
      return "expired";
  }
  return "invalid";
}

std::string_view to_string(const ProviderResultStatus value) noexcept {
  switch (value) {
    case ProviderResultStatus::none:
      return "none";
    case ProviderResultStatus::success:
      return "success";
    case ProviderResultStatus::busy:
      return "busy";
    case ProviderResultStatus::dns_failed:
      return "dns_failed";
    case ProviderResultStatus::connection_failed:
      return "connection_failed";
    case ProviderResultStatus::tls_failed:
      return "tls_failed";
    case ProviderResultStatus::timeout:
      return "timeout";
    case ProviderResultStatus::http_error:
      return "http_error";
    case ProviderResultStatus::authentication_failed:
      return "authentication_failed";
    case ProviderResultStatus::rate_limited:
      return "rate_limited";
    case ProviderResultStatus::quota_exhausted:
      return "quota_exhausted";
    case ProviderResultStatus::unsupported_profile:
      return "unsupported_profile";
    case ProviderResultStatus::location_unavailable:
      return "location_unavailable";
    case ProviderResultStatus::response_too_large:
      return "response_too_large";
    case ProviderResultStatus::payload_invalid:
      return "payload_invalid";
    case ProviderResultStatus::cancelled:
      return "cancelled";
    case ProviderResultStatus::internal_error:
      return "internal_error";
    case ProviderResultStatus::provider_error:
      return "provider_error";
  }
  return "invalid";
}

std::string_view to_string(const WeatherCondition value) noexcept {
  constexpr std::array<std::string_view, 20> names{
      "unknown",      "clear",   "partly_cloudy", "cloudy",  "overcast",
      "fog",          "drizzle", "rain",          "showers", "snow",
      "snow_showers", "sleet",   "freezing_rain", "hail",    "thunderstorm",
      "haze",         "dust",    "sandstorm",     "smoke",   "smog",
  };
  const auto index = static_cast<std::size_t>(value);
  return index < names.size() ? names[index] : names.front();
}

std::string_view to_string(const WeatherOrigin value) noexcept {
  constexpr std::array<std::string_view, 4> names{"unknown", "observation", "model", "mixed"};
  const auto index = static_cast<std::size_t>(value);
  return index < names.size() ? names[index] : names.front();
}

std::string_view to_string(const WeatherField value) noexcept {
  constexpr std::array<std::string_view, 13> names{
      "condition",
      "air_temperature_c",
      "apparent_temperature_c",
      "relative_humidity_percent",
      "dew_point_c",
      "precipitation_mm",
      "wind_speed_kmh",
      "wind_direction_degrees",
      "wind_gusts_kmh",
      "visibility_m",
      "any_probability_percent",
      "rain_probability_percent",
      "snow_probability_percent",
  };
  const auto index = static_cast<std::size_t>(value);
  return index < names.size() ? names[index] : "invalid";
}

}  // namespace enenra::weather
