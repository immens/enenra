#include "http_transport.h"

#include <array>
#include <cerrno>
#include <cstdint>
#include <cstring>

#include "enenra/core/metric.h"
#include "esp_timer.h"
#include "lwip/sockets.h"

namespace enenra::web {
namespace {

constexpr std::uint64_t kRequestBudgetMs = 5'000U;
struct Session {
  int socket{-1};
  std::uint64_t deadline_ms{};
  bool body_consumed{};
};
std::array<Session, 6> sessions{};

std::uint64_t now_ms() noexcept {
  return static_cast<std::uint64_t>(esp_timer_get_time()) / 1'000U;
}

Session* find(const int socket) noexcept {
  for (auto& session : sessions) {
    if (session.socket == socket) {
      return &session;
    }
  }
  return nullptr;
}

bool set_remaining_timeout(const int socket, const int option) noexcept {
  auto* const session = find(socket);
  if (session == nullptr) {
    return false;
  }
  const auto now = now_ms();
  if (session->deadline_ms == 0U) {
    session->deadline_ms = core::monotonic_deadline_after(now, kRequestBudgetMs);
  }
  if (now >= session->deadline_ms) {
    return false;
  }
  const auto remaining = session->deadline_ms - now;
  const timeval timeout{.tv_sec = static_cast<time_t>(remaining / 1'000U),
                        .tv_usec = static_cast<suseconds_t>((remaining % 1'000U) * 1'000U)};
  return setsockopt(socket, SOL_SOCKET, option, &timeout, sizeof(timeout)) == 0;
}

int translate(const int result, const Session* const session) noexcept {
  if (session == nullptr || now_ms() >= session->deadline_ms ||
      (result < 0 && (errno == EAGAIN || errno == EWOULDBLOCK || errno == ETIMEDOUT))) {
    return HTTPD_SOCK_ERR_TIMEOUT;
  }
  return result < 0 ? HTTPD_SOCK_ERR_FAIL : result;
}

int receive([[maybe_unused]] httpd_handle_t server, const int socket, char* const buffer,
            const std::size_t size, const int flags) noexcept {
  if (!set_remaining_timeout(socket, SO_RCVTIMEO)) {
    return HTTPD_SOCK_ERR_TIMEOUT;
  }
  return translate(recv(socket, buffer, size, flags), find(socket));
}

int send_data([[maybe_unused]] httpd_handle_t server, const int socket, const char* const buffer,
              const std::size_t size, const int flags) noexcept {
  if (!set_remaining_timeout(socket, SO_SNDTIMEO)) {
    return HTTPD_SOCK_ERR_TIMEOUT;
  }
  return translate(send(socket, buffer, size, flags), find(socket));
}

esp_err_t open_session(const httpd_handle_t server, const int socket) noexcept {
  for (auto& session : sessions) {
    if (session.socket == -1) {
      session = {.socket = socket};
      if (httpd_sess_set_recv_override(server, socket, receive) == ESP_OK &&
          httpd_sess_set_send_override(server, socket, send_data) == ESP_OK) {
        return ESP_OK;
      }
      session = {};
      return ESP_FAIL;
    }
  }
  return ESP_FAIL;
}

void close_session([[maybe_unused]] httpd_handle_t server, const int socket) noexcept {
  if (auto* const session = find(socket); session != nullptr) {
    *session = {};
  }
  static_cast<void>(close(socket));
}

}  // namespace

void configure_http_transport(httpd_config_t& configuration) noexcept {
  configuration.max_open_sockets = sessions.size();
  configuration.open_fn = open_session;
  configuration.close_fn = close_session;
}

namespace {

HttpSocketEndpoint ipv4_endpoint(const sockaddr_storage& socket_address) noexcept {
  if (socket_address.ss_family == AF_INET) {
    const auto& endpoint = reinterpret_cast<const sockaddr_in&>(socket_address);
    return {.ipv4 = ntohl(endpoint.sin_addr.s_addr), .port = ntohs(endpoint.sin_port)};
  }
#if LWIP_IPV6
  if (socket_address.ss_family == AF_INET6) {
    const auto& endpoint = reinterpret_cast<const sockaddr_in6&>(socket_address);
    if (IN6_IS_ADDR_V4MAPPED(&endpoint.sin6_addr)) {
      in_addr ipv4{};
      std::memcpy(&ipv4, &endpoint.sin6_addr.s6_addr[12], sizeof(ipv4));
      return {.ipv4 = ntohl(ipv4.s_addr), .port = ntohs(endpoint.sin6_port)};
    }
  }
#endif
  return {};  // Native IPv6 URLs are outside the current IPv4 Web contract.
}

}  // namespace

bool local_http_authority(httpd_req_t* const request, const std::span<char> address,
                          HttpSocketEndpoint& endpoint) noexcept {
  sockaddr_storage local{};
  socklen_t size = sizeof(local);
  if (getsockname(httpd_req_to_sockfd(request), reinterpret_cast<sockaddr*>(&local), &size) != 0) {
    return false;
  }
  endpoint = ipv4_endpoint(local);
  const in_addr ipv4{.s_addr = htonl(endpoint.ipv4)};
  return endpoint.ipv4 != 0U &&
         inet_ntop(AF_INET, &ipv4, address.data(), address.size()) != nullptr;
}

std::uint32_t http_peer_ipv4(httpd_req_t* const request) noexcept {
  sockaddr_storage peer{};
  socklen_t size = sizeof(peer);
  return getpeername(httpd_req_to_sockfd(request), reinterpret_cast<sockaddr*>(&peer), &size) == 0
             ? ipv4_endpoint(peer).ipv4
             : 0U;
}

void begin_http_request(httpd_req_t* const request) noexcept {
  if (auto* const session = find(httpd_req_to_sockfd(request)); session != nullptr) {
    if (session->deadline_ms == 0U) {
      session->deadline_ms = core::monotonic_deadline_after(now_ms(), kRequestBudgetMs);
    }
    session->body_consumed = request->content_len == 0U;
  }
}

void mark_http_body_consumed(httpd_req_t* const request) noexcept {
  if (auto* const session = find(httpd_req_to_sockfd(request)); session != nullptr) {
    session->body_consumed = true;
  }
}

esp_err_t finish_http_request(httpd_req_t* const request, const esp_err_t result) noexcept {
  auto* const session = find(httpd_req_to_sockfd(request));
  if (session == nullptr || !session->body_consumed || now_ms() >= session->deadline_ms ||
      result != ESP_OK) {
    return ESP_FAIL;  // SDK closes the session instead of attempting to purge attacker-controlled
                      // input.
  }
  session->deadline_ms = 0U;
  return ESP_OK;
}

}  // namespace enenra::web
