#pragma once

/// @file
/// @brief Allocation-free Wi-Fi runtime orchestration and platform seam.

#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <string_view>

#include "enenra/core/bounded_text.h"
#include "enenra/core/metric.h"
#include "enenra/network/network_configuration.h"
#include "enenra/network/network_transition.h"

namespace enenra::network {

inline constexpr std::size_t kCaptivePassphraseLength = 8U;
inline constexpr std::size_t kMaximumPlatformEventsPerService = 8U;
inline constexpr std::uint8_t kMaximumCaptiveClientCount = 2U;

using CaptiveSsid = BoundedNetworkText<13>;
using CaptivePassphrase = core::BoundedText<kCaptivePassphraseLength>;

struct CaptiveAccessConfiguration {
  CaptiveSsid ssid{};
  CaptivePassphrase passphrase{};
  std::uint8_t maximum_clients{kMaximumCaptiveClientCount};
};

enum class NetworkPlatformStatus : std::uint8_t {
  ok,
  waiting_for_station_stop,
  not_initialized,
  invalid_configuration,
  initialization_failed,
  command_failed,
};

struct NetworkPlatformResult {
  NetworkPlatformStatus status{NetworkPlatformStatus::ok};
  std::uint32_t detail{};

  [[nodiscard]] bool succeeded() const noexcept { return status == NetworkPlatformStatus::ok; }
};

enum class NetworkPlatformFailure : std::uint8_t {
  none,
  association_rejected,
  authentication_rejected,
  ip_configuration_rejected,
  disconnected,
  platform_error,
  timed_out,
  commit_failed,
};

enum class NetworkPlatformEventId : std::uint8_t {
  station_usable_ip,
  station_disconnected,
  station_ip_lost,
  captive_client_joined,
  captive_client_left,
  platform_error,
};

struct NetworkPlatformEvent {
  NetworkPlatformEventId id{NetworkPlatformEventId::platform_error};
  NetworkPlatformFailure failure{NetworkPlatformFailure::none};
  OptionalIpv4Address station_ipv4{};
  std::uint32_t detail{};
  std::uint32_t station_attempt{};
  core::MonotonicTimeMs observed_ms{};
};

/// Validate the decoded lwIP era before a station-task UTC write. Account for time spent
/// waiting in the TCP/IP handoff. The writer accepts Unix seconds and fractional microseconds.
template <typename WriteClock>
[[nodiscard]] bool apply_sntp_candidate(std::int64_t seconds, std::int64_t fraction_us,
                                        std::int64_t elapsed_us, WriteClock write_clock) noexcept {
  // ESP-IDF 6.1.1 uses signed 32-bit seconds relative to the 2036 NTP rollover.
  constexpr std::int64_t kLastSecond = 2'085'978'496LL + 2'147'483'647LL;
  constexpr std::int64_t kUs = 1'000'000;
  if (seconds < 946'684'800 || seconds > kLastSecond || fraction_us < 0 || fraction_us >= kUs ||
      elapsed_us < 0) {
    return false;
  }
  fraction_us += elapsed_us % kUs;
  seconds += (elapsed_us / kUs) + (fraction_us / kUs);
  return seconds <= kLastSecond && write_clock(seconds, fraction_us % kUs);
}

enum class SntpSynchronizationState : std::uint8_t {
  inactive,
  synchronizing,
  synchronized,
  failed,
};

struct NetworkPlatformDiagnostics {
  std::uint32_t dropped_event_count{};
  std::uint32_t sntp_event_revision{};
  SntpSourceTier sntp_source{SntpSourceTier::firmware_default};
  SntpSynchronizationState sntp_state{SntpSynchronizationState::inactive};
  std::int64_t last_sntp_success_unix_seconds{};
  std::uint32_t last_sntp_failure_detail{};
};

/// Narrow non-owning seam implemented by the target Wi-Fi/IP adapter and host fakes.
class INetworkPlatform {
 public:
  virtual ~INetworkPlatform() = default;

  [[nodiscard]] virtual NetworkPlatformResult initialize(
      const DeviceNetworkNames& names) noexcept = 0;
  [[nodiscard]] virtual NetworkPlatformResult start_captive(
      const CaptiveAccessConfiguration& configuration) noexcept = 0;
  [[nodiscard]] virtual NetworkPlatformResult stop_captive() noexcept = 0;
  /// May return waiting_for_station_stop. Retry on the station task with the same attempt.
  /// Station events carry the originating attempt and the monotonic time observed by the adapter.
  [[nodiscard]] virtual NetworkPlatformResult start_station(
      const StationNetworkConfiguration& configuration, bool keep_captive,
      std::uint32_t station_attempt) noexcept = 0;
  [[nodiscard]] virtual NetworkPlatformResult stop_station() noexcept = 0;
  [[nodiscard]] virtual NetworkPlatformResult connect_station() noexcept = 0;
  [[nodiscard]] virtual bool poll_event(NetworkPlatformEvent& event) noexcept = 0;
  [[nodiscard]] virtual NetworkPlatformDiagnostics diagnostics() const noexcept = 0;
};

/// Cryptographic entropy seam used only to create one volatile captive passphrase.
class INetworkEntropy {
 public:
  virtual ~INetworkEntropy() = default;
  [[nodiscard]] virtual bool random_u32(std::uint32_t& value) noexcept = 0;
};

enum class CaptiveConfigurationStatus : std::uint8_t {
  ok,
  entropy_unavailable,
};

/// Derives the public AP name and an unbiased eight-decimal-digit volatile passphrase.
[[nodiscard]] CaptiveConfigurationStatus make_captive_access_configuration(
    std::uint32_t mac_suffix, INetworkEntropy& entropy,
    CaptiveAccessConfiguration& output) noexcept;

enum class NetworkStationState : std::uint8_t {
  disabled,
  connecting,
  connected,
  reconnect_wait,
  fault,
};

/// Start once per profile. Reconnecting rearms the diagnostic window but leaves
/// the SDK's outstanding DNS lookup, retry and periodic synchronization intact.
class SntpFirstReply final {
 public:
  enum class Action : std::uint8_t { none, start, timeout };

  [[nodiscard]] Action service(NetworkStationState link, SntpSynchronizationState sync,
                               core::MonotonicTimeMs now_ms) noexcept {
    if (link != NetworkStationState::connected || sync != SntpSynchronizationState::synchronizing) {
      deadline_ms_ = 0U;
      return Action::none;
    }
    if (deadline_ms_ == 0U) {
      deadline_ms_ = core::monotonic_deadline_after(now_ms, 60'000U);
      if (!started_) {
        started_ = true;
        return Action::start;
      }
      return Action::none;
    }
    return now_ms >= deadline_ms_ ? Action::timeout : Action::none;
  }

 private:
  core::MonotonicTimeMs deadline_ms_{};
  bool started_{};
};

enum class NetworkRuntimeStatus : std::uint8_t {
  ok,
  invalid_configuration,
  invalid_state,
  entropy_unavailable,
  platform_error,
};

struct NetworkRuntimeResult {
  NetworkRuntimeStatus status{NetworkRuntimeStatus::ok};
  NetworkPlatformFailure failure{NetworkPlatformFailure::none};
  std::uint32_t detail{};

  [[nodiscard]] bool succeeded() const noexcept { return status == NetworkRuntimeStatus::ok; }
};

[[nodiscard]] std::string_view to_string(NetworkRuntimeStatus status) noexcept;
[[nodiscard]] std::string_view to_string(NetworkPlatformFailure failure) noexcept;

struct NetworkRuntimeSnapshot {
  NetworkStationState station_state{NetworkStationState::disabled};
  CaptiveTransitionState captive_state{CaptiveTransitionState::inactive};
  NetworkPlatformFailure last_failure{NetworkPlatformFailure::none};
  std::uint32_t last_platform_detail{};
  std::uint32_t reconnect_attempt_count{};
  core::MonotonicTimeMs next_action_ms{std::numeric_limits<core::MonotonicTimeMs>::max()};
  std::uint32_t dropped_platform_event_count{};
  std::uint32_t sntp_event_revision{};
  SntpSourceTier sntp_source{SntpSourceTier::firmware_default};
  SntpSynchronizationState sntp_state{SntpSynchronizationState::inactive};
  std::int64_t last_sntp_success_unix_seconds{};
  std::uint32_t last_sntp_failure_detail{};
  std::uint8_t captive_client_count{};
  bool candidate_ready_to_commit{};
};

/// Bounded secret-free network state for diagnostics and human-facing presentation.
///
/// The accepted SSID is public identity context, not the active candidate identity during a
/// configuration trial. No station/captive passphrase or platform-owned Wi-Fi structure can enter
/// this contract.
struct NetworkDiagnosticsSnapshot {
  NetworkRuntimeSnapshot runtime{};
  DeviceNetworkNames device_names{};
  StationSsid accepted_ssid{};
  OptionalIpv4Address station_ipv4{};
  IpAssignmentMode assignment{IpAssignmentMode::dhcp};
  bool station_configured{};
  bool captive_access_active{};
  bool candidate_active{};

  [[nodiscard]] constexpr bool configured_station_offline() const noexcept {
    return station_configured && !candidate_active &&
           runtime.station_state != NetworkStationState::disabled &&
           runtime.station_state != NetworkStationState::connected;
  }
};

/// Local-only bootstrap projection for the current captive activation.
///
/// This value is deliberately separate from diagnostics and StationModel because it contains the
/// volatile WPA2 passphrase. The runtime clears it when captive access is no longer applicable.
/// The `access` view remains valid only while its owning NetworkRuntime exists and applicable() is
/// true. Callers shall copy it only into a local presentation adapter and clear that copy when a
/// later snapshot is not applicable; they shall not persist, log, or expose it through
/// Web/configuration reads.
struct NetworkBootstrapPresentationSnapshot {
  const CaptiveAccessConfiguration* access{};
  CaptiveTransitionState state{CaptiveTransitionState::inactive};
  NetworkPlatformFailure last_failure{NetworkPlatformFailure::none};

  [[nodiscard]] constexpr bool applicable() const noexcept { return access != nullptr; }
};

/// Owns station/captive policy only; ESP-IDF calls, persistence, Web, and presentation remain
/// adapters.
class NetworkRuntime final {
 public:
  NetworkRuntime(INetworkPlatform& platform, INetworkEntropy& entropy) noexcept
      : platform_(platform), entropy_(entropy) {}

  [[nodiscard]] NetworkRuntimeResult initialize(const StationNetworkConfiguration& accepted,
                                                std::uint32_t mac_suffix) noexcept;
  /// Requires local confirmation after initialization.
  [[nodiscard]] NetworkRuntimeResult activate_captive(core::MonotonicTimeMs now_ms) noexcept;
  [[nodiscard]] NetworkRuntimeResult confirmed_stop_captive() noexcept;
  [[nodiscard]] NetworkRuntimeResult begin_candidate(const StationNetworkConfiguration& candidate,
                                                     core::MonotonicTimeMs now_ms) noexcept;
  [[nodiscard]] NetworkRuntimeResult complete_candidate(bool commit_succeeded,
                                                        core::MonotonicTimeMs now_ms) noexcept;
  void service(core::MonotonicTimeMs now_ms) noexcept;

  [[nodiscard]] const NetworkRuntimeSnapshot& snapshot() const noexcept { return snapshot_; }
  [[nodiscard]] NetworkDiagnosticsSnapshot diagnostics() const noexcept;
  [[nodiscard]] const NetworkBootstrapPresentationSnapshot& bootstrap_presentation()
      const noexcept {
    return bootstrap_presentation_;
  }
  [[nodiscard]] const CaptiveAccessConfiguration* captive_configuration() const noexcept;
  [[nodiscard]] const StationNetworkConfiguration* candidate_configuration() const noexcept;

 private:
  [[nodiscard]] NetworkRuntimeResult platform_result(NetworkPlatformResult result) noexcept;
  [[nodiscard]] NetworkRuntimeResult start_profile(const StationNetworkConfiguration& profile,
                                                   bool keep_captive) noexcept;
  [[nodiscard]] bool start_accepted_station(core::MonotonicTimeMs now_ms) noexcept;
  void resume_station_start(core::MonotonicTimeMs now_ms) noexcept;
  void process_event(const NetworkPlatformEvent& event, core::MonotonicTimeMs now_ms) noexcept;
  void clear_candidate() noexcept;
  void fail_candidate(core::MonotonicTimeMs now_ms, CandidateFailure failure,
                      NetworkPlatformFailure platform_failure, std::uint32_t detail) noexcept;
  void schedule_reconnect(core::MonotonicTimeMs now_ms, NetworkPlatformFailure failure,
                          std::uint32_t detail) noexcept;
  void refresh_snapshot() noexcept;

  static constexpr core::MonotonicTimeMs kNoDeadline =
      std::numeric_limits<core::MonotonicTimeMs>::max();

  INetworkPlatform& platform_;
  INetworkEntropy& entropy_;
  CaptiveNetworkTransition captive_transition_{};
  StationNetworkConfiguration accepted_{};
  StationNetworkConfiguration candidate_{};
  DeviceNetworkNames device_names_{};
  CaptiveAccessConfiguration captive_configuration_{};
  NetworkRuntimeSnapshot snapshot_{};
  OptionalIpv4Address station_ipv4_{};
  NetworkBootstrapPresentationSnapshot bootstrap_presentation_{};
  core::MonotonicTimeMs reconnect_deadline_ms_{kNoDeadline};
  std::uint32_t mac_suffix_{};
  std::uint32_t station_attempt_{1U};
  bool station_start_pending_{};
  bool retry_profile_start_{};
  bool initialized_{};
  bool captive_configuration_present_{};
  bool candidate_present_{};
};

}  // namespace enenra::network
