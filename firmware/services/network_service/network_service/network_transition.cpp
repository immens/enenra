#include "enenra/network/network_transition.h"

namespace enenra::network {

void CaptiveNetworkTransition::activate() noexcept {
  state_ = CaptiveTransitionState::captive_available;
  return_state_ = CaptiveTransitionState::captive_available;
  last_failure_ = CandidateFailure::none;
  validation_status_ = NetworkProfileStatus::ok;
  next_action_ms_ = kNoDeadline;
}

void CaptiveNetworkTransition::confirmed_stop() noexcept {
  state_ = CaptiveTransitionState::closed;
  return_state_ = CaptiveTransitionState::closed;
  next_action_ms_ = kNoDeadline;
}

CandidateStartStatus CaptiveNetworkTransition::begin_candidate(
    const StationNetworkProfile& profile, const core::MonotonicTimeMs now_ms) noexcept {
  if (state_ != CaptiveTransitionState::captive_available &&
      state_ != CaptiveTransitionState::inactive && state_ != CaptiveTransitionState::closed) {
    return CandidateStartStatus::captive_not_available;
  }
  validation_status_ = validate_network_profile(profile);
  if (validation_status_ != NetworkProfileStatus::ok) {
    last_failure_ = CandidateFailure::invalid_profile;
    next_action_ms_ = kNoDeadline;
    return CandidateStartStatus::invalid_profile;
  }

  return_state_ = state_;
  state_ = CaptiveTransitionState::candidate_connecting;
  last_failure_ = CandidateFailure::none;
  next_action_ms_ = core::monotonic_deadline_after(now_ms, kCandidateTrialTimeoutMs);
  return CandidateStartStatus::started;
}

bool CaptiveNetworkTransition::platform_rejected(const CandidateFailure failure) noexcept {
  if ((state_ != CaptiveTransitionState::candidate_connecting &&
       state_ != CaptiveTransitionState::candidate_usable_ip) ||
      failure == CandidateFailure::none || failure == CandidateFailure::invalid_profile ||
      failure == CandidateFailure::commit_failed || failure == CandidateFailure::timed_out) {
    return false;
  }
  state_ = return_state_;
  last_failure_ = failure;
  next_action_ms_ = kNoDeadline;
  return true;
}

bool CaptiveNetworkTransition::candidate_has_usable_ip(
    const core::MonotonicTimeMs now_ms) noexcept {
  if (state_ != CaptiveTransitionState::candidate_connecting || now_ms >= next_action_ms_) {
    return false;
  }
  state_ = CaptiveTransitionState::candidate_usable_ip;
  last_failure_ = CandidateFailure::none;
  next_action_ms_ = kNoDeadline;
  return true;
}

bool CaptiveNetworkTransition::candidate_committed(const core::MonotonicTimeMs now_ms) noexcept {
  if (state_ != CaptiveTransitionState::candidate_usable_ip) {
    return false;
  }
  const bool captive_handover = return_state_ == CaptiveTransitionState::captive_available;
  state_ = captive_handover ? CaptiveTransitionState::successful_handover : return_state_;
  last_failure_ = CandidateFailure::none;
  next_action_ms_ = captive_handover ? core::monotonic_deadline_after(now_ms, kSuccessfulHandoverMs)
                                     : kNoDeadline;
  return true;
}

bool CaptiveNetworkTransition::candidate_commit_failed() noexcept {
  if (state_ != CaptiveTransitionState::candidate_usable_ip) {
    return false;
  }
  state_ = return_state_;
  last_failure_ = CandidateFailure::commit_failed;
  next_action_ms_ = kNoDeadline;
  return true;
}

bool CaptiveNetworkTransition::service(const core::MonotonicTimeMs now_ms) noexcept {
  if (now_ms < next_action_ms_) {
    return false;
  }
  if (state_ == CaptiveTransitionState::candidate_connecting) {
    state_ = return_state_;
    last_failure_ = CandidateFailure::timed_out;
    next_action_ms_ = kNoDeadline;
    return true;
  }
  if (state_ == CaptiveTransitionState::successful_handover) {
    state_ = CaptiveTransitionState::closed;
    next_action_ms_ = kNoDeadline;
    return true;
  }
  return false;
}

}  // namespace enenra::network
