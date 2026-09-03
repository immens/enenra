#include "enenra/weather/weather.h"

#include <algorithm>
#include <limits>

namespace enenra::weather {
namespace {

constexpr core::MonotonicTimeMs kNoDeadline = std::numeric_limits<core::MonotonicTimeMs>::max();

struct FreshnessBounds {
  core::MonotonicTimeMs fresh_ms{};
  core::MonotonicTimeMs expiry_ms{};
};

constexpr FreshnessBounds kCurrentBounds{.fresh_ms = kCurrentFreshMs,
                                         .expiry_ms = kCurrentExpiryMs};
constexpr FreshnessBounds kForecastBounds{.fresh_ms = kForecastFreshMs,
                                          .expiry_ms = kForecastExpiryMs};

[[nodiscard]] WeatherFreshness freshness(const bool present, const core::MonotonicTimeMs age_ms,
                                         const FreshnessBounds bounds) noexcept {
  if (!present) {
    return WeatherFreshness::unavailable;
  }
  if (age_ms <= bounds.fresh_ms) {
    return WeatherFreshness::fresh;
  }
  return age_ms <= bounds.expiry_ms ? WeatherFreshness::stale : WeatherFreshness::expired;
}

}  // namespace

bool WeatherService::apply_configuration(const WeatherConfiguration& configuration,
                                         const core::MonotonicTimeMs now_ms) noexcept {
  if (configuration.enabled && configuration.location_label.view().empty()) {
    return false;
  }
  if (configuration == configuration_) {
    return true;
  }
  if (request_pending_) {
    provider_->cancel();
    request_pending_ = false;
  }
  configuration_ = configuration;
  clear_data();
  ++revision_;
  consecutive_failures_ = 0U;
  last_result_ = ProviderResultStatus::none;
  dependencies_were_available_ = false;
  if (!configuration_.enabled) {
    state_ = WeatherServiceState::disabled;
    next_action_ms_ = kNoDeadline;
  } else {
    state_ = WeatherServiceState::waiting_for_dependencies;
    next_action_ms_ = now_ms;
  }
  return true;
}

void WeatherService::service(const core::MonotonicTimeMs now_ms, const bool network_available,
                             const time::WallClockSnapshot& wall_clock) noexcept {
  if (request_pending_) {
    storage_->provider_scratch = {};
    const ProviderPollStatus polled = provider_->poll(storage_->provider_scratch);
    if (polled == ProviderPollStatus::complete) {
      request_pending_ = false;
      process_result(storage_->provider_scratch, now_ms, wall_clock);
    }
  }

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

  const bool dependencies_available =
      network_available && wall_clock.validity == time::WallClockValidity::valid;
  if (!dependencies_available) {
    if (request_pending_) {
      provider_->cancel();
      request_pending_ = false;
    }
    state_ = WeatherServiceState::waiting_for_dependencies;
    dependencies_were_available_ = false;
    next_action_ms_ = kNoDeadline;
    return;
  }
  if (!dependencies_were_available_) {
    dependencies_were_available_ = true;
    next_action_ms_ = now_ms;
  }
  if (request_pending_) {
    state_ = WeatherServiceState::fetching;
    return;
  }

  const core::MonotonicTimeMs age_ms =
      has_data_ ? core::monotonic_elapsed(now_ms, acquired_ms_) : 0U;
  const WeatherFreshness current_freshness =
      freshness(has_data_ && storage_->data.current_present, age_ms, kCurrentBounds);
  const WeatherFreshness forecast_freshness =
      freshness(has_data_ && storage_->data.hourly_count != 0U, age_ms, kForecastBounds);
  if (current_freshness == WeatherFreshness::stale ||
      forecast_freshness == WeatherFreshness::stale) {
    state_ = WeatherServiceState::stale;
  } else if (has_data_ && last_result_ == ProviderResultStatus::success) {
    state_ = WeatherServiceState::ready;
  }
  if (now_ms < next_action_ms_) {
    return;
  }

  ForecastRequest request{};
  request.latitude_e6 = configuration_.latitude_e6;
  request.longitude_e6 = configuration_.longitude_e6;
  request.reference_utc_seconds = wall_clock.utc_unix_seconds;
  if (!provider_->start(request)) {
    schedule_failure({.status = ProviderResultStatus::busy}, now_ms);
    return;
  }
  request_pending_ = true;
  state_ = WeatherServiceState::fetching;
  next_action_ms_ = kNoDeadline;
  ++revision_;
}

WeatherSnapshot WeatherService::snapshot(const core::MonotonicTimeMs now_ms) const noexcept {
  WeatherSnapshot result{};
  result.data = storage_->data;
  result.location_label = configuration_.location_label;
  result.time_zone = configuration_.time_zone;
  result.last_result = last_result_;
  result.state = state_;
  result.refresh_interval = configuration_.refresh_interval;
  result.revision = revision_;
  result.acquired_utc_seconds = acquired_utc_seconds_;
  result.captured_ms = now_ms;
  result.acquired_ms = acquired_ms_;
  result.next_action_ms = next_action_ms_;
  result.latitude_e6 = configuration_.latitude_e6;
  result.longitude_e6 = configuration_.longitude_e6;
  result.last_detail = last_detail_;
  result.retry_after_seconds = retry_after_seconds_;
  result.last_http_status = last_http_status_;
  result.consecutive_failures = consecutive_failures_;
  result.age_ms = has_data_ ? core::monotonic_elapsed(now_ms, acquired_ms_) : 0U;
  result.current_freshness =
      freshness(has_data_ && storage_->data.current_present, result.age_ms, kCurrentBounds);
  result.forecast_freshness =
      freshness(has_data_ && storage_->data.hourly_count != 0U, result.age_ms, kForecastBounds);
  return result;
}

void WeatherService::clear_data() noexcept {
  storage_->data = {};
  acquired_ms_ = 0U;
  acquired_utc_seconds_ = 0;
  has_data_ = false;
}

void WeatherService::process_result(const ProviderResult& result,
                                    const core::MonotonicTimeMs now_ms,
                                    const time::WallClockSnapshot& wall_clock) noexcept {
  last_result_ = result.status;
  last_detail_ = result.detail;
  last_http_status_ = result.http_status;
  retry_after_seconds_ = result.retry_after_seconds;
  if (result.status != ProviderResultStatus::success || !result.data.current_present ||
      result.data.hourly_count == 0U || result.data.hourly_count > kForecastHourCount) {
    schedule_failure(result, now_ms);
    return;
  }
  storage_->data = result.data;
  acquired_ms_ = now_ms;
  acquired_utc_seconds_ = wall_clock.utc_unix_seconds;
  has_data_ = true;
  consecutive_failures_ = 0U;
  state_ = WeatherServiceState::ready;
  next_action_ms_ =
      core::monotonic_deadline_after(now_ms, refresh_interval_ms(configuration_.refresh_interval));
  ++revision_;
}

void WeatherService::schedule_failure(const ProviderResult& result,
                                      const core::MonotonicTimeMs now_ms) noexcept {
  last_result_ = result.status;
  last_detail_ = result.detail;
  last_http_status_ = result.http_status;
  retry_after_seconds_ = result.retry_after_seconds;
  if (consecutive_failures_ != std::numeric_limits<std::uint8_t>::max()) {
    ++consecutive_failures_;
  }
  const core::MonotonicTimeMs provider_delay =
      static_cast<core::MonotonicTimeMs>(retry_after_seconds_) * 1'000U;
  const core::MonotonicTimeMs delay =
      std::max(retry_delay_ms(consecutive_failures_), provider_delay);
  next_action_ms_ = core::monotonic_deadline_after(now_ms, delay);
  const core::MonotonicTimeMs age_ms =
      has_data_ ? core::monotonic_elapsed(now_ms, acquired_ms_) : 0U;
  const WeatherFreshness current_freshness =
      freshness(has_data_ && storage_->data.current_present, age_ms, kCurrentBounds);
  const WeatherFreshness forecast_freshness =
      freshness(has_data_ && storage_->data.hourly_count != 0U, age_ms, kForecastBounds);
  state_ =
      current_freshness == WeatherFreshness::stale || forecast_freshness == WeatherFreshness::stale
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
    case ProviderResultStatus::rate_limited:
      return "rate_limited";
    case ProviderResultStatus::response_too_large:
      return "response_too_large";
    case ProviderResultStatus::payload_invalid:
      return "payload_invalid";
    case ProviderResultStatus::cancelled:
      return "cancelled";
    case ProviderResultStatus::internal_error:
      return "internal_error";
  }
  return "invalid";
}

}  // namespace enenra::weather
