#include "enenra/network/network_runtime.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <string_view>

namespace enenra::network {
namespace {

constexpr std::uint64_t kRandomDomainSize = std::uint64_t{1U} << 32U;
constexpr std::uint32_t kDecimalCodeCount = 100'000'000U;
constexpr std::uint64_t kRandomAcceptanceLimit =
    (kRandomDomainSize / kDecimalCodeCount) * kDecimalCodeCount;
constexpr std::size_t kMaximumEntropyAttempts = 8U;
constexpr std::string_view kCaptivePrefix = "Enenra-";
constexpr std::array<char, 16> kUppercaseHexDigits{'0', '1', '2', '3', '4', '5', '6', '7',
                                                   '8', '9', 'A', 'B', 'C', 'D', 'E', 'F'};

[[nodiscard]] CandidateFailure candidate_failure(const NetworkPlatformFailure failure) noexcept {
  switch (failure) {
    case NetworkPlatformFailure::association_rejected:
      return CandidateFailure::association_rejected;
    case NetworkPlatformFailure::authentication_rejected:
      return CandidateFailure::authentication_rejected;
    case NetworkPlatformFailure::ip_configuration_rejected:
      return CandidateFailure::ip_configuration_rejected;
    case NetworkPlatformFailure::platform_error:
      return CandidateFailure::platform_error;
    case NetworkPlatformFailure::disconnected:
    case NetworkPlatformFailure::none:
    case NetworkPlatformFailure::timed_out:
    case NetworkPlatformFailure::commit_failed:
      return CandidateFailure::station_disconnected;
  }
  return CandidateFailure::station_disconnected;
}

}  // namespace

CaptiveConfigurationStatus make_captive_access_configuration(
    const std::uint32_t mac_suffix, INetworkEntropy& entropy,
    CaptiveAccessConfiguration& output) noexcept {
  std::array<char, 13> ssid{};
  std::copy(kCaptivePrefix.begin(), kCaptivePrefix.end(), ssid.begin());
  const std::uint32_t suffix = mac_suffix & 0x00FF'FFFFU;
  for (std::size_t index = 0U; index < 6U; ++index) {
    const std::size_t shift = (5U - index) * 4U;
    ssid[kCaptivePrefix.size() + index] = kUppercaseHexDigits[(suffix >> shift) & 0x0FU];
  }

  std::uint32_t code{};
  bool code_available{};
  for (std::size_t attempt = 0U; attempt < kMaximumEntropyAttempts; ++attempt) {
    std::uint32_t random{};
    if (!entropy.random_u32(random)) {
      return CaptiveConfigurationStatus::entropy_unavailable;
    }
    if (static_cast<std::uint64_t>(random) < kRandomAcceptanceLimit) {
      code = random % kDecimalCodeCount;
      code_available = true;
      break;
    }
  }
  if (!code_available) {
    return CaptiveConfigurationStatus::entropy_unavailable;
  }

  std::array<char, kCaptivePassphraseLength> passphrase{};
  for (std::size_t position = passphrase.size(); position > 0U; --position) {
    passphrase[position - 1U] = static_cast<char>('0' + (code % 10U));
    code /= 10U;
  }
  CaptiveAccessConfiguration generated{};
  const bool assigned = generated.ssid.assign({ssid.data(), ssid.size()}) &&
                        generated.passphrase.assign({passphrase.data(), passphrase.size()});
  volatile char* bytes = passphrase.data();
  for (std::size_t index = 0U; index < passphrase.size(); ++index) {
    bytes[index] = 0;
  }
  if (!assigned) {
    return CaptiveConfigurationStatus::entropy_unavailable;
  }
  output = generated;
  generated.passphrase.clear_sensitive();
  return CaptiveConfigurationStatus::ok;
}

NetworkRuntimeResult NetworkRuntime::initialize(const StationNetworkConfiguration& accepted,
                                                const std::uint32_t mac_suffix) noexcept {
  if (initialized_) {
    return {.status = NetworkRuntimeStatus::invalid_state};
  }
  if (validate_station_network_configuration(accepted) != NetworkConfigurationStatus::ok) {
    return {.status = NetworkRuntimeStatus::invalid_configuration};
  }

  const DeviceNetworkNames names = make_device_network_names(mac_suffix);
  device_names_ = names;
  const NetworkRuntimeResult initialization = platform_result(platform_.initialize(names));
  if (!initialization.succeeded()) {
    snapshot_.station_state = NetworkStationState::fault;
    refresh_snapshot();
    return initialization;
  }

  accepted_ = accepted;
  initialized_ = true;
  mac_suffix_ = mac_suffix;
  if (!accepted_.credentials.configured()) {
    return activate_captive(0U);
  }

  const NetworkRuntimeResult station = start_profile(accepted_, false);
  snapshot_.station_state = NetworkStationState::connecting;
  if (!station.succeeded()) {
    retry_profile_start_ = true;
    schedule_reconnect(0U, station.failure, station.detail);
  }
  refresh_snapshot();
  return {};
}

NetworkRuntimeResult NetworkRuntime::activate_captive(const core::MonotonicTimeMs now_ms) noexcept {
  if (!initialized_ || captive_transition_.captive_required() ||
      captive_transition_.candidate_active()) {
    return {.status = NetworkRuntimeStatus::invalid_state};
  }
  CaptiveAccessConfiguration generated{};
  if (make_captive_access_configuration(mac_suffix_, entropy_, generated) !=
      CaptiveConfigurationStatus::ok) {
    return {.status = NetworkRuntimeStatus::entropy_unavailable};
  }
  const bool resume_station = accepted_.credentials.configured();
  if (resume_station) {
    // Configure the protected AP before a running radio can advertise it.
    const auto stopped = platform_result(platform_.stop_station());
    if (!stopped.succeeded()) {
      generated.passphrase.clear_sensitive();
      return stopped;
    }
  }
  const NetworkRuntimeResult result = platform_result(platform_.start_captive(generated));
  if (result.succeeded()) {
    captive_configuration_ = generated;
    captive_configuration_present_ = true;
    captive_transition_.activate();
    snapshot_.last_failure = NetworkPlatformFailure::none;
    snapshot_.last_platform_detail = 0U;
  }
  generated.passphrase.clear_sensitive();
  if (resume_station) {
    reconnect_deadline_ms_ = kNoDeadline;
    retry_profile_start_ = false;
    snapshot_.reconnect_attempt_count = 0U;
    static_cast<void>(start_accepted_station(now_ms));
  }
  refresh_snapshot();
  return result;
}

NetworkRuntimeResult NetworkRuntime::confirmed_stop_captive() noexcept {
  const CaptiveTransitionState state = captive_transition_.state();
  if (!initialized_ || !captive_transition_.captive_required() ||
      state == CaptiveTransitionState::candidate_connecting ||
      state == CaptiveTransitionState::candidate_usable_ip) {
    return {.status = NetworkRuntimeStatus::invalid_state};
  }
  const NetworkRuntimeResult result = platform_result(platform_.stop_captive());
  if (result.succeeded()) {
    captive_transition_.confirmed_stop();
    captive_configuration_.passphrase.clear_sensitive();
    captive_configuration_ = {};
    captive_configuration_present_ = false;
    snapshot_.captive_client_count = 0U;
  }
  refresh_snapshot();
  return result;
}

NetworkRuntimeResult NetworkRuntime::begin_candidate(const StationNetworkConfiguration& candidate,
                                                     const core::MonotonicTimeMs now_ms) noexcept {
  if (!initialized_ || !candidate.credentials.configured()) {
    return {.status = NetworkRuntimeStatus::invalid_state};
  }
  if (validate_station_network_configuration(candidate) != NetworkConfigurationStatus::ok) {
    return {.status = NetworkRuntimeStatus::invalid_configuration};
  }
  const CandidateStartStatus start = captive_transition_.begin_candidate(candidate.profile, now_ms);
  if (start != CandidateStartStatus::started) {
    return {.status = start == CandidateStartStatus::invalid_profile
                          ? NetworkRuntimeStatus::invalid_configuration
                          : NetworkRuntimeStatus::invalid_state};
  }

  ++station_attempt_;
  reconnect_deadline_ms_ = kNoDeadline;
  retry_profile_start_ = false;
  snapshot_.reconnect_attempt_count = 0U;
  const NetworkRuntimeResult result =
      start_profile(candidate, captive_transition_.captive_required());
  station_ipv4_ = {};
  if (!result.succeeded()) {
    static_cast<void>(captive_transition_.platform_rejected(CandidateFailure::platform_error));
    const bool restored = start_accepted_station(now_ms);
    refresh_snapshot();
    if (!restored) {
      return {.status = NetworkRuntimeStatus::platform_error,
              .failure = NetworkPlatformFailure::platform_error,
              .detail = snapshot_.last_platform_detail};
    }
    return result;
  }
  candidate_ = candidate;
  candidate_present_ = true;
  snapshot_.station_state = NetworkStationState::connecting;
  snapshot_.last_failure = NetworkPlatformFailure::none;
  snapshot_.last_platform_detail = 0U;
  refresh_snapshot();
  return result;
}

NetworkRuntimeResult NetworkRuntime::complete_candidate(
    const bool commit_succeeded, const core::MonotonicTimeMs now_ms) noexcept {
  if (!candidate_present_ ||
      captive_transition_.state() != CaptiveTransitionState::candidate_usable_ip) {
    return {.status = NetworkRuntimeStatus::invalid_state};
  }
  if (commit_succeeded) {
    accepted_ = candidate_;
    clear_candidate();
    static_cast<void>(captive_transition_.candidate_committed(now_ms));
    snapshot_.station_state = NetworkStationState::connected;
    snapshot_.reconnect_attempt_count = 0U;
    reconnect_deadline_ms_ = kNoDeadline;
    refresh_snapshot();
    return {};
  }

  static_cast<void>(captive_transition_.candidate_commit_failed());
  clear_candidate();
  snapshot_.last_failure = NetworkPlatformFailure::commit_failed;
  if (!start_accepted_station(now_ms)) {
    refresh_snapshot();
    return {.status = NetworkRuntimeStatus::platform_error,
            .failure = NetworkPlatformFailure::platform_error,
            .detail = snapshot_.last_platform_detail};
  }
  refresh_snapshot();
  return {};
}

void NetworkRuntime::service(const core::MonotonicTimeMs now_ms) noexcept {
  if (!initialized_) {
    return;
  }
  for (std::size_t count = 0U; count < kMaximumPlatformEventsPerService; ++count) {
    NetworkPlatformEvent event{};
    if (!platform_.poll_event(event)) {
      break;
    }
    process_event(event, now_ms);
  }

  const CaptiveTransitionState previous_captive_state = captive_transition_.state();
  if (captive_transition_.service(now_ms)) {
    if (previous_captive_state == CaptiveTransitionState::candidate_connecting) {
      clear_candidate();
      snapshot_.last_failure = NetworkPlatformFailure::timed_out;
      static_cast<void>(start_accepted_station(now_ms));
    } else if (previous_captive_state == CaptiveTransitionState::successful_handover) {
      const NetworkRuntimeResult result = platform_result(platform_.stop_captive());
      if (result.succeeded()) {
        captive_configuration_.passphrase.clear_sensitive();
        captive_configuration_ = {};
        captive_configuration_present_ = false;
        snapshot_.captive_client_count = 0U;
      } else {
        // The policy deadline expired, but the platform did not confirm that the AP stopped.
        // Keep the externally reported state aligned with the radio and require an explicit retry.
        captive_transition_.activate();
      }
    }
  }

  if (station_start_pending_) {
    resume_station_start(now_ms);
  }
  if (reconnect_deadline_ms_ != kNoDeadline && now_ms >= reconnect_deadline_ms_ &&
      accepted_.credentials.configured()) {
    reconnect_deadline_ms_ = kNoDeadline;
    const NetworkRuntimeResult result =
        retry_profile_start_ ? start_profile(accepted_, captive_transition_.captive_required())
                             : platform_result(platform_.connect_station());
    if (snapshot_.reconnect_attempt_count != std::numeric_limits<std::uint32_t>::max()) {
      ++snapshot_.reconnect_attempt_count;
    }
    if (result.succeeded()) {
      retry_profile_start_ = false;
      snapshot_.station_state = NetworkStationState::connecting;
    } else {
      snapshot_.station_state = NetworkStationState::reconnect_wait;
      reconnect_deadline_ms_ = core::monotonic_deadline_after(
          now_ms, reconnect_delay_ms(snapshot_.reconnect_attempt_count));
    }
  }
  refresh_snapshot();
}

const CaptiveAccessConfiguration* NetworkRuntime::captive_configuration() const noexcept {
  return captive_configuration_present_ ? &captive_configuration_ : nullptr;
}

const StationNetworkConfiguration* NetworkRuntime::candidate_configuration() const noexcept {
  return candidate_present_ &&
                 captive_transition_.state() == CaptiveTransitionState::candidate_usable_ip
             ? &candidate_
             : nullptr;
}

NetworkDiagnosticsSnapshot NetworkRuntime::diagnostics() const noexcept {
  return {
      .runtime = snapshot_,
      .device_names = device_names_,
      .accepted_ssid = accepted_.credentials.ssid,
      .station_ipv4 = station_ipv4_,
      .assignment = accepted_.profile.assignment,
      .station_configured = accepted_.credentials.configured(),
      .captive_access_active =
          captive_configuration_present_ && captive_transition_.captive_required(),
      .candidate_active = captive_transition_.candidate_active(),
  };
}

NetworkRuntimeResult NetworkRuntime::platform_result(const NetworkPlatformResult result) noexcept {
  if (result.succeeded()) {
    return {};
  }
  snapshot_.last_failure = NetworkPlatformFailure::platform_error;
  snapshot_.last_platform_detail = result.detail;
  return {.status = NetworkRuntimeStatus::platform_error,
          .failure = NetworkPlatformFailure::platform_error,
          .detail = result.detail};
}

NetworkRuntimeResult NetworkRuntime::start_profile(const StationNetworkConfiguration& profile,
                                                   const bool keep_captive) noexcept {
  const auto result = platform_.start_station(profile, keep_captive, station_attempt_);
  station_start_pending_ = result.status == NetworkPlatformStatus::waiting_for_station_stop;
  return station_start_pending_ ? NetworkRuntimeResult{} : platform_result(result);
}

void NetworkRuntime::resume_station_start(const core::MonotonicTimeMs now_ms) noexcept {
  const auto result = start_profile(candidate_present_ ? candidate_ : accepted_,
                                    captive_transition_.captive_required());
  if (!result.succeeded()) {
    if (candidate_present_) {
      fail_candidate(now_ms, CandidateFailure::platform_error, result.failure, result.detail);
    } else {
      retry_profile_start_ = true;
      schedule_reconnect(now_ms, result.failure, result.detail);
    }
  }
}

bool NetworkRuntime::start_accepted_station(const core::MonotonicTimeMs now_ms) noexcept {
  ++station_attempt_;
  station_start_pending_ = false;
  station_ipv4_ = {};
  if (!accepted_.credentials.configured()) {
    const NetworkRuntimeResult result = platform_result(platform_.stop_station());
    snapshot_.station_state =
        result.succeeded() ? NetworkStationState::disabled : NetworkStationState::fault;
    return result.succeeded();
  }
  const NetworkRuntimeResult result =
      start_profile(accepted_, captive_transition_.captive_required());
  if (result.succeeded()) {
    snapshot_.station_state = NetworkStationState::connecting;
  } else {
    retry_profile_start_ = true;
    schedule_reconnect(now_ms, result.failure, result.detail);
  }
  return result.succeeded();
}

void NetworkRuntime::process_event(const NetworkPlatformEvent& event,
                                   const core::MonotonicTimeMs now_ms) noexcept {
  const bool candidate_active = captive_transition_.candidate_active();
  const bool station_event = event.id != NetworkPlatformEventId::captive_client_joined &&
                             event.id != NetworkPlatformEventId::captive_client_left;
  if (station_event && (event.station_attempt != station_attempt_ || station_start_pending_)) {
    return;
  }
  if (station_event &&
      captive_transition_.state() == CaptiveTransitionState::candidate_connecting &&
      event.observed_ms >= captive_transition_.next_action_ms()) {
    return;
  }
  switch (event.id) {
    case NetworkPlatformEventId::station_usable_ip:
      snapshot_.station_state = NetworkStationState::connected;
      station_ipv4_ = event.station_ipv4;
      snapshot_.last_failure = NetworkPlatformFailure::none;
      snapshot_.last_platform_detail = 0U;
      reconnect_deadline_ms_ = kNoDeadline;
      if (candidate_active) {
        static_cast<void>(captive_transition_.candidate_has_usable_ip(event.observed_ms));
      } else {
        snapshot_.reconnect_attempt_count = 0U;
      }
      break;
    case NetworkPlatformEventId::station_disconnected:
      station_ipv4_ = {};
      if (candidate_active) {
        fail_candidate(now_ms, candidate_failure(event.failure), event.failure, event.detail);
      } else if (accepted_.credentials.configured()) {
        schedule_reconnect(now_ms, event.failure, event.detail);
      } else {
        snapshot_.station_state = NetworkStationState::disabled;
      }
      break;
    case NetworkPlatformEventId::station_ip_lost:
      station_ipv4_ = {};
      if (candidate_active) {
        fail_candidate(now_ms, CandidateFailure::ip_configuration_rejected,
                       NetworkPlatformFailure::ip_configuration_rejected, event.detail);
      } else if (accepted_.credentials.configured()) {
        schedule_reconnect(now_ms, NetworkPlatformFailure::ip_configuration_rejected, event.detail);
      }
      break;
    case NetworkPlatformEventId::captive_client_joined:
      if (captive_configuration_present_ &&
          snapshot_.captive_client_count < kMaximumCaptiveClientCount) {
        ++snapshot_.captive_client_count;
      }
      break;
    case NetworkPlatformEventId::captive_client_left:
      if (snapshot_.captive_client_count > 0U) {
        --snapshot_.captive_client_count;
      }
      break;
    case NetworkPlatformEventId::platform_error:
      snapshot_.last_failure = NetworkPlatformFailure::platform_error;
      snapshot_.last_platform_detail = event.detail;
      if (candidate_active) {
        fail_candidate(now_ms, CandidateFailure::platform_error,
                       NetworkPlatformFailure::platform_error, event.detail);
      }
      break;
  }
}

void NetworkRuntime::clear_candidate() noexcept {
  candidate_.credentials.passphrase.clear_sensitive();
  candidate_ = {};
  candidate_present_ = false;
}

void NetworkRuntime::fail_candidate(const core::MonotonicTimeMs now_ms,
                                    const CandidateFailure failure,
                                    const NetworkPlatformFailure platform_failure,
                                    const std::uint32_t detail) noexcept {
  static_cast<void>(captive_transition_.platform_rejected(failure));
  clear_candidate();
  snapshot_.last_failure = platform_failure;
  snapshot_.last_platform_detail = detail;
  static_cast<void>(start_accepted_station(now_ms));
}

void NetworkRuntime::schedule_reconnect(const core::MonotonicTimeMs now_ms,
                                        const NetworkPlatformFailure failure,
                                        const std::uint32_t detail) noexcept {
  station_ipv4_ = {};
  snapshot_.last_failure = failure;
  snapshot_.last_platform_detail = detail;
  snapshot_.station_state = NetworkStationState::reconnect_wait;
  reconnect_deadline_ms_ =
      core::monotonic_deadline_after(now_ms, reconnect_delay_ms(snapshot_.reconnect_attempt_count));
}

void NetworkRuntime::refresh_snapshot() noexcept {
  snapshot_.captive_state = captive_transition_.state();
  snapshot_.candidate_ready_to_commit =
      candidate_present_ &&
      captive_transition_.state() == CaptiveTransitionState::candidate_usable_ip;
  snapshot_.next_action_ms = std::min(reconnect_deadline_ms_, captive_transition_.next_action_ms());
  const NetworkPlatformDiagnostics diagnostics = platform_.diagnostics();
  snapshot_.dropped_platform_event_count = diagnostics.dropped_event_count;
  snapshot_.sntp_event_revision = diagnostics.sntp_event_revision;
  snapshot_.sntp_source = diagnostics.sntp_source;
  snapshot_.sntp_state = diagnostics.sntp_state;
  snapshot_.last_sntp_success_unix_seconds = diagnostics.last_sntp_success_unix_seconds;
  snapshot_.last_sntp_failure_detail = diagnostics.last_sntp_failure_detail;

  bootstrap_presentation_ = {};
  if (captive_configuration_present_ && captive_transition_.captive_required()) {
    bootstrap_presentation_.access = &captive_configuration_;
    bootstrap_presentation_.state = captive_transition_.state();
    bootstrap_presentation_.last_failure = snapshot_.last_failure;
  }
}

std::string_view to_string(const NetworkRuntimeStatus status) noexcept {
  switch (status) {
    case NetworkRuntimeStatus::ok:
      return "ok";
    case NetworkRuntimeStatus::invalid_configuration:
      return "invalid_configuration";
    case NetworkRuntimeStatus::invalid_state:
      return "invalid_state";
    case NetworkRuntimeStatus::entropy_unavailable:
      return "entropy_unavailable";
    case NetworkRuntimeStatus::platform_error:
      return "platform_error";
  }
  return "unknown";
}

std::string_view to_string(const NetworkPlatformFailure failure) noexcept {
  switch (failure) {
    case NetworkPlatformFailure::none:
      return "none";
    case NetworkPlatformFailure::association_rejected:
      return "association_rejected";
    case NetworkPlatformFailure::authentication_rejected:
      return "authentication_rejected";
    case NetworkPlatformFailure::ip_configuration_rejected:
      return "ip_configuration_rejected";
    case NetworkPlatformFailure::disconnected:
      return "disconnected";
    case NetworkPlatformFailure::platform_error:
      return "platform_error";
    case NetworkPlatformFailure::timed_out:
      return "timed_out";
    case NetworkPlatformFailure::commit_failed:
      return "commit_failed";
  }
  return "unknown";
}

}  // namespace enenra::network
