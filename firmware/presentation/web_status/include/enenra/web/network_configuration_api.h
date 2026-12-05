#pragma once

/// @file
/// @brief Bounded Web request and task-handoff contract for station-network configuration.

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

#include "enenra/auth/owner_auth.h"
#include "enenra/network/network_configuration_transaction.h"
#include "enenra/web/owner_password_api.h"
#include "enenra/web/status_api.h"

namespace enenra::web {

inline constexpr std::size_t kMaximumNetworkConfigurationRequestBytes = 6'400U;

enum class NetworkConfigurationParseStatus : std::uint8_t {
  ok,
  malformed_json,
  invalid_schema,
  decoded_value_too_long,
  invalid_value,
};

/// Partial decoded network candidate plus a borrowed owner password in the mutable request body.
///
/// The selected request kind determines whether `candidate.credentials` or `candidate.profile` is
/// populated. The target adapter merges the other half from the authoritative internal snapshot;
/// stored credentials never enter a response or a profile-mutation request.
struct ParsedNetworkConfigurationRequest {
  network::StationNetworkConfiguration candidate{};
  std::span<const std::uint8_t> owner_password;
  std::uint64_t expected_revision{};
  std::uint64_t client_request_id{};
};

/// Strictly parses one private flat network-mutation schema in place.
///
/// Unknown/duplicate/missing fields, trailing input, invalid escapes, and out-of-contract values
/// fail closed. The caller shall scrub the complete body after authorization/submission.
[[nodiscard]] NetworkConfigurationParseStatus parse_network_configuration_request(
    network::NetworkConfigurationChange change, std::span<std::uint8_t> body,
    ParsedNetworkConfigurationRequest& output) noexcept;

/// Merges the requested half with the authoritative internal network configuration.
///
/// A profile request preserves the stored credentials without exposing them to the caller's
/// request body. A credentials request preserves the stored IP/time profile.
[[nodiscard]] network::NetworkConfigurationStatus compose_network_configuration_candidate(
    network::NetworkConfigurationChange change, const ParsedNetworkConfigurationRequest& request,
    const core::ConfigurationSnapshot& active,
    network::StationNetworkConfiguration& output) noexcept;

struct NetworkConfigurationSubmissionRequest {
  network::StationNetworkConfiguration candidate{};
  network::NetworkConfigurationChange change{network::NetworkConfigurationChange::credentials};
  std::uint64_t request_id{};
  std::uint64_t expected_revision{};
  std::uint64_t client_request_id{};
};

enum class NetworkConfigurationSubmissionState : std::uint8_t {
  idle,
  queued,
  rejected,
  trial,
  committing,
  succeeded,
  failed,
};

enum class NetworkConfigurationSubmitStatus : std::uint8_t {
  accepted,
  busy,
};

struct NetworkConfigurationSubmitResult {
  NetworkConfigurationSubmitStatus status{NetworkConfigurationSubmitStatus::busy};
  std::uint64_t request_id{};
};

/// Secret-free latest-state projection retained until another request is accepted.
struct NetworkConfigurationSubmissionSnapshot {
  NetworkConfigurationSubmissionState state{NetworkConfigurationSubmissionState::idle};
  network::NetworkConfigurationStartStatus start_status{
      network::NetworkConfigurationStartStatus::runtime_rejected};
  network::NetworkConfigurationOperationSnapshot operation{};
  std::uint64_t request_id{};
  std::uint64_t client_request_id{};
  bool start_result_available{};
};

/// Fixed depth-one mailbox; synchronization is supplied by the target adapter around each call.
class NetworkConfigurationMailbox final {
 public:
  [[nodiscard]] NetworkConfigurationSubmitResult submit(
      const network::StationNetworkConfiguration& candidate,
      network::NetworkConfigurationChange change, std::uint64_t expected_revision,
      std::uint64_t client_request_id) noexcept;
  /// Makes a reserved request visible to the station owner after its HTTP 202 response is sent.
  [[nodiscard]] bool release_to_station(std::uint64_t request_id) noexcept;
  /// Removes a reserved request whose HTTP response could not be delivered.
  [[nodiscard]] bool cancel_submission(std::uint64_t request_id) noexcept;
  [[nodiscard]] bool take(NetworkConfigurationSubmissionRequest& output) noexcept;
  void publish_start(std::uint64_t request_id,
                     const network::NetworkConfigurationStartResult& result) noexcept;
  void publish_operation(const network::NetworkConfigurationOperationSnapshot& operation) noexcept;

  [[nodiscard]] const NetworkConfigurationSubmissionSnapshot& snapshot() const noexcept {
    return snapshot_;
  }

 private:
  NetworkConfigurationSubmissionRequest pending_{};
  NetworkConfigurationSubmissionSnapshot snapshot_{};
  std::uint64_t last_request_id_{};
  bool pending_reserved_{};
  bool pending_available_{};
};

[[nodiscard]] WebStatusApiStatus stream_network_configuration_operation_json(
    const NetworkConfigurationSubmissionSnapshot& snapshot, std::string_view mdns_name,
    const network::OptionalIpv4Address& station_ipv4, JsonChunkSink sink) noexcept;

[[nodiscard]] const char* to_string(NetworkConfigurationParseStatus status) noexcept;
[[nodiscard]] const char* to_string(NetworkConfigurationSubmissionState state) noexcept;
[[nodiscard]] const char* to_string(NetworkConfigurationSubmitStatus status) noexcept;

}  // namespace enenra::web
