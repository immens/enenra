#pragma once
/// @file
/// @brief Minimal SDK transport seam for host testing the actual target session-budget
/// implementation.
#include <cstddef>
using esp_err_t = int;
using httpd_handle_t = void*;
inline constexpr int ESP_OK = 0;
inline constexpr int ESP_FAIL = -1;
inline constexpr int HTTPD_SOCK_ERR_FAIL = -1;
inline constexpr int HTTPD_SOCK_ERR_TIMEOUT = -3;
using httpd_recv_func_t = int (*)(httpd_handle_t, int, char*, std::size_t, int);
using httpd_send_func_t = int (*)(httpd_handle_t, int, const char*, std::size_t, int);
struct httpd_config_t {
  std::size_t max_open_sockets{};
  esp_err_t (*open_fn)(httpd_handle_t, int){};
  void (*close_fn)(httpd_handle_t, int){};
};
struct httpd_req_t {
  int socket{};
  std::size_t content_len{};
};
int httpd_req_to_sockfd(httpd_req_t* request);
esp_err_t httpd_sess_set_recv_override(httpd_handle_t server, int socket,
                                       httpd_recv_func_t callback);
esp_err_t httpd_sess_set_send_override(httpd_handle_t server, int socket,
                                       httpd_send_func_t callback);
