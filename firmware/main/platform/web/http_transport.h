#pragma once

/// @file
/// @brief Fixed-session whole-request transport deadlines for the private ESP-IDF HTTP server.

#include <cstdint>
#include <span>

#include "esp_http_server.h"

namespace enenra::web {

/// Installs native session hooks. Six static records; all calls run on the one HTTP task.
void configure_http_transport(httpd_config_t& configuration) noexcept;
/// Canonical IPv4 authority, including IPv4-mapped addresses from the SDK dual-stack listener.
[[nodiscard]] bool local_http_authority(httpd_req_t* request, std::span<char> address,
                                        std::uint16_t& port) noexcept;
void begin_http_request(httpd_req_t* request) noexcept;
void mark_http_body_consumed(httpd_req_t* request) noexcept;
/// Refuses SDK post-handler draining when a rejected request still owns an unread body.
[[nodiscard]] esp_err_t finish_http_request(httpd_req_t* request, esp_err_t result) noexcept;

}  // namespace enenra::web
