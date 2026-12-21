#include <array>
#include <atomic>
#include <cinttypes>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <iterator>
#include <string_view>

#include "enenra/web/http_authority.h"
#include "enenra/web/web_assets.h"
#include "esp_attr.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_random.h"
#include "http_transport.h"
#include "lwip/sockets.h"
#include "sdkconfig.h"
#include "web_status_http_internal.h"

namespace enenra::web {
namespace http_detail {

EXT_RAM_BSS_ATTR WebSnapshotStorage web_snapshot_storage;
TargetState target_state;

[[nodiscard]] esp_err_t begin_live_json(httpd_req_t* const request) noexcept {
  if (httpd_resp_set_type(request, "application/json; charset=utf-8") != ESP_OK ||
      httpd_resp_set_hdr(request, "Cache-Control", "no-store") != ESP_OK) {
    return ESP_FAIL;
  }
  return ESP_OK;
}

[[nodiscard]] esp_err_t send_temporarily_unavailable(httpd_req_t* const request) noexcept {
  constexpr std::string_view body{"Status snapshot temporarily unavailable"};
  if (httpd_resp_set_status(request, kHttpServiceUnavailable) != ESP_OK ||
      httpd_resp_set_type(request, "text/plain; charset=utf-8") != ESP_OK ||
      httpd_resp_set_hdr(request, "Retry-After", "1") != ESP_OK) {
    return ESP_FAIL;
  }
  return httpd_resp_send(request, body.data(), body.size());
}

[[nodiscard]] esp_err_t send_status_json(httpd_req_t* const request, const char* const status_line,
                                         const std::string_view status,
                                         const std::uint32_t retry_after_seconds) noexcept {
  std::array<char, 72> body{};
  const int body_size = std::snprintf(body.data(), body.size(), "{\"status\":\"%.*s\"}",
                                      static_cast<int>(status.size()), status.data());
  if (body_size <= 0 || static_cast<std::size_t>(body_size) >= body.size() ||
      httpd_resp_set_status(request, status_line) != ESP_OK ||
      httpd_resp_set_type(request, "application/json; charset=utf-8") != ESP_OK ||
      httpd_resp_set_hdr(request, "Cache-Control", "no-store") != ESP_OK) {
    return ESP_FAIL;
  }
  std::array<char, 12> retry_after{};
  if (retry_after_seconds != 0U) {
    const int retry_size =
        std::snprintf(retry_after.data(), retry_after.size(), "%" PRIu32, retry_after_seconds);
    if (retry_size <= 0 || static_cast<std::size_t>(retry_size) >= retry_after.size() ||
        httpd_resp_set_hdr(request, "Retry-After", retry_after.data()) != ESP_OK) {
      return ESP_FAIL;
    }
  }
  return httpd_resp_send(request, body.data(), static_cast<ssize_t>(body_size));
}

[[nodiscard]] bool response_chunk(void* const context, const std::string_view chunk) noexcept {
  return httpd_resp_send_chunk(static_cast<httpd_req_t*>(context), chunk.data(),
                               static_cast<ssize_t>(chunk.size())) == ESP_OK;
}

namespace {

constexpr char kHttpFound[] = "302 Found";
constexpr std::size_t kMaximumExternalSnapshotBytes = 27U * 1'024U;
constexpr std::uint16_t kRouteCount = 28U + kWebAssetCount;
static_assert(CONFIG_LWIP_MAX_SOCKETS >= 12, "lwIP must cover the shared HTTP and service sockets");
static_assert(sizeof(WebSnapshotStorage) <= kMaximumExternalSnapshotBytes,
              "The Web status adapter exceeded its fixed PSRAM snapshot bound");

[[nodiscard]] esp_err_t redirect_to_device(httpd_req_t* const request, const char* const address,
                                           const std::uint16_t port) noexcept {
  std::array<char, 64> location{};
  if (request->method != HTTP_GET || request->content_len != 0U) {
    return ESP_FAIL;
  }
  const int size = std::snprintf(location.data(), location.size(), "http://%s:%u/", address,
                                 static_cast<unsigned>(port));
  if (size <= 0 || static_cast<std::size_t>(size) >= location.size()) {
    return ESP_FAIL;
  }
  constexpr std::string_view body{
      "<!doctype html><meta charset=utf-8><title>Enenra</title>"
      "<p><a href=\"/\">Open Enenra</a></p>"};
  if (httpd_resp_set_status(request, kHttpFound) != ESP_OK ||
      httpd_resp_set_hdr(request, "Location", location.data()) != ESP_OK ||
      httpd_resp_set_hdr(request, "Cache-Control", "no-store, max-age=0") != ESP_OK ||
      httpd_resp_set_hdr(request, "Pragma", "no-cache") != ESP_OK ||
      httpd_resp_set_type(request, "text/html; charset=utf-8") != ESP_OK) {
    return ESP_FAIL;
  }
  return httpd_resp_send(request, body.data(), body.size());
}

[[nodiscard]] bool receiving_interface(const char* const key, const std::uint32_t local_ipv4,
                                       esp_netif_ip_info_t& info) noexcept {
  auto* const netif = esp_netif_get_handle_from_ifkey(key);
  return esp_netif_is_netif_up(netif) && esp_netif_get_ip_info(netif, &info) == ESP_OK &&
         ntohl(info.ip.addr) == local_ipv4;
}

[[nodiscard]] bool captive_ingress(const std::uint32_t local_ipv4) noexcept {
  esp_netif_ip_info_t info{};
  return receiving_interface("WIFI_AP_DEF", local_ipv4, info);
}

[[nodiscard]] esp_err_t captive_fallback_handler(httpd_req_t* const request,
                                                 const httpd_err_code_t error) noexcept {
  begin_http_request(request);
  esp_err_t result = ESP_FAIL;
  if (std::string_view{request->uri}.starts_with("/api/")) {
    result = send_status_json(request, kHttpForbidden, kStatusRequestRejected);
  } else if (error == HTTPD_404_NOT_FOUND) {
    std::array<char, INET_ADDRSTRLEN> address{};
    HttpSocketEndpoint endpoint{};
    result = local_http_authority(request, address, endpoint) && captive_ingress(endpoint.ipv4)
                 ? redirect_to_device(request, address.data(), endpoint.port)
                 : httpd_resp_send_404(request);
  }
  return finish_http_request(request, result);
}

[[nodiscard]] esp_err_t asset_handler(httpd_req_t* const request) noexcept {
  for (const EmbeddedWebAsset& asset : embedded_web_assets()) {
    if (asset.route != std::string_view{request->uri}) {
      continue;
    }
    if (asset.etag != nullptr) {
      if (httpd_resp_set_hdr(request, "Cache-Control", "no-cache") != ESP_OK ||
          httpd_resp_set_hdr(request, "ETag", asset.etag) != ESP_OK) {
        return ESP_FAIL;
      }
      std::array<char, 96> buffer{};
      std::string_view value;
      bool present = false;
      if (capture_header(request, "If-None-Match", buffer, value, present) && present &&
          (value == asset.etag || value == "*")) {
        if (httpd_resp_set_status(request, "304 Not Modified") != ESP_OK) {
          return ESP_FAIL;
        }
        return httpd_resp_send(request, nullptr, 0U);
      }
    } else if (httpd_resp_set_hdr(request, "Cache-Control",
                                  "public, max-age=31536000, immutable") != ESP_OK) {
      return ESP_FAIL;
    }
    if (httpd_resp_set_type(request, asset.content_type) != ESP_OK ||
        httpd_resp_set_hdr(request, "Content-Encoding", "gzip") != ESP_OK ||
        httpd_resp_set_hdr(
            request, "Content-Security-Policy",
            "default-src 'self'; connect-src 'self' https://geocoding-api.open-meteo.com; "
            "img-src 'self' data:; style-src 'self'; script-src 'self'; object-src 'none'; "
            "base-uri 'none'; frame-ancestors 'none'") != ESP_OK ||
        httpd_resp_set_hdr(request, "Referrer-Policy", "no-referrer") != ESP_OK ||
        httpd_resp_set_hdr(request, "X-Content-Type-Options", "nosniff") != ESP_OK) {
      return ESP_FAIL;
    }
    return httpd_resp_send(request, reinterpret_cast<const char*>(asset.body.data()),
                           static_cast<ssize_t>(asset.body.size()));
  }
  return httpd_resp_send_404(request);
}

[[nodiscard]] bool ensure_mutexes(TargetState& state) noexcept {
  if (state.station_mutex == nullptr) {
    state.station_mutex = xSemaphoreCreateMutexStatic(&state.station_mutex_storage);
  }
  if (state.history_mutex == nullptr) {
    state.history_mutex = xSemaphoreCreateMutexStatic(&state.history_mutex_storage);
  }
  if (state.configuration_mutex == nullptr) {
    state.configuration_mutex = xSemaphoreCreateMutexStatic(&state.configuration_mutex_storage);
  }
  if (state.system_health_mutex == nullptr) {
    state.system_health_mutex = xSemaphoreCreateMutexStatic(&state.system_health_mutex_storage);
  }
  if (state.weather_mutex == nullptr) {
    state.weather_mutex = xSemaphoreCreateMutexStatic(&state.weather_mutex_storage);
  }
  if (state.significant_events_mutex == nullptr) {
    state.significant_events_mutex =
        xSemaphoreCreateMutexStatic(&state.significant_events_mutex_storage);
  }
  if (state.network_configuration_mutex == nullptr) {
    state.network_configuration_mutex =
        xSemaphoreCreateMutexStatic(&state.network_configuration_mutex_storage);
  }
  if (state.inventory_control_mutex == nullptr) {
    state.inventory_control_mutex =
        xSemaphoreCreateMutexStatic(&state.inventory_control_mutex_storage);
  }
  if (state.maintenance_mutex == nullptr) {
    state.maintenance_mutex = xSemaphoreCreateMutexStatic(&state.maintenance_mutex_storage);
  }
  if (state.manual_time_mutex == nullptr) {
    state.manual_time_mutex = xSemaphoreCreateMutexStatic(&state.manual_time_mutex_storage);
  }
  return state.station_mutex != nullptr && state.history_mutex != nullptr &&
         state.configuration_mutex != nullptr && state.system_health_mutex != nullptr &&
         state.weather_mutex != nullptr && state.significant_events_mutex != nullptr &&
         state.network_configuration_mutex != nullptr && state.inventory_control_mutex != nullptr &&
         state.maintenance_mutex != nullptr && state.manual_time_mutex != nullptr;
}

[[nodiscard]] bool start_http_transport(TargetState& state, history::TrendHistoryService& history,
                                        core::SignificantEventRing& significant_events,
                                        auth::OwnerCredentialService& owner_credentials,
                                        const core::ConfigurationRegistry& registry,
                                        const core::ConfigurationSnapshot* const snapshot,
                                        const core::SystemHealthSnapshot& system_health,
                                        const time::WallClockSnapshot& system_time,
                                        const weather::WeatherSnapshot& weather_snapshot,
                                        const mqtt::PublisherDiagnostics& mqtt_snapshot,
                                        const network::NetworkDiagnosticsSnapshot& network_snapshot,
                                        const network::DeviceNetworkNames& network_names) noexcept {
  state.history = &history;
  state.significant_events = &significant_events;
  state.owner_credentials = &owner_credentials;
  state.configuration_registry = &registry;
  state.authentication_revision = 0U;
  state.has_configuration = snapshot != nullptr;
  if (snapshot != nullptr) {
    state.latest_configuration = *snapshot;
  }
  state.snapshots->latest_system_health = system_health;
  state.snapshots->latest_system_time = system_time;
  state.snapshots->latest_weather = weather_snapshot;
  state.snapshots->latest_mqtt = mqtt_snapshot;
  state.snapshots->latest_network = network_snapshot;
  state.network_names = network_names;
  httpd_config_t configuration = HTTPD_DEFAULT_CONFIG();
  // DEC-175: do not let Web parsing/authorization float onto the station/GUI core.
  configuration.core_id = 0;
  configuration.task_priority = 5U;
  configuration.max_open_sockets = 6U;
  configuration.max_uri_handlers = kRouteCount;
  configuration.stack_size = kWebTaskStackBytes;
  configuration.recv_wait_timeout = 5U;
  configuration.send_wait_timeout = 5U;
  configure_http_transport(configuration);
  // Browsers keep several HTTP/1.1 sessions open. A station-profile trial invalidates those TCP
  // sessions when the STA address disappears, but the server cannot always observe every dead peer
  // before the accepted profile reconnects. Let the pinned ESP-IDF server evict the
  // least-recently-used session when all six bounded slots are occupied. The restored LAN path can
  // then accept a fresh request.
  configuration.lru_purge_enable = true;
  if (httpd_start(&state.server, &configuration) == ESP_OK) {
    return true;
  }
  state.server = nullptr;
  state.history = nullptr;
  state.significant_events = nullptr;
  state.owner_credentials = nullptr;
  state.configuration_registry = nullptr;
  state.has_configuration = false;
  return false;
}

struct RouteBinding {
  TargetState* state{};
  esp_err_t (*handler)(httpd_req_t*){};
};
std::array<RouteBinding, kRouteCount> route_bindings{};

[[nodiscard]] esp_err_t dispatch_route(RouteBinding& binding, httpd_req_t* const request) noexcept {
  std::array<char, INET_ADDRSTRLEN> address{};
  HttpSocketEndpoint endpoint{};
  if (!local_http_authority(request, address, endpoint)) {
    return send_status_json(request, kHttpForbidden, kStatusRequestRejected);
  }
  std::string_view host;
  bool present = false;
  const bool host_available =
      capture_header(request, "Host", binding.state->host_header, host, present) && present;
  const bool known =
      host_available &&
      device_http_authority(host, {.hostname = binding.state->network_names.hostname.view(),
                                   .local_ipv4 = address.data(),
                                   .port = endpoint.port});
  if (!known) {
    if (captive_ingress(endpoint.ipv4)) {
      return std::string_view{request->uri}.starts_with("/api/")
                 ? send_status_json(request, kHttpForbidden, kStatusRequestRejected)
                 : redirect_to_device(request, address.data(), endpoint.port);
    }

    esp_netif_ip_info_t station{};
    if (!host_available || !receiving_interface("WIFI_STA_DEF", endpoint.ipv4, station) ||
        !forwarded_http_authority(host, endpoint.ipv4, ntohl(station.netmask.addr),
                                  http_peer_ipv4(request))) {
      return send_status_json(request, kHttpForbidden, kStatusRequestRejected);
    }
  }
  return request->method != HTTP_GET || request->content_len == 0U ? binding.handler(request)
                                                                   : ESP_FAIL;
}

[[nodiscard]] esp_err_t bounded_route(httpd_req_t* const request) noexcept {
  auto* const binding = static_cast<RouteBinding*>(request->user_ctx);
  begin_http_request(request);
  request->user_ctx = binding->state;
  const esp_err_t result = dispatch_route(*binding, request);
  request->user_ctx = binding;
  return finish_http_request(request, result);
}

[[nodiscard]] bool register_routes(TargetState& state) noexcept {
  const httpd_uri_t routes[]{
      {.uri = "/api/station", .method = HTTP_GET, .handler = station_handler, .user_ctx = &state},
      {.uri = "/api/diagnostics/overview",
       .method = HTTP_GET,
       .handler = diagnostics_overview_handler,
       .user_ctx = &state},
      {.uri = "/api/history", .method = HTTP_GET, .handler = history_handler, .user_ctx = &state},
      {.uri = "/api/weather", .method = HTTP_GET, .handler = weather_handler, .user_ctx = &state},
      {.uri = "/api/config",
       .method = HTTP_GET,
       .handler = configuration_handler,
       .user_ctx = &state},
      {.uri = "/api/config",
       .method = HTTP_PATCH,
       .handler = configuration_mutation_handler,
       .user_ctx = &state},
      {.uri = "/api/configuration-operation",
       .method = HTTP_GET,
       .handler = configuration_mutation_operation_handler,
       .user_ctx = &state},
      {.uri = "/api/owner-password/create",
       .method = HTTP_POST,
       .handler = owner_password_create_handler,
       .user_ctx = &state},
      {.uri = "/api/owner-password/replace",
       .method = HTTP_POST,
       .handler = owner_password_replace_handler,
       .user_ctx = &state},
      {.uri = "/api/network/credentials",
       .method = HTTP_POST,
       .handler = network_credentials_submit_handler,
       .user_ctx = &state},
      {.uri = "/api/network/profile",
       .method = HTTP_POST,
       .handler = network_profile_submit_handler,
       .user_ctx = &state},
      {.uri = "/api/network/configuration-operation",
       .method = HTTP_GET,
       .handler = network_configuration_operation_handler,
       .user_ctx = &state},
      {.uri = "/api/diagnostics/system",
       .method = HTTP_GET,
       .handler = system_health_handler,
       .user_ctx = &state},
      {.uri = "/api/diagnostics/platform",
       .method = HTTP_GET,
       .handler = platform_diagnostics_handler,
       .user_ctx = &state},
      {.uri = "/api/diagnostics/network",
       .method = HTTP_GET,
       .handler = network_diagnostics_handler,
       .user_ctx = &state},
      {.uri = "/api/diagnostics/time",
       .method = HTTP_GET,
       .handler = system_time_handler,
       .user_ctx = &state},
      {.uri = "/api/time-zones",
       .method = HTTP_GET,
       .handler = time_zone_catalog_handler,
       .user_ctx = &state},
      {.uri = "/api/time/synchronize",
       .method = HTTP_POST,
       .handler = manual_time_synchronize_handler,
       .user_ctx = &state},
      {.uri = "/api/time/synchronization-operation",
       .method = HTTP_GET,
       .handler = manual_time_operation_handler,
       .user_ctx = &state},
      {.uri = "/api/diagnostics/driver-inputs",
       .method = HTTP_GET,
       .handler = driver_input_diagnostics_handler,
       .user_ctx = &state},
      {.uri = "/api/diagnostics/inventory",
       .method = HTTP_GET,
       .handler = inventory_diagnostics_handler,
       .user_ctx = &state},
      {.uri = "/api/inventory/rescan",
       .method = HTTP_POST,
       .handler = inventory_rescan_handler,
       .user_ctx = &state},
      {.uri = "/api/inventory/accept",
       .method = HTTP_POST,
       .handler = inventory_accept_handler,
       .user_ctx = &state},
      {.uri = "/api/inventory/reject",
       .method = HTTP_POST,
       .handler = inventory_reject_handler,
       .user_ctx = &state},
      {.uri = "/api/inventory/control-operation",
       .method = HTTP_GET,
       .handler = inventory_control_operation_handler,
       .user_ctx = &state},
      {.uri = "/api/diagnostics/maintenance",
       .method = HTTP_GET,
       .handler = maintenance_diagnostics_handler,
       .user_ctx = &state},
      {.uri = "/api/maintenance/execute",
       .method = HTTP_POST,
       .handler = maintenance_execute_handler,
       .user_ctx = &state},
      {.uri = "/api/diagnostics/events",
       .method = HTTP_GET,
       .handler = significant_events_handler,
       .user_ctx = &state},
  };
  static_assert(std::size(routes) + kWebAssetCount == kRouteCount);
  std::size_t index = 0U;
  const auto bind_route = [&](httpd_uri_t route) noexcept {
    route_bindings[index] = {.state = &state, .handler = route.handler};
    route.user_ctx = &route_bindings[index];
    route.handler = bounded_route;
    ++index;
    return httpd_register_uri_handler(state.server, &route) == ESP_OK;
  };
  for (const EmbeddedWebAsset& asset : embedded_web_assets()) {
    if (!bind_route({.uri = asset.route,
                     .method = HTTP_GET,
                     .handler = asset_handler,
                     .user_ctx = &state})) {
      return false;
    }
  }
  for (const httpd_uri_t& route : routes) {
    if (!bind_route(route)) {
      return false;
    }
  }
  return httpd_register_err_handler(state.server, HTTPD_404_NOT_FOUND, captive_fallback_handler) ==
         ESP_OK;
}

void log_server_started() noexcept {
  ESP_LOGI(
      kLogTag,
      "event=web_status.started connections=6 routes=%u captive_fallback=redirect mutations=10",
      static_cast<unsigned>(kRouteCount));
}

}  // namespace

}  // namespace http_detail

using http_detail::target_state;

bool start_status_server(history::TrendHistoryService& history,
                         core::SignificantEventRing& significant_events,
                         auth::OwnerCredentialService& owner_credentials,
                         const core::ConfigurationRegistry& registry,
                         const core::ConfigurationSnapshot* const configuration,
                         const core::SystemHealthSnapshot& system_health,
                         const time::WallClockSnapshot& system_time,
                         const weather::WeatherSnapshot& weather_snapshot,
                         const mqtt::PublisherDiagnostics& mqtt_snapshot,
                         const network::NetworkDiagnosticsSnapshot& network_snapshot,
                         const network::DeviceNetworkNames& network_names) noexcept {
  if (target_state.server != nullptr) {
    return target_state.history == &history &&
           target_state.significant_events == &significant_events &&
           target_state.owner_credentials == &owner_credentials &&
           target_state.configuration_registry == &registry;
  }
  esp_fill_random(&target_state.boot_id, sizeof(target_state.boot_id));
  if (!http_detail::ensure_mutexes(target_state) ||
      !http_detail::start_http_transport(target_state, history, significant_events,
                                         owner_credentials, registry, configuration, system_health,
                                         system_time, weather_snapshot, mqtt_snapshot,
                                         network_snapshot, network_names)) {
    return false;
  }
  if (!http_detail::register_routes(target_state)) {
    stop_status_server();
    return false;
  }
  http_detail::log_server_started();
  return true;
}

void stop_status_server() noexcept {
  if (target_state.server != nullptr) {
    static_cast<void>(httpd_stop(target_state.server));
    target_state.server = nullptr;
  }
  target_state.history = nullptr;
  target_state.significant_events = nullptr;
  target_state.owner_credentials = nullptr;
  target_state.configuration_registry = nullptr;
  target_state.authentication_revision = 0U;
  target_state.has_driver_input_diagnostics = false;
  target_state.has_inventory_diagnostics = false;
  target_state.has_maintenance_diagnostics = false;
  target_state.has_configuration = false;
  target_state.configuration_mutation_mailbox = {};
  target_state.network_configuration_mailbox = {};
  target_state.pending_network_start_id = 0U;
  target_state.inventory_control_mailbox = {};
  target_state.pending_inventory_result_id = 0U;
  target_state.maintenance_mailbox = {};
  target_state.pending_maintenance_admission.reset();
  target_state.pending_maintenance_progress.reset();
  target_state.manual_time_mailbox = {};
  target_state.pending_manual_time_result.reset();
  target_state.network_names = {};
}

bool status_server_running() noexcept { return target_state.server != nullptr; }

LocalRecovery service_local_recovery(auth::OwnerCredentialService& credentials,
                                     const bool requested) noexcept {
  // While running, the HTTP task alone reads or changes the live verifier. Queue
  // one operation alongside those transactions, never a concurrent NVS erase.
  static std::atomic<LocalRecovery> result{LocalRecovery::idle};
  static core::MonotonicTimeMs deadline{};
  auto current = result.load();
  // Allow one six-session batch at five seconds per request plus dispatch time.
  // Never reuse a cancelled slot until the old callback has acknowledged it.
  if (current == LocalRecovery::pending && http_detail::monotonic_ms() >= deadline &&
      result.compare_exchange_strong(current, LocalRecovery::expired)) {
    return LocalRecovery::failed;
  }
  if (current == LocalRecovery::expired) {
    return requested ? LocalRecovery::failed : LocalRecovery::idle;
  }
  if (current == LocalRecovery::succeeded || current == LocalRecovery::failed) {
    result.store(LocalRecovery::idle);
    return current;
  }
  if (!requested || current != LocalRecovery::idle) {
    return current;
  }
  if (!status_server_running()) {
    return credentials.erase_for_local_recovery().status == auth::OwnerCredentialOperationStatus::ok
               ? LocalRecovery::succeeded
               : LocalRecovery::failed;
  }
  deadline = core::monotonic_deadline_after(http_detail::monotonic_ms(), 35'000U);
  result.store(LocalRecovery::pending);
  const auto recover = [](void*) {
    auto expected = LocalRecovery::pending;
    if (!result.compare_exchange_strong(expected, LocalRecovery::executing)) {
      if (expected == LocalRecovery::expired) {
        result.store(LocalRecovery::idle);
      }
      return;
    }
    if (http_detail::monotonic_ms() >= deadline || target_state.owner_credentials == nullptr) {
      result.store(LocalRecovery::failed);
      return;
    }
    const auto erased = target_state.owner_credentials->erase_for_local_recovery();
    // An uncertain erase also changes authority, to failed_closed.
    ++target_state.authentication_revision;
    result.store(erased.status == auth::OwnerCredentialOperationStatus::ok
                     ? LocalRecovery::succeeded
                     : LocalRecovery::failed);
  };
  if (httpd_queue_work(target_state.server, recover, nullptr) != ESP_OK) {
    result.store(LocalRecovery::idle);
    return LocalRecovery::failed;
  }
  return LocalRecovery::pending;
}

}  // namespace enenra::web
