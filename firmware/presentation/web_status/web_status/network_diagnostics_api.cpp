#include "enenra/web/network_diagnostics_api.h"

#include <array>
#include <cstdio>
#include <limits>
#include <string_view>

#include "enenra/json/json.h"

namespace enenra::web {
namespace {

using JsonWriter = json::Writer;

[[nodiscard]] constexpr std::string_view station_state(
    const network::NetworkStationState state) noexcept {
  switch (state) {
    case network::NetworkStationState::disabled:
      return "disabled";
    case network::NetworkStationState::connecting:
      return "connecting";
    case network::NetworkStationState::connected:
      return "connected";
    case network::NetworkStationState::reconnect_wait:
      return "reconnect_wait";
    case network::NetworkStationState::fault:
      return "fault";
  }
  return "invalid";
}

[[nodiscard]] constexpr std::string_view captive_state(
    const network::CaptiveTransitionState state) noexcept {
  switch (state) {
    case network::CaptiveTransitionState::inactive:
      return "inactive";
    case network::CaptiveTransitionState::captive_available:
      return "captive_available";
    case network::CaptiveTransitionState::candidate_connecting:
      return "candidate_connecting";
    case network::CaptiveTransitionState::candidate_usable_ip:
      return "candidate_usable_ip";
    case network::CaptiveTransitionState::successful_handover:
      return "successful_handover";
    case network::CaptiveTransitionState::closed:
      return "closed";
  }
  return "invalid";
}

[[nodiscard]] constexpr std::string_view assignment(
    const network::IpAssignmentMode value) noexcept {
  switch (value) {
    case network::IpAssignmentMode::dhcp:
      return "dhcp";
    case network::IpAssignmentMode::static_ipv4:
      return "static_ipv4";
  }
  return "invalid";
}

[[nodiscard]] bool append_ipv4(JsonWriter& writer,
                               const network::OptionalIpv4Address& address) noexcept {
  if (!address.present) {
    return writer.append("null");
  }
  std::array<char, 16> encoded{};
  const int length = std::snprintf(encoded.data(), encoded.size(), "%u.%u.%u.%u",
                                   static_cast<unsigned>(address.value.octets[0]),
                                   static_cast<unsigned>(address.value.octets[1]),
                                   static_cast<unsigned>(address.value.octets[2]),
                                   static_cast<unsigned>(address.value.octets[3]));
  return length > 0 && static_cast<std::size_t>(length) < encoded.size() &&
         writer.quoted({encoded.data(), static_cast<std::size_t>(length)});
}

[[nodiscard]] bool append_next_action(JsonWriter& writer,
                                      const core::MonotonicTimeMs next_action_ms,
                                      const core::MonotonicTimeMs now_ms) noexcept {
  if (next_action_ms == std::numeric_limits<core::MonotonicTimeMs>::max()) {
    return writer.append("null");
  }
  const core::MonotonicTimeMs remaining_ms = next_action_ms > now_ms ? next_action_ms - now_ms : 0U;
  return writer.unsigned_value(remaining_ms);
}

}  // namespace

WebStatusApiStatus stream_network_diagnostics_json(
    const network::NetworkDiagnosticsSnapshot& snapshot, const core::MonotonicTimeMs now_ms,
    const JsonChunkSink sink) noexcept {
  JsonWriter writer{sink};
  const network::NetworkRuntimeSnapshot& runtime = snapshot.runtime;
  const bool has_next_action =
      runtime.next_action_ms != std::numeric_limits<core::MonotonicTimeMs>::max();
  bool encoded =
      writer.append("{\"station\":{\"configured\":") &&
      writer.append(snapshot.station_configured ? "true" : "false") &&
      writer.append(",\"state\":") && writer.quoted(station_state(runtime.station_state)) &&
      writer.append(",\"accepted_ssid\":") && writer.quoted(snapshot.accepted_ssid.view()) &&
      writer.append(",\"assignment\":") && writer.quoted(assignment(snapshot.assignment)) &&
      writer.append(",\"ipv4\":") && append_ipv4(writer, snapshot.station_ipv4) &&
      writer.append(",\"hostname\":") && writer.quoted(snapshot.device_names.hostname.view()) &&
      writer.append(",\"mdns_name\":") && writer.quoted(snapshot.device_names.mdns_name.view()) &&
      writer.append("},\"captive\":{\"active\":") &&
      writer.append(snapshot.captive_access_active ? "true" : "false") &&
      writer.append(",\"state\":") && writer.quoted(captive_state(runtime.captive_state)) &&
      writer.append(",\"clients\":") && writer.unsigned_value(runtime.captive_client_count) &&
      writer.append(",\"candidate_active\":") &&
      writer.append(snapshot.candidate_active ? "true" : "false") &&
      writer.append(",\"candidate_ready_to_commit\":") &&
      writer.append(runtime.candidate_ready_to_commit ? "true" : "false") &&
      writer.append("},\"recovery\":{\"last_failure\":{\"status\":") &&
      writer.quoted(network::to_string(runtime.last_failure)) && writer.append(",\"detail\":") &&
      writer.unsigned_value(runtime.last_platform_detail) &&
      writer.append("},\"reconnect_attempts\":") &&
      writer.unsigned_value(runtime.reconnect_attempt_count) &&
      writer.append(",\"next_action_ms\":");
  encoded = encoded && (has_next_action ? writer.unsigned_value(runtime.next_action_ms)
                                        : writer.append("null"));
  encoded = encoded && writer.append(",\"next_action_in_ms\":") &&
            append_next_action(writer, runtime.next_action_ms, now_ms) &&
            writer.append(",\"dropped_platform_events\":") &&
            writer.unsigned_value(runtime.dropped_platform_event_count) && writer.append("}}") &&
            writer.finish();
  return encoded ? WebStatusApiStatus::ok : WebStatusApiStatus::write_failed;
}

}  // namespace enenra::web
