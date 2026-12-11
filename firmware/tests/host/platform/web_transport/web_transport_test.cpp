#include <arpa/inet.h>
#include <doctest/doctest.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

#include <array>
#include <cstdint>
#include <string_view>

#include "http_transport.h"

namespace {
std::int64_t clock_us{};
httpd_recv_func_t receiver{};
httpd_send_func_t sender{};

struct Connection {
  httpd_config_t configuration{};
  std::array<int, 2> sockets{{-1, -1}};
  httpd_req_t request{};
  Connection() {
    CHECK_EQ(socketpair(AF_UNIX, SOCK_STREAM, 0, sockets.data()), 0);
    enenra::web::configure_http_transport(configuration);
    CHECK_EQ(configuration.open_fn(nullptr, sockets[0]), ESP_OK);
    request.socket = sockets[0];
  }
  ~Connection() {
    configuration.close_fn(nullptr, sockets[0]);
    close(sockets[1]);
  }
  void byte() const { CHECK_EQ(send(sockets[1], "x", 1, 0), 1); }
};
}  // namespace

std::int64_t esp_timer_get_time() { return clock_us; }
int httpd_req_to_sockfd(httpd_req_t* request) { return request->socket; }
esp_err_t httpd_sess_set_recv_override(httpd_handle_t, int, httpd_recv_func_t callback) {
  receiver = callback;
  return ESP_OK;
}
esp_err_t httpd_sess_set_send_override(httpd_handle_t, int, httpd_send_func_t callback) {
  sender = callback;
  return ESP_OK;
}

TEST_CASE("SEC-001 WEB-006 progressing header/body reads do not renew the total budget") {
  clock_us = 1'000'000;
  Connection connection;
  char byte{};
  connection.byte();
  CHECK_EQ(receiver(nullptr, connection.sockets[0], &byte, 1, 0), 1);
  clock_us += 4'000'000;
  connection.byte();
  CHECK_EQ(receiver(nullptr, connection.sockets[0], &byte, 1, 0), 1);
  enenra::web::begin_http_request(
      &connection.request);  // Header parsing must not restart the budget.
  clock_us += 1'000'000;
  connection.byte();
  CHECK_EQ(receiver(nullptr, connection.sockets[0], &byte, 1, 0), HTTPD_SOCK_ERR_TIMEOUT);
  CHECK_EQ(enenra::web::finish_http_request(&connection.request, ESP_OK), ESP_FAIL);
}

TEST_CASE("SEC-001 rejected unread body closes instead of triggering SDK discard") {
  clock_us = 10'000'000;
  Connection connection;
  connection.request.content_len = 10'000U;
  enenra::web::begin_http_request(&connection.request);
  CHECK_EQ(enenra::web::finish_http_request(&connection.request, ESP_OK), ESP_FAIL);
}

TEST_CASE("WEB-006 completed request allows the next keepalive request its own bounded budget") {
  clock_us = 20'000'000;
  Connection connection;
  connection.request.content_len = 4U;
  enenra::web::begin_http_request(&connection.request);
  enenra::web::mark_http_body_consumed(&connection.request);
  CHECK_EQ(enenra::web::finish_http_request(&connection.request, ESP_OK), ESP_OK);
  clock_us += 100'000'000;
  connection.request.content_len = 0U;
  enenra::web::begin_http_request(&connection.request);
  CHECK_EQ(sender(nullptr, connection.sockets[0], "ok", 2, 0), 2);
  clock_us += 5'000'000;
  CHECK_EQ(sender(nullptr, connection.sockets[0], "late", 4, 0), HTTPD_SOCK_ERR_TIMEOUT);
  CHECK_EQ(enenra::web::finish_http_request(&connection.request, ESP_OK), ESP_FAIL);
}

TEST_CASE("SEC-008 IPv4 on the SDK-style dual-stack listener retains its canonical authority") {
  const int socket_fd = socket(AF_INET6, SOCK_STREAM, 0);
  CHECK(socket_fd >= 0);
  if (socket_fd < 0) return;
  const int dual_stack = 0;
  CHECK_EQ(setsockopt(socket_fd, IPPROTO_IPV6, IPV6_V6ONLY, &dual_stack, sizeof(dual_stack)), 0);
  sockaddr_in6 endpoint{};
  endpoint.sin6_family = AF_INET6;
  CHECK_EQ(inet_pton(AF_INET6, "::ffff:127.0.0.1", &endpoint.sin6_addr), 1);
  CHECK_EQ(bind(socket_fd, reinterpret_cast<sockaddr*>(&endpoint), sizeof(endpoint)), 0);
  socklen_t endpoint_size = sizeof(endpoint);
  CHECK_EQ(getsockname(socket_fd, reinterpret_cast<sockaddr*>(&endpoint), &endpoint_size), 0);
  CHECK_EQ(listen(socket_fd, 1), 0);
  const int client_fd = socket(AF_INET6, SOCK_STREAM, 0);
  CHECK(client_fd >= 0);
  if (client_fd < 0 ||
      connect(client_fd, reinterpret_cast<sockaddr*>(&endpoint), endpoint_size) != 0) {
    CHECK(false);
    if (client_fd >= 0) close(client_fd);
    close(socket_fd);
    return;
  }
  const int server_fd = accept(socket_fd, nullptr, nullptr);
  httpd_req_t request{.socket = server_fd};
  std::array<char, INET_ADDRSTRLEN> address{};
  enenra::web::HttpSocketEndpoint local{};
  CHECK(enenra::web::local_http_authority(&request, address, local));
  CHECK_EQ(std::string_view{address.data()}, "127.0.0.1");
  CHECK_EQ(local.ipv4, 0x7F00'0001U);
  CHECK_EQ(local.port, ntohs(endpoint.sin6_port));
  CHECK_EQ(enenra::web::http_peer_ipv4(&request), 0x7F00'0001U);
  if (server_fd >= 0) close(server_fd);
  close(client_fd);
  close(socket_fd);
}
