#pragma once

/// @file
/// @brief Combine existing service diagnostics into one local connection reminder.

#include <limits>

#include "enenra/mqtt/mqtt_telemetry.h"
#include "enenra/network/network_runtime.h"
#include "enenra/weather/weather.h"

namespace enenra::station {

/// Sample after startup, on each network service pass and when live settings change.
/// Keep independent start times so retries and overlapping outages do not restart a delay.
class ConnectionReminder final {
 public:
  [[nodiscard]] bool update(core::MonotonicTimeMs now_ms,
                            const network::NetworkDiagnosticsSnapshot& link,
                            const mqtt::PublisherDiagnostics& broker,
                            const weather::WeatherSnapshot& forecast) noexcept {
    const bool online = link.station_configured && !link.candidate_active &&
                        link.runtime.station_state == network::NetworkStationState::connected;
    const bool broker_down = online && broker.enabled &&
                             (broker.state == mqtt::PublisherState::connecting ||
                              broker.state == mqtt::PublisherState::fault);
    // Sample all three before combining them. A short circuit would freeze the other clocks.
    const bool wifi =
        sustained(wifi_since_ms_, link.configured_station_offline(), now_ms, 120'000U);
    const bool broker_problem = sustained(mqtt_since_ms_, broker_down, now_ms, 300'000U);
    const bool weather_problem = weather_overdue(now_ms, online, forecast);
    return wifi || broker_problem || weather_problem;
  }

 private:
  static constexpr auto kInactive = std::numeric_limits<core::MonotonicTimeMs>::max();

  [[nodiscard]] bool weather_overdue(core::MonotonicTimeMs now_ms, bool online,
                                     const weather::WeatherSnapshot& snapshot) noexcept {
    const bool failed = online && snapshot.state != weather::WeatherServiceState::disabled &&
                        snapshot.state != weather::WeatherServiceState::waiting_for_dependencies &&
                        snapshot.consecutive_failures != 0U;
    const auto interval = snapshot.effective_refresh_ms;
    if (!failed || !snapshot.has_acquisition) {
      return sustained(weather_since_ms_, failed, now_ms, interval);
    }
    weather_since_ms_ = kInactive;
    const auto current = snapshot.current_freshness;
    const auto forecast = snapshot.forecast_freshness;
    return snapshot.age_ms >= 2U * interval || outdated(current) || outdated(forecast) ||
           (current == weather::WeatherFreshness::unavailable &&
            forecast == weather::WeatherFreshness::unavailable);
  }

  [[nodiscard]] static bool outdated(weather::WeatherFreshness freshness) noexcept {
    return freshness == weather::WeatherFreshness::stale ||
           freshness == weather::WeatherFreshness::expired;
  }

  [[nodiscard]] static bool sustained(core::MonotonicTimeMs& since, bool active,
                                      core::MonotonicTimeMs now_ms,
                                      core::MonotonicTimeMs delay_ms) noexcept {
    if (!active) {
      since = kInactive;
      return false;
    }
    if (since == kInactive || now_ms < since) {
      since = now_ms;
    }
    return core::monotonic_elapsed(now_ms, since) >= delay_ms;
  }

  core::MonotonicTimeMs wifi_since_ms_{kInactive};
  core::MonotonicTimeMs mqtt_since_ms_{kInactive};
  core::MonotonicTimeMs weather_since_ms_{kInactive};
};

}  // namespace enenra::station
