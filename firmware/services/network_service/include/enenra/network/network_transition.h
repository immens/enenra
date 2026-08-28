#pragma once

/// @file
/// @brief Captive-path candidate and successful-handover state contract.

#include <cstdint>
#include <limits>

#include "enenra/network/network_profile.h"

namespace enenra::network {

enum class CaptiveTransitionState : std::uint8_t {
  inactive,
  captive_available,
  candidate_connecting,
  candidate_usable_ip,
  successful_handover,
  closed,
};

enum class CandidateFailure : std::uint8_t {
  none,
  invalid_profile,
  association_rejected,
  authentication_rejected,
  ip_configuration_rejected,
  station_disconnected,
  platform_error,
  commit_failed,
  timed_out,
};

enum class CandidateStartStatus : std::uint8_t {
  started,
  invalid_profile,
  captive_not_available,
};

/// Allocation-free policy state for captive access and one bounded station candidate trial.
///
/// This type performs no Wi-Fi or storage work. The owner shall invoke `service()` at the returned
/// `next_action_ms()` deadline, map platform events to the typed methods, and commit a candidate
/// profile only after `candidate_has_usable_ip()` succeeds. A trial may originate while captive
/// access is available or from ordinary station operation; completion restores the corresponding
/// pre-trial captive state.
class CaptiveNetworkTransition final {
 public:
  void activate() noexcept;
  void confirmed_stop() noexcept;

  [[nodiscard]] CandidateStartStatus begin_candidate(const StationNetworkProfile& profile,
                                                     core::MonotonicTimeMs now_ms) noexcept;
  [[nodiscard]] bool platform_rejected(CandidateFailure failure) noexcept;
  [[nodiscard]] bool candidate_has_usable_ip(core::MonotonicTimeMs now_ms) noexcept;
  [[nodiscard]] bool candidate_committed(core::MonotonicTimeMs now_ms) noexcept;
  [[nodiscard]] bool candidate_commit_failed() noexcept;
  [[nodiscard]] bool service(core::MonotonicTimeMs now_ms) noexcept;

  [[nodiscard]] CaptiveTransitionState state() const noexcept { return state_; }
  [[nodiscard]] CandidateFailure last_failure() const noexcept { return last_failure_; }
  [[nodiscard]] NetworkProfileStatus validation_status() const noexcept {
    return validation_status_;
  }
  [[nodiscard]] core::MonotonicTimeMs next_action_ms() const noexcept { return next_action_ms_; }
  [[nodiscard]] bool candidate_active() const noexcept {
    return state_ == CaptiveTransitionState::candidate_connecting ||
           state_ == CaptiveTransitionState::candidate_usable_ip;
  }
  [[nodiscard]] bool captive_required() const noexcept {
    if (candidate_active()) {
      return return_state_ == CaptiveTransitionState::captive_available;
    }
    return state_ == CaptiveTransitionState::captive_available ||
           state_ == CaptiveTransitionState::successful_handover;
  }

 private:
  static constexpr core::MonotonicTimeMs kNoDeadline =
      std::numeric_limits<core::MonotonicTimeMs>::max();

  CaptiveTransitionState state_{CaptiveTransitionState::inactive};
  CaptiveTransitionState return_state_{CaptiveTransitionState::inactive};
  CandidateFailure last_failure_{CandidateFailure::none};
  NetworkProfileStatus validation_status_{NetworkProfileStatus::ok};
  core::MonotonicTimeMs next_action_ms_{kNoDeadline};
};

}  // namespace enenra::network
