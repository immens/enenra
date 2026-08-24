#include "captive_dns_responder.h"

#include <cerrno>
#include <cstddef>
#include <cstdint>
#include <span>

#include "esp_log.h"
#include "lwip/sockets.h"

namespace enenra::station {
namespace {

constexpr char kLogTag[] = "network";
constexpr std::uint16_t kDnsPort = 53U;

}  // namespace

// ESP-IDF logging macros expand to nested level checks; the source-level setup flow is linear.
// NOLINTNEXTLINE(readability-function-cognitive-complexity)
esp_err_t CaptiveDnsResponder::start(esp_netif_t& captive_netif) noexcept {
  if (active()) {
    return ESP_OK;
  }

  esp_netif_ip_info_t ip{};
  esp_err_t status = esp_netif_get_ip_info(&captive_netif, &ip);
  if (status != ESP_OK) {
    return status;
  }

  const int candidate_socket = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
  if (candidate_socket < 0) {
    ESP_LOGE(kLogTag, "event=network.captive_dns_start_failed operation=socket errno=%d", errno);
    return errno == ENOMEM ? ESP_ERR_NO_MEM : ESP_FAIL;
  }

  sockaddr_in address{};
  address.sin_family = AF_INET;
  address.sin_port = htons(kDnsPort);
  address.sin_addr.s_addr = ip.ip.addr;
  if (bind(candidate_socket, reinterpret_cast<const sockaddr*>(&address), sizeof(address)) < 0) {
    const int error = errno;
    static_cast<void>(close(candidate_socket));
    ESP_LOGE(kLogTag, "event=network.captive_dns_start_failed operation=bind errno=%d", error);
    return ESP_FAIL;
  }

  captive_address_ = network::Ipv4Address::from_octets(
      esp_ip4_addr_get_byte(&ip.ip, 0), esp_ip4_addr_get_byte(&ip.ip, 1),
      esp_ip4_addr_get_byte(&ip.ip, 2), esp_ip4_addr_get_byte(&ip.ip, 3));
  socket_ = candidate_socket;
  ESP_LOGI(kLogTag, "event=network.captive_dns_started address=" IPSTR " port=%u task=shared",
           IP2STR(&ip.ip), static_cast<unsigned>(kDnsPort));
  return ESP_OK;
}

void CaptiveDnsResponder::stop() noexcept {
  if (!active()) {
    return;
  }
  static_cast<void>(close(socket_));
  socket_ = -1;
  captive_address_ = {};
  ESP_LOGI(kLogTag, "event=network.captive_dns_stopped");
}

// ESP-IDF logging macros expand to nested level checks; the source loop is explicitly bounded.
// NOLINTNEXTLINE(readability-function-cognitive-complexity)
void CaptiveDnsResponder::service() noexcept {
  if (!active()) {
    return;
  }

  for (std::size_t request = 0U; request < kMaximumDatagramsPerService; ++request) {
    sockaddr_storage source{};
    socklen_t source_bytes = sizeof(source);
    const ssize_t received =
        recvfrom(socket_, packet_.data(), network::kMaximumCaptiveDnsQueryBytes, MSG_DONTWAIT,
                 reinterpret_cast<sockaddr*>(&source), &source_bytes);
    if (received < 0) {
      if (errno == EAGAIN || errno == EWOULDBLOCK) {
        return;
      }
      const int error = errno;
      static_cast<void>(close(socket_));
      socket_ = -1;
      ESP_LOGE(kLogTag, "event=network.captive_dns_failed operation=receive errno=%d", error);
      return;
    }
    if (received == 0) {
      continue;
    }

    std::size_t response_bytes = 0U;
    const network::CaptiveDnsResponseStatus status = network::build_captive_dns_response(
        std::span<const std::uint8_t>{packet_.data(), static_cast<std::size_t>(received)},
        captive_address_, packet_, response_bytes);
    if (status != network::CaptiveDnsResponseStatus::response_ready) {
      continue;
    }

    const ssize_t sent = sendto(socket_, packet_.data(), response_bytes, 0,
                                reinterpret_cast<const sockaddr*>(&source), source_bytes);
    if (sent < 0 || static_cast<std::size_t>(sent) != response_bytes) {
      ESP_LOGW(kLogTag, "event=network.captive_dns_send_failed errno=%d", errno);
    }
  }
}

}  // namespace enenra::station
