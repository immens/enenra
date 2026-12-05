#pragma once

/// @file
/// @brief Fixed-state station-network trial and configuration-commit coordinator.

#include <array>
#include <cstddef>
#include <cstdint>
#include <string_view>

#include "enenra/core/configuration.h"
#include "enenra/network/network_configuration.h"
#include "enenra/network/network_runtime.h"

namespace enenra::network {

enum class NetworkConfigurationOperationState : std::uint8_t {
  idle,
  trial,
  committing,
  succeeded,
  failed,
};

enum class NetworkConfigurationChange : std::uint8_t {
  credentials,
  profile,
};

enum class NetworkConfigurationStartStatus : std::uint8_t {
  started,
  busy,
  invalid_candidate,
  configuration_unavailable,
  stale_generation,
  runtime_rejected,
};

enum class NetworkConfigurationOperationStatus : std::uint8_t {
  none,
  succeeded,
  trial_failed,
  stale_generation,
  profile_encoding_failed,
  configuration_invalid,
  configuration_apply_failed,
  persistence_failed_rolled_back,
  persistence_outcome_unknown,
  rollback_failed,
  runtime_restore_failed,
  runtime_finalize_failed,
};

struct NetworkConfigurationStartResult {
  NetworkConfigurationStartStatus status{NetworkConfigurationStartStatus::runtime_rejected};
  NetworkRuntimeStatus runtime_status{NetworkRuntimeStatus::ok};
  NetworkPlatformFailure platform_failure{NetworkPlatformFailure::none};
  std::uint32_t detail{};
  std::uint64_t operation_id{};

  [[nodiscard]] bool started() const noexcept {
    return status == NetworkConfigurationStartStatus::started;
  }
};

struct NetworkConfigurationStartContext {
  std::uint64_t expected_generation{};
  core::MonotonicTimeMs now_ms{};
  NetworkConfigurationChange change{NetworkConfigurationChange::credentials};
};

/// Secret-free observation retained until the next successfully started operation.
struct NetworkConfigurationOperationSnapshot {
  NetworkConfigurationOperationState state{NetworkConfigurationOperationState::idle};
  NetworkConfigurationOperationStatus status{NetworkConfigurationOperationStatus::none};
  NetworkRuntimeStatus runtime_status{NetworkRuntimeStatus::ok};
  NetworkPlatformFailure platform_failure{NetworkPlatformFailure::none};
  core::ConfigurationTransactionStatus configuration_status{
      core::ConfigurationTransactionStatus::invalid_update};
  std::uint64_t operation_id{};
  std::uint64_t expected_generation{};
  std::uint64_t resulting_generation{};
  std::uint32_t detail{};
  bool configuration_status_available{};
};

/// Joins the network runtime's usable-IP trial to one shared configuration transaction.
///
/// All methods are station-orchestration-task operations. A presentation adapter shall submit work
/// through the target composition rather than call this object concurrently. The coordinator owns
/// no task, timer, queue, transport, dynamic storage, or copy of the station passphrase.
class NetworkConfigurationTransaction final {
 public:
  NetworkConfigurationTransaction(NetworkRuntime& runtime,
                                  core::ConfigurationService& configuration) noexcept
      : runtime_(&runtime), configuration_(&configuration) {}

  [[nodiscard]] NetworkConfigurationStartResult start(
      const StationNetworkConfiguration& candidate,
      NetworkConfigurationStartContext context) noexcept;
  void service(core::MonotonicTimeMs now_ms) noexcept;

  [[nodiscard]] const NetworkConfigurationOperationSnapshot& snapshot() const noexcept {
    return snapshot_;
  }

 private:
  void prepare_commit(core::MonotonicTimeMs now_ms) noexcept;
  void commit(core::MonotonicTimeMs now_ms) noexcept;
  void finish_trial_failure() noexcept;
  void abort_candidate(NetworkConfigurationOperationStatus status,
                       core::MonotonicTimeMs now_ms) noexcept;
  void finish(NetworkConfigurationOperationState state,
              NetworkConfigurationOperationStatus status) noexcept;
  [[nodiscard]] bool generation_matches() const noexcept;

  NetworkRuntime* runtime_{};
  core::ConfigurationService* configuration_{};
  std::array<std::uint8_t, kMaximumEncodedStationProfileSize> encoded_profile_{};
  std::size_t encoded_profile_size_{};
  std::uint8_t hidden_{};
  NetworkConfigurationOperationSnapshot snapshot_{};
  bool runtime_trial_started_{};
};

[[nodiscard]] std::string_view to_string(NetworkConfigurationOperationState state) noexcept;
[[nodiscard]] std::string_view to_string(NetworkConfigurationStartStatus status) noexcept;
[[nodiscard]] std::string_view to_string(NetworkConfigurationOperationStatus status) noexcept;

}  // namespace enenra::network
