#pragma once

/// @file
/// @brief Private non-blocking captive-DNS socket adapter.

#include <array>
#include <cstdint>

#include "enenra/network/captive_dns.h"
#include "esp_err.h"
#include "esp_netif.h"

namespace enenra::station {

/// Owns one SDK socket and fixed packet storage while the captive AP is active.
///
/// `service()` is non-blocking and processes at most four datagrams on the caller's task. The
/// adapter creates no task and performs no project-owned dynamic allocation.
class CaptiveDnsResponder final {
 public:
  [[nodiscard]] esp_err_t start(esp_netif_t& captive_netif) noexcept;
  void stop() noexcept;
  void service() noexcept;

  [[nodiscard]] bool active() const noexcept { return socket_ >= 0; }

 private:
  static constexpr std::size_t kMaximumDatagramsPerService = 4U;

  std::array<std::uint8_t, network::kMaximumCaptiveDnsResponseBytes> packet_{};
  network::Ipv4Address captive_address_{};
  int socket_{-1};
};

}  // namespace enenra::station
