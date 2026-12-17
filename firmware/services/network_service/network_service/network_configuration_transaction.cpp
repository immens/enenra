#include "enenra/network/network_configuration_transaction.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <string_view>

namespace enenra::network {
namespace {

[[nodiscard]] std::span<const std::uint8_t> text_bytes(const std::string_view value) noexcept {
  return {reinterpret_cast<const std::uint8_t*>(value.data()), value.size()};
}

[[nodiscard]] NetworkConfigurationOperationStatus transaction_status(
    const core::ConfigurationTransactionStatus status) noexcept {
  switch (status) {
    case core::ConfigurationTransactionStatus::applied:
      return NetworkConfigurationOperationStatus::succeeded;
    case core::ConfigurationTransactionStatus::invalid_update:
      return NetworkConfigurationOperationStatus::configuration_invalid;
    case core::ConfigurationTransactionStatus::apply_failed:
      return NetworkConfigurationOperationStatus::configuration_apply_failed;
    case core::ConfigurationTransactionStatus::persistence_failed_rolled_back:
      return NetworkConfigurationOperationStatus::persistence_failed_rolled_back;
    case core::ConfigurationTransactionStatus::persistence_outcome_unknown:
      return NetworkConfigurationOperationStatus::persistence_outcome_unknown;
    case core::ConfigurationTransactionStatus::rollback_failed:
      return NetworkConfigurationOperationStatus::rollback_failed;
  }
  return NetworkConfigurationOperationStatus::configuration_invalid;
}

}  // namespace

NetworkConfigurationStartResult NetworkConfigurationTransaction::start(
    const StationNetworkConfiguration& candidate,
    const NetworkConfigurationStartContext context) noexcept {
  if (snapshot_.state == NetworkConfigurationOperationState::trial ||
      snapshot_.state == NetworkConfigurationOperationState::committing) {
    return {.status = NetworkConfigurationStartStatus::busy,
            .operation_id = snapshot_.operation_id};
  }
  if (validate_station_network_configuration(candidate) != NetworkConfigurationStatus::ok ||
      (context.change == NetworkConfigurationChange::credentials &&
       !candidate.credentials.configured())) {
    return {.status = NetworkConfigurationStartStatus::invalid_candidate,
            .operation_id = snapshot_.operation_id};
  }
  const core::ConfigurationSnapshot* const active = configuration_->current();
  if (active == nullptr || !configuration_->writable()) {
    return {.status = NetworkConfigurationStartStatus::configuration_unavailable,
            .operation_id = snapshot_.operation_id};
  }
  if (active->generation != context.expected_generation) {
    return {.status = NetworkConfigurationStartStatus::stale_generation,
            .operation_id = snapshot_.operation_id};
  }

  encoded_profile_size_ = 0U;
  hidden_ = 0U;
  runtime_trial_started_ = false;

  const bool inactive_profile_change =
      context.change == NetworkConfigurationChange::profile && !candidate.credentials.configured();
  if (inactive_profile_change) {
    const NetworkConfigurationStatus encoded =
        encode_station_network_profile(candidate.profile, encoded_profile_, encoded_profile_size_);
    if (encoded != NetworkConfigurationStatus::ok) {
      return {.status = NetworkConfigurationStartStatus::invalid_candidate,
              .operation_id = snapshot_.operation_id};
    }
  } else {
    const NetworkRuntimeResult runtime_result =
        runtime_->begin_candidate(candidate, context.now_ms);
    if (!runtime_result.succeeded()) {
      return {
          .status = NetworkConfigurationStartStatus::runtime_rejected,
          .runtime_status = runtime_result.status,
          .platform_failure = runtime_result.failure,
          .detail = runtime_result.detail,
          .operation_id = snapshot_.operation_id,
      };
    }
    runtime_trial_started_ = true;
  }

  const std::uint64_t next_operation_id =
      snapshot_.operation_id == std::numeric_limits<std::uint64_t>::max()
          ? 1U
          : snapshot_.operation_id + 1U;
  snapshot_ = {
      .state = inactive_profile_change ? NetworkConfigurationOperationState::committing
                                       : NetworkConfigurationOperationState::trial,
      .status = NetworkConfigurationOperationStatus::none,
      .operation_id = next_operation_id,
      .expected_generation = context.expected_generation,
      .resulting_generation = context.expected_generation,
  };
  return {.status = NetworkConfigurationStartStatus::started,
          .operation_id = snapshot_.operation_id};
}

void NetworkConfigurationTransaction::service(const core::MonotonicTimeMs now_ms) noexcept {
  if (snapshot_.state == NetworkConfigurationOperationState::trial) {
    const NetworkRuntimeSnapshot& runtime_snapshot = runtime_->snapshot();
    if (runtime_->candidate_configuration() != nullptr) {
      prepare_commit(now_ms);
    } else if (runtime_snapshot.captive_state != CaptiveTransitionState::candidate_connecting) {
      finish_trial_failure();
    }
    return;
  }
  if (snapshot_.state == NetworkConfigurationOperationState::committing) {
    commit(now_ms);
  }
}

void NetworkConfigurationTransaction::prepare_commit(const core::MonotonicTimeMs now_ms) noexcept {
  if (!generation_matches()) {
    abort_candidate(NetworkConfigurationOperationStatus::stale_generation, now_ms);
    return;
  }
  const StationNetworkConfiguration* const candidate = runtime_->candidate_configuration();
  if (candidate == nullptr) {
    finish_trial_failure();
    return;
  }
  const NetworkConfigurationStatus encoded =
      encode_station_network_profile(candidate->profile, encoded_profile_, encoded_profile_size_);
  if (encoded != NetworkConfigurationStatus::ok) {
    abort_candidate(NetworkConfigurationOperationStatus::profile_encoding_failed, now_ms);
    return;
  }
  hidden_ = candidate->credentials.hidden ? 1U : 0U;
  snapshot_.state = NetworkConfigurationOperationState::committing;
}

void NetworkConfigurationTransaction::commit(const core::MonotonicTimeMs now_ms) noexcept {
  if (!generation_matches()) {
    abort_candidate(NetworkConfigurationOperationStatus::stale_generation, now_ms);
    return;
  }
  if (!runtime_trial_started_) {
    const core::SettingUpdate profile_update{
        .id = core::SettingId::network_station_profile,
        .value = std::span<const std::uint8_t>{encoded_profile_.data(), encoded_profile_size_},
    };
    const core::ConfigurationTransactionStatus configuration_status =
        configuration_->update(std::span<const core::SettingUpdate>{&profile_update, 1U});
    snapshot_.configuration_status = configuration_status;
    snapshot_.configuration_status_available = true;
    if (configuration_status != core::ConfigurationTransactionStatus::applied) {
      finish(NetworkConfigurationOperationState::failed, transaction_status(configuration_status));
      return;
    }
    const core::ConfigurationSnapshot* const active = configuration_->current();
    snapshot_.resulting_generation = active == nullptr ? 0U : active->generation;
    finish(NetworkConfigurationOperationState::succeeded,
           NetworkConfigurationOperationStatus::succeeded);
    return;
  }

  const StationNetworkConfiguration* const candidate = runtime_->candidate_configuration();
  if (candidate == nullptr) {
    finish_trial_failure();
    return;
  }
  const std::array updates{
      core::SettingUpdate{.id = core::SettingId::network_station_ssid,
                          .value = text_bytes(candidate->credentials.ssid.view())},
      core::SettingUpdate{.id = core::SettingId::network_station_passphrase,
                          .value = text_bytes(candidate->credentials.passphrase.view())},
      core::SettingUpdate{.id = core::SettingId::network_station_hidden,
                          .value = std::span<const std::uint8_t>{&hidden_, 1U}},
      core::SettingUpdate{
          .id = core::SettingId::network_station_profile,
          .value = std::span<const std::uint8_t>{encoded_profile_.data(), encoded_profile_size_}},
  };
  const core::ConfigurationTransactionStatus configuration_status = configuration_->update(updates);
  snapshot_.configuration_status = configuration_status;
  snapshot_.configuration_status_available = true;
  if (configuration_status != core::ConfigurationTransactionStatus::applied) {
    abort_candidate(transaction_status(configuration_status), now_ms);
    return;
  }

  const core::ConfigurationSnapshot* const active = configuration_->current();
  snapshot_.resulting_generation = active == nullptr ? 0U : active->generation;
  const NetworkRuntimeResult completed = runtime_->complete_candidate(true, now_ms);
  snapshot_.runtime_status = completed.status;
  snapshot_.detail = completed.detail;
  snapshot_.platform_failure = runtime_->snapshot().last_failure;
  if (!completed.succeeded()) {
    finish(NetworkConfigurationOperationState::failed,
           NetworkConfigurationOperationStatus::runtime_finalize_failed);
    return;
  }
  finish(NetworkConfigurationOperationState::succeeded,
         NetworkConfigurationOperationStatus::succeeded);
}

void NetworkConfigurationTransaction::finish_trial_failure() noexcept {
  const NetworkRuntimeSnapshot& runtime_snapshot = runtime_->snapshot();
  snapshot_.platform_failure = runtime_snapshot.last_failure;
  snapshot_.detail = runtime_snapshot.last_platform_detail;
  finish(NetworkConfigurationOperationState::failed,
         NetworkConfigurationOperationStatus::trial_failed);
}

void NetworkConfigurationTransaction::abort_candidate(
    const NetworkConfigurationOperationStatus status, const core::MonotonicTimeMs now_ms) noexcept {
  const NetworkRuntimeResult restored = runtime_->complete_candidate(false, now_ms);
  snapshot_.runtime_status = restored.status;
  snapshot_.detail = restored.detail;
  snapshot_.platform_failure = runtime_->snapshot().last_failure;
  finish(
      NetworkConfigurationOperationState::failed,
      restored.succeeded() ? status : NetworkConfigurationOperationStatus::runtime_restore_failed);
}

void NetworkConfigurationTransaction::finish(
    const NetworkConfigurationOperationState state,
    const NetworkConfigurationOperationStatus status) noexcept {
  snapshot_.state = state;
  snapshot_.status = status;
  encoded_profile_size_ = 0U;
  hidden_ = 0U;
  runtime_trial_started_ = false;
}

bool NetworkConfigurationTransaction::generation_matches() const noexcept {
  const core::ConfigurationSnapshot* const active = configuration_->current();
  return active != nullptr && active->generation == snapshot_.expected_generation;
}

std::string_view to_string(const NetworkConfigurationOperationState state) noexcept {
  switch (state) {
    case NetworkConfigurationOperationState::idle:
      return "idle";
    case NetworkConfigurationOperationState::trial:
      return "trial";
    case NetworkConfigurationOperationState::committing:
      return "committing";
    case NetworkConfigurationOperationState::succeeded:
      return "succeeded";
    case NetworkConfigurationOperationState::failed:
      return "failed";
  }
  return "unknown";
}

std::string_view to_string(const NetworkConfigurationStartStatus status) noexcept {
  switch (status) {
    case NetworkConfigurationStartStatus::started:
      return "started";
    case NetworkConfigurationStartStatus::busy:
      return "busy";
    case NetworkConfigurationStartStatus::invalid_candidate:
      return "invalid_candidate";
    case NetworkConfigurationStartStatus::configuration_unavailable:
      return "configuration_unavailable";
    case NetworkConfigurationStartStatus::stale_generation:
      return "stale_generation";
    case NetworkConfigurationStartStatus::runtime_rejected:
      return "runtime_rejected";
  }
  return "unknown";
}

std::string_view to_string(const NetworkConfigurationOperationStatus status) noexcept {
  switch (status) {
    case NetworkConfigurationOperationStatus::none:
      return "none";
    case NetworkConfigurationOperationStatus::succeeded:
      return "succeeded";
    case NetworkConfigurationOperationStatus::trial_failed:
      return "trial_failed";
    case NetworkConfigurationOperationStatus::stale_generation:
      return "stale_generation";
    case NetworkConfigurationOperationStatus::profile_encoding_failed:
      return "profile_encoding_failed";
    case NetworkConfigurationOperationStatus::configuration_invalid:
      return "configuration_invalid";
    case NetworkConfigurationOperationStatus::configuration_apply_failed:
      return "configuration_apply_failed";
    case NetworkConfigurationOperationStatus::persistence_failed_rolled_back:
      return "persistence_failed_rolled_back";
    case NetworkConfigurationOperationStatus::persistence_outcome_unknown:
      return "persistence_outcome_unknown";
    case NetworkConfigurationOperationStatus::rollback_failed:
      return "rollback_failed";
    case NetworkConfigurationOperationStatus::runtime_restore_failed:
      return "runtime_restore_failed";
    case NetworkConfigurationOperationStatus::runtime_finalize_failed:
      return "runtime_finalize_failed";
  }
  return "unknown";
}

}  // namespace enenra::network
