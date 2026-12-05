#pragma once

/// @file
/// @brief Internal single-slot handoff shared by typed Web mutation mailboxes.

#include <cstdint>
#include <limits>

namespace enenra::web::detail {

// The owning mailbox serializes access and checks its domain state before reserving an empty slot.
template <typename Request>
class MutationSlot final {
 public:
  [[nodiscard]] bool occupied() const noexcept { return phase_ != Phase::empty; }

  [[nodiscard]] Request& reserve() noexcept {
    last_request_id_ =
        last_request_id_ == std::numeric_limits<std::uint64_t>::max() ? 1U : last_request_id_ + 1U;
    request_.request_id = last_request_id_;
    phase_ = Phase::reserved;
    return request_;
  }

  [[nodiscard]] bool release(const std::uint64_t request_id) noexcept {
    if (!matches_reservation(request_id)) {
      return false;
    }
    phase_ = Phase::ready;
    return true;
  }

  [[nodiscard]] bool cancel(const std::uint64_t request_id) noexcept {
    if (!matches_reservation(request_id)) {
      return false;
    }
    clear();
    return true;
  }

  [[nodiscard]] bool take(Request& output) noexcept {
    if (phase_ != Phase::ready) {
      return false;
    }
    output = request_;
    clear();
    return true;
  }

 private:
  enum class Phase : std::uint8_t { empty, reserved, ready };

  [[nodiscard]] bool matches_reservation(const std::uint64_t request_id) const noexcept {
    return phase_ == Phase::reserved && request_id == request_.request_id;
  }

  void clear() noexcept {
    request_ = {};
    phase_ = Phase::empty;
  }

  Request request_{};
  std::uint64_t last_request_id_{};
  Phase phase_{Phase::empty};
};

}  // namespace enenra::web::detail
