#include <algorithm>
#include <array>
#include <atomic>
#include <charconv>
#include <cinttypes>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <optional>
#include <span>
#include <string_view>
#include <utility>

#include "enenra/platform/platform_diagnostics.h"
#include "enenra/web/ambient_light_api.h"
#include "enenra/web/configuration_api.h"
#include "enenra/web/diagnostics_overview_api.h"
#include "enenra/web/driver_input_diagnostics_api.h"
#include "enenra/web/http_authority.h"
#include "enenra/web/inventory_control_api.h"
#include "enenra/web/inventory_diagnostics_api.h"
#include "enenra/web/maintenance_api.h"
#include "enenra/web/manual_time_api.h"
#include "enenra/web/mqtt_diagnostics_api.h"
#include "enenra/web/network_configuration_api.h"
#include "enenra/web/network_diagnostics_api.h"
#include "enenra/web/owner_password_api.h"
#include "enenra/web/platform_diagnostics_api.h"
#include "enenra/web/significant_events_api.h"
#include "enenra/web/status_api.h"
#include "enenra/web/status_runtime.h"
#include "enenra/web/system_health_api.h"
#include "enenra/web/system_time_api.h"
#include "enenra/web/weather_api.h"
#include "enenra/web/web_assets.h"
#include "esp_attr.h"
#include "esp_http_server.h"
#include "esp_log.h"
#include "esp_random.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "http_transport.h"
#include "lwip/sockets.h"
#include "sdkconfig.h"

namespace enenra::web {
namespace {

constexpr char kLogTag[] = "web_status";
constexpr char kHttpOk[] = "200 OK";
constexpr char kHttpAccepted[] = "202 Accepted";
constexpr char kHttpFound[] = "302 Found";
constexpr char kHttpNotModified[] = "304 Not Modified";
constexpr char kHttpBadRequest[] = "400 Bad Request";
constexpr char kHttpUnauthorized[] = "401 Unauthorized";
constexpr char kHttpForbidden[] = "403 Forbidden";
constexpr char kHttpMethodNotAllowed[] = "405 Method Not Allowed";
constexpr char kHttpConflict[] = "409 Conflict";
constexpr char kHttpPayloadTooLarge[] = "413 Payload Too Large";
constexpr char kHttpUnsupportedMediaType[] = "415 Unsupported Media Type";
constexpr char kHttpTooManyRequests[] = "429 Too Many Requests";
constexpr char kHttpServiceUnavailable[] = "503 Service Unavailable";
constexpr std::string_view kStatusRequestRejected{"request_rejected"};
constexpr std::string_view kStatusTemporarilyUnavailable{"temporarily_unavailable"};
constexpr std::string_view kStatusAuthenticationFailed{"authentication_failed"};
constexpr std::string_view kStatusTooManyRequests{"too_many_requests"};
constexpr std::string_view kStatusInvalidRequest{"invalid_request"};
constexpr std::string_view kStatusOperationInProgress{"operation_in_progress"};
constexpr std::size_t kMaximumEntityHeaderBytes = WebEntityTag::kCapacity;
constexpr std::size_t kMaximumContentTypeHeaderBytes = 64U;
constexpr std::size_t kMaximumRequestMarkerHeaderBytes = 8U;
constexpr std::size_t kMaximumHostHeaderBytes = 96U;
constexpr std::size_t kMaximumOriginHeaderBytes = 160U;
// Secrets, request-control state, and RTOS synchronization remain in internal SRAM. Large,
// reproducible Web projections are cold presentation data and have an explicit PSRAM owner.
constexpr std::size_t kMaximumInternalAdapterBytes = 28U * 1'024U;
// Includes the default profile's additional BMP58x inventory and diagnostics slot.
constexpr std::size_t kMaximumExternalSnapshotBytes = 25U * 1'024U;
constexpr std::uint32_t kWebTaskStackBytes = 6'144U;
constexpr std::uint16_t kRouteCount = 35U;
constexpr TickType_t kStationLockWaitTicks = 1U;
constexpr TickType_t kRequestLockWaitTicks = pdMS_TO_TICKS(10U);
constexpr std::size_t kMaximumHistoryQueryBytes = 64U;
constexpr std::size_t kResponseBatchBytes = 1'024U;
static_assert(kResponseBatchBytes % kWebJsonChunkBytes == 0U);
static_assert(CONFIG_LWIP_MAX_SOCKETS >= 12, "lwIP must cover the shared HTTP and service sockets");
constexpr std::size_t kMaximumMutationRequestBytes =
    std::max({kMaximumOwnerPasswordRequestBytes, kMaximumNetworkConfigurationRequestBytes,
              kMaximumConfigurationMutationRequestBytes, kMaximumInventoryControlRequestBytes,
              kMaximumMaintenanceRequestBytes, kMaximumManualTimeRequestBytes});

struct WebSnapshotStorage {
  core::StationSnapshot latest_station{};
  core::StationSnapshot request_station{};
  core::DriverInputDiagnosticsSnapshot latest_driver_input_diagnostics{};
  core::DriverInputDiagnosticsSnapshot request_driver_input_diagnostics{};
  core::InventoryDiagnosticsSnapshot latest_inventory_diagnostics{};
  core::InventoryDiagnosticsSnapshot request_inventory_diagnostics{};
  core::MaintenanceDiagnosticsSnapshot latest_maintenance_diagnostics{};
  core::MaintenanceDiagnosticsSnapshot request_maintenance_diagnostics{};
  core::SystemHealthSnapshot latest_system_health{};
  core::SystemHealthSnapshot request_system_health{};
  time::WallClockSnapshot latest_system_time{};
  time::WallClockSnapshot request_system_time{};
  weather::WeatherSnapshot latest_weather{};
  weather::WeatherSnapshot request_weather{};
  mqtt::PublisherDiagnostics latest_mqtt{};
  core::AmbientLightSnapshot latest_light{};
  mqtt::PublisherDiagnostics request_mqtt{};
  network::NetworkDiagnosticsSnapshot latest_network{};
  network::NetworkDiagnosticsSnapshot request_network{};
  core::StationLoopDiagnosticsSnapshot latest_station_loop{};
  core::StationLoopDiagnosticsSnapshot request_station_loop{};
  core::RecurringTaskDiagnosticsSnapshot latest_weather_worker{};
  core::RecurringTaskDiagnosticsSnapshot request_weather_worker{};
  core::RecurringTaskDiagnosticsSnapshot latest_mqtt_worker{};
  core::RecurringTaskDiagnosticsSnapshot request_mqtt_worker{};
};

EXT_RAM_BSS_ATTR WebSnapshotStorage web_snapshot_storage;
EXT_RAM_BSS_ATTR std::array<char, kResponseBatchBytes> response_buffer;
std::array<std::uint8_t, kMaximumMutationRequestBytes> mutation_body;

struct TargetState {
  WebSnapshotStorage* snapshots{&web_snapshot_storage};
  history::TrendHistoryService* history{};
  auth::OwnerCredentialService* owner_credentials{};
  httpd_handle_t server{};
  StaticSemaphore_t station_mutex_storage{};
  StaticSemaphore_t history_mutex_storage{};
  StaticSemaphore_t configuration_mutex_storage{};
  StaticSemaphore_t system_health_mutex_storage{};
  StaticSemaphore_t weather_mutex_storage{};
  StaticSemaphore_t significant_events_mutex_storage{};
  StaticSemaphore_t network_configuration_mutex_storage{};
  StaticSemaphore_t inventory_control_mutex_storage{};
  StaticSemaphore_t maintenance_mutex_storage{};
  StaticSemaphore_t manual_time_mutex_storage{};
  SemaphoreHandle_t station_mutex{};
  SemaphoreHandle_t history_mutex{};
  SemaphoreHandle_t configuration_mutex{};
  SemaphoreHandle_t system_health_mutex{};
  SemaphoreHandle_t weather_mutex{};
  SemaphoreHandle_t significant_events_mutex{};
  SemaphoreHandle_t network_configuration_mutex{};
  SemaphoreHandle_t inventory_control_mutex{};
  SemaphoreHandle_t maintenance_mutex{};
  SemaphoreHandle_t manual_time_mutex{};
  const core::ConfigurationRegistry* configuration_registry{};
  core::SignificantEventRing* significant_events{};
  core::ConfigurationSnapshot latest_configuration{};
  core::ConfigurationSnapshot request_configuration{};
  ConfigurationMutationMailbox configuration_mutation_mailbox{};
  ParsedConfigurationMutationRequest parsed_configuration_mutation{};
  ConfigurationMutationSubmissionSnapshot request_configuration_mutation{};
  NetworkConfigurationMailbox network_configuration_mailbox{};
  // Station-owned until copied under the mailbox mutex.
  std::uint64_t pending_network_start_id{};
  network::NetworkConfigurationStartResult pending_network_start{};
  ParsedNetworkConfigurationRequest parsed_network_configuration{};
  network::StationNetworkConfiguration merged_network_configuration{};
  NetworkConfigurationSubmissionSnapshot request_network_configuration{};
  InventoryControlMailbox inventory_control_mailbox{};
  std::uint64_t pending_inventory_result_id{};
  InventoryControlExecutionStatus pending_inventory_result{};
  InventoryControlSubmissionSnapshot request_inventory_control{};
  MaintenanceMailbox maintenance_mailbox{};
  MaintenanceSubmissionSnapshot request_maintenance{};
  ManualTimeMailbox manual_time_mailbox{};
  ManualTimeSubmissionSnapshot request_manual_time{};
  network::DeviceNetworkNames network_names{};
  std::array<char, kMaximumContentTypeHeaderBytes> content_type_header{};
  std::array<char, kMaximumRequestMarkerHeaderBytes> request_marker_header{};
  std::array<char, kMaximumHostHeaderBytes> host_header{};
  std::array<char, kMaximumOriginHeaderBytes> origin_header{};
  std::uint64_t authentication_revision{};
  std::uint64_t boot_id{};
  bool has_station{};
  bool has_driver_input_diagnostics{};
  bool has_inventory_diagnostics{};
  std::atomic<bool> inventory_control_available;
  bool has_maintenance_diagnostics{};
  bool has_configuration{};
};

static_assert(sizeof(TargetState) + sizeof(mutation_body) <= kMaximumInternalAdapterBytes,
              "The Web status adapter exceeded its fixed internal-SRAM bound");
static_assert(sizeof(WebSnapshotStorage) <= kMaximumExternalSnapshotBytes,
              "The Web status adapter exceeded its fixed PSRAM snapshot bound");

struct HistoryRequestContext {
  TargetState* state{};
  history::TrendHistorySnapshot snapshot{};
};

struct SignificantEventRequestContext {
  TargetState* state{};
  core::SignificantEventRingSnapshot snapshot{};
};

struct MaintenanceCopyAvailability {
  std::optional<core::MonotonicTimeMs> station_copied_ms;
  bool diagnostics{};
  bool station{};
};

struct StationCopyAvailability {
  bool station{};
};

TargetState target_state;

class PlaintextBodyScope final {
 public:
  PlaintextBodyScope(auth::OwnerCredentialService& service,
                     const std::span<std::uint8_t> body) noexcept
      : service_(&service), body_(body) {}
  ~PlaintextBodyScope() { service_->scrub_plaintext(body_); }

  PlaintextBodyScope(const PlaintextBodyScope&) noexcept = delete;
  PlaintextBodyScope& operator=(const PlaintextBodyScope&) noexcept = delete;

 private:
  auth::OwnerCredentialService* service_{};
  std::span<std::uint8_t> body_;
};

class NetworkRequestScope final {
 public:
  explicit NetworkRequestScope(TargetState& state) noexcept : state_(&state) {}
  ~NetworkRequestScope() {
    state_->parsed_network_configuration = {};
    state_->merged_network_configuration = {};
  }

  NetworkRequestScope(const NetworkRequestScope&) noexcept = delete;
  NetworkRequestScope& operator=(const NetworkRequestScope&) noexcept = delete;

 private:
  TargetState* state_{};
};

class ConfigurationRequestScope final {
 public:
  explicit ConfigurationRequestScope(TargetState& state) noexcept : state_(&state) {}
  ~ConfigurationRequestScope() { state_->parsed_configuration_mutation = {}; }

  ConfigurationRequestScope(const ConfigurationRequestScope&) noexcept = delete;
  ConfigurationRequestScope& operator=(const ConfigurationRequestScope&) noexcept = delete;

 private:
  TargetState* state_{};
};

struct CapturedMutationHeaders {
  std::string_view content_type;
  std::string_view request_marker;
  std::optional<std::string_view> host;
  std::optional<std::string_view> origin;
};

[[nodiscard]] core::MonotonicTimeMs monotonic_ms() noexcept {
  return static_cast<core::MonotonicTimeMs>(esp_timer_get_time() / 1'000);
}

[[nodiscard]] bool take(const SemaphoreHandle_t mutex, const TickType_t wait_ticks) noexcept {
  return mutex != nullptr && xSemaphoreTake(mutex, wait_ticks) == pdTRUE;
}

void give(const SemaphoreHandle_t mutex) noexcept {
  if (mutex != nullptr) {
    static_cast<void>(xSemaphoreGive(mutex));
  }
}

template <std::size_t Size>
[[nodiscard]] bool capture_header(httpd_req_t* const request, const char* const name,
                                  std::array<char, Size>& storage, std::string_view& output,
                                  bool& present) noexcept {
  const std::size_t length = httpd_req_get_hdr_value_len(request, name);
  present = length != 0U;
  output = {};
  if (!present) {
    return true;
  }
  if (length >= storage.size() ||
      httpd_req_get_hdr_value_str(request, name, storage.data(), storage.size()) != ESP_OK) {
    return false;
  }
  output = {storage.data(), length};
  return true;
}

[[nodiscard]] bool capture_mutation_headers(httpd_req_t* const request, TargetState& state,
                                            CapturedMutationHeaders& output) noexcept {
  bool content_type_present = false;
  bool request_marker_present = false;
  bool host_present = false;
  bool origin_present = false;
  std::string_view host;
  std::string_view origin;
  if (!capture_header(request, "Content-Type", state.content_type_header, output.content_type,
                      content_type_present) ||
      !capture_header(request, kMutationRequestHeaderName, state.request_marker_header,
                      output.request_marker, request_marker_present) ||
      !capture_header(request, "Host", state.host_header, host, host_present) ||
      !capture_header(request, "Origin", state.origin_header, origin, origin_present)) {
    return false;
  }
  if (!content_type_present) {
    output.content_type = {};
  }
  if (!request_marker_present) {
    output.request_marker = {};
  }
  output.host = host_present ? std::optional<std::string_view>{host} : std::nullopt;
  output.origin = origin_present ? std::optional<std::string_view>{origin} : std::nullopt;
  return true;
}

[[nodiscard]] bool request_matches(httpd_req_t* const request,
                                   const WebEntityTag& current) noexcept {
  const std::size_t length = httpd_req_get_hdr_value_len(request, "If-None-Match");
  if (length == 0U || length >= kMaximumEntityHeaderBytes) {
    return false;
  }
  std::array<char, kMaximumEntityHeaderBytes> value{};
  if (httpd_req_get_hdr_value_str(request, "If-None-Match", value.data(), value.size()) != ESP_OK) {
    return false;
  }
  return entity_tag_matches(std::string_view{value.data(), length}, current);
}

[[nodiscard]] esp_err_t begin_json(httpd_req_t* const request,
                                   const WebEntityTag& entity) noexcept {
  if (httpd_resp_set_type(request, "application/json; charset=utf-8") != ESP_OK ||
      httpd_resp_set_hdr(request, "Cache-Control", "no-cache") != ESP_OK ||
      httpd_resp_set_hdr(request, "ETag", entity.c_str()) != ESP_OK) {
    return ESP_FAIL;
  }
  return ESP_OK;
}

[[nodiscard]] esp_err_t begin_live_json(httpd_req_t* const request) noexcept {
  if (httpd_resp_set_type(request, "application/json; charset=utf-8") != ESP_OK ||
      httpd_resp_set_hdr(request, "Cache-Control", "no-store") != ESP_OK) {
    return ESP_FAIL;
  }
  return ESP_OK;
}

[[nodiscard]] esp_err_t send_not_modified(httpd_req_t* const request,
                                          const WebEntityTag& entity) noexcept {
  if (httpd_resp_set_status(request, kHttpNotModified) != ESP_OK ||
      httpd_resp_set_hdr(request, "ETag", entity.c_str()) != ESP_OK) {
    return ESP_FAIL;
  }
  return httpd_resp_send(request, nullptr, 0U);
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
                                         const std::uint32_t retry_after_seconds = 0U) noexcept {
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

[[nodiscard]] esp_err_t send_mutation_accepted(httpd_req_t* const request,
                                               const std::uint64_t request_id,
                                               const std::uint64_t client_request_id) noexcept {
  std::array<char, 144> body{};
  const int body_size = std::snprintf(body.data(), body.size(),
                                      "{\"status\":\"accepted\",\"request_id\":%" PRIu64
                                      ",\"client_request_id\":%" PRIu64 "}",
                                      request_id, client_request_id);
  if (body_size <= 0 || static_cast<std::size_t>(body_size) >= body.size() ||
      httpd_resp_set_status(request, kHttpAccepted) != ESP_OK ||
      httpd_resp_set_type(request, "application/json; charset=utf-8") != ESP_OK ||
      httpd_resp_set_hdr(request, "Cache-Control", "no-store") != ESP_OK) {
    return ESP_FAIL;
  }
  return httpd_resp_send(request, body.data(), static_cast<ssize_t>(body_size));
}

[[nodiscard]] esp_err_t send_guard_failure(httpd_req_t* const request,
                                           const WebMutationGuardStatus status,
                                           const char* const allowed_method) noexcept {
  switch (status) {
    case WebMutationGuardStatus::method_not_allowed:
      if (httpd_resp_set_hdr(request, "Allow", allowed_method) != ESP_OK) {
        return ESP_FAIL;
      }
      return send_status_json(request, kHttpMethodNotAllowed, kStatusRequestRejected);
    case WebMutationGuardStatus::unsupported_media_type:
      return send_status_json(request, kHttpUnsupportedMediaType, kStatusRequestRejected);
    case WebMutationGuardStatus::missing_request_header:
    case WebMutationGuardStatus::invalid_host:
    case WebMutationGuardStatus::cross_origin:
      return send_status_json(request, kHttpForbidden, kStatusRequestRejected);
    case WebMutationGuardStatus::ok:
      break;
  }
  return ESP_FAIL;
}

[[nodiscard]] esp_err_t send_authorization_failure(
    httpd_req_t* const request, const WebMutationAuthorizationResult result) noexcept {
  switch (result.status) {
    case WebMutationAuthorizationStatus::authorized:
      break;
    case WebMutationAuthorizationStatus::authentication_failed:
      return send_status_json(request, kHttpUnauthorized, kStatusAuthenticationFailed);
    case WebMutationAuthorizationStatus::too_many_requests:
      return send_status_json(request, kHttpTooManyRequests, kStatusTooManyRequests,
                              result.retry_after_seconds);
    case WebMutationAuthorizationStatus::temporarily_unavailable:
      return send_status_json(request, kHttpServiceUnavailable, kStatusTemporarilyUnavailable, 1U);
  }
  return ESP_FAIL;
}

[[nodiscard]] esp_err_t send_owner_password_result(httpd_req_t* const request,
                                                   const OwnerPasswordHttpResult result) noexcept {
  const std::string_view token = to_string(result.status);
  switch (result.status) {
    case OwnerPasswordHttpStatus::ok:
      return send_status_json(request, kHttpOk, token);
    case OwnerPasswordHttpStatus::bad_request:
      return send_status_json(request, kHttpBadRequest, token);
    case OwnerPasswordHttpStatus::authentication_failed:
      return send_status_json(request, kHttpUnauthorized, token);
    case OwnerPasswordHttpStatus::state_conflict:
      return send_status_json(request, kHttpConflict, token);
    case OwnerPasswordHttpStatus::too_many_requests:
      return send_status_json(request, kHttpTooManyRequests, token, result.retry_after_seconds);
    case OwnerPasswordHttpStatus::temporarily_unavailable:
      return send_status_json(request, kHttpServiceUnavailable, token, 1U);
  }
  return ESP_FAIL;
}

[[nodiscard]] constexpr std::string_view to_string(
    const OwnerPasswordTransaction transaction) noexcept {
  switch (transaction) {
    case OwnerPasswordTransaction::create:
      return "create";
    case OwnerPasswordTransaction::replace:
      return "replace";
  }
  return "invalid";
}

[[nodiscard]] constexpr std::string_view to_string(
    const network::NetworkConfigurationChange change) noexcept {
  switch (change) {
    case network::NetworkConfigurationChange::credentials:
      return "credentials";
    case network::NetworkConfigurationChange::profile:
      return "profile";
  }
  return "invalid";
}

[[nodiscard]] esp_err_t redirect_to_device(httpd_req_t* const request) noexcept {
  std::array<char, INET_ADDRSTRLEN> address{};
  std::array<char, 64> location{};
  std::uint16_t port{};
  if (request->method != HTTP_GET || request->content_len != 0U ||
      !local_http_authority(request, address, port)) {
    return ESP_FAIL;
  }
  const int size = std::snprintf(location.data(), location.size(), "http://%s:%u/", address.data(),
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

[[nodiscard]] esp_err_t captive_fallback_handler(httpd_req_t* const request,
                                                 const httpd_err_code_t error) noexcept {
  begin_http_request(request);
  esp_err_t result = ESP_FAIL;
  if (std::string_view{request->uri}.starts_with("/api/")) {
    result = send_status_json(request, kHttpForbidden, kStatusRequestRejected);
  } else if (error == HTTPD_404_NOT_FOUND) {
    result = redirect_to_device(request);
  }
  return finish_http_request(request, result);
}

[[nodiscard]] bool known_authority(TargetState& state, httpd_req_t* const request) noexcept {
  std::array<char, INET_ADDRSTRLEN> address{};
  std::uint16_t port{};
  std::string_view host;
  bool present = false;
  return local_http_authority(request, address, port) &&
         capture_header(request, "Host", state.host_header, host, present) && present &&
         device_http_authority(host, {.hostname = state.network_names.hostname.view(),
                                      .local_ipv4 = address.data(),
                                      .port = port});
}

[[nodiscard]] bool copy_station(TargetState& state, core::StationSnapshot& output,
                                StationCopyAvailability& availability) noexcept {
  if (!take(state.station_mutex, kRequestLockWaitTicks)) {
    return false;
  }
  availability.station = state.has_station;
  if (availability.station) {
    output = state.snapshots->latest_station;
  }
  give(state.station_mutex);
  return true;
}

[[nodiscard]] bool copy_driver_input_diagnostics(TargetState& state,
                                                 core::DriverInputDiagnosticsSnapshot& output,
                                                 bool& available) noexcept {
  if (!take(state.station_mutex, kRequestLockWaitTicks)) {
    return false;
  }
  available = state.has_driver_input_diagnostics;
  if (available) {
    output = state.snapshots->latest_driver_input_diagnostics;
  }
  give(state.station_mutex);
  return true;
}

[[nodiscard]] bool copy_inventory_diagnostics(TargetState& state,
                                              core::InventoryDiagnosticsSnapshot& output,
                                              bool& available) noexcept {
  if (!take(state.station_mutex, kRequestLockWaitTicks)) {
    return false;
  }
  available = state.has_inventory_diagnostics;
  if (available) {
    output = state.snapshots->latest_inventory_diagnostics;
  }
  give(state.station_mutex);
  return true;
}

[[nodiscard]] bool copy_maintenance_diagnostics(
    TargetState& state, core::MaintenanceDiagnosticsSnapshot& output,
    core::StationSnapshot& station, MaintenanceSubmissionSnapshot& submission,
    MaintenanceCopyAvailability& availability) noexcept {
  if (!take(state.station_mutex, kRequestLockWaitTicks)) {
    return false;
  }
  availability.diagnostics = state.has_maintenance_diagnostics;
  availability.station = state.has_station;
  if (availability.diagnostics) {
    output = state.snapshots->latest_maintenance_diagnostics;
  }
  if (availability.station) {
    station = state.snapshots->latest_station;
  }
  availability.station_copied_ms = monotonic_ms();
  give(state.station_mutex);
  if (!take(state.maintenance_mutex, kRequestLockWaitTicks)) {
    return false;
  }
  submission = state.maintenance_mailbox.snapshot();
  give(state.maintenance_mutex);
  return true;
}

[[nodiscard]] bool capture_history(TargetState& state,
                                   history::TrendHistorySnapshot& output) noexcept {
  if (!take(state.history_mutex, kRequestLockWaitTicks)) {
    return false;
  }
  if (state.history == nullptr) {
    give(state.history_mutex);
    return false;
  }
  output = state.history->snapshot();
  give(state.history_mutex);
  return true;
}

[[nodiscard]] bool copy_configuration(TargetState& state, core::ConfigurationSnapshot& output,
                                      bool& available) noexcept {
  if (!take(state.configuration_mutex, kRequestLockWaitTicks)) {
    return false;
  }
  available = state.has_configuration;
  if (available) {
    output = state.latest_configuration;
  }
  give(state.configuration_mutex);
  return true;
}

[[nodiscard]] bool copy_system_health(TargetState& state,
                                      core::SystemHealthSnapshot& output) noexcept {
  if (!take(state.system_health_mutex, kRequestLockWaitTicks)) {
    return false;
  }
  output = state.snapshots->latest_system_health;
  output.revision += state.authentication_revision;
  give(state.system_health_mutex);
  if (state.owner_credentials != nullptr) {
    output.authentication =
        auth::owner_credential_health(state.owner_credentials->snapshot(monotonic_ms()));
  }
  return true;
}

[[nodiscard]] bool copy_runtime_task_diagnostics(TargetState& state) noexcept {
  if (!take(state.system_health_mutex, kRequestLockWaitTicks)) {
    return false;
  }
  state.snapshots->request_station_loop = state.snapshots->latest_station_loop;
  state.snapshots->request_weather_worker = state.snapshots->latest_weather_worker;
  state.snapshots->request_mqtt_worker = state.snapshots->latest_mqtt_worker;
  give(state.system_health_mutex);
  return true;
}

[[nodiscard]] bool copy_system_time(TargetState& state, time::WallClockSnapshot& output) noexcept {
  if (!take(state.system_health_mutex, kRequestLockWaitTicks)) {
    return false;
  }
  output = state.snapshots->latest_system_time;
  give(state.system_health_mutex);
  return true;
}

[[nodiscard]] bool copy_weather(TargetState& state, weather::WeatherSnapshot& output) noexcept {
  if (!take(state.weather_mutex, kRequestLockWaitTicks)) {
    return false;
  }
  output = state.snapshots->latest_weather;
  give(state.weather_mutex);
  return true;
}

[[nodiscard]] bool copy_mqtt(TargetState& state, mqtt::PublisherDiagnostics& output) noexcept {
  if (!take(state.system_health_mutex, kRequestLockWaitTicks)) {
    return false;
  }
  output = state.snapshots->latest_mqtt;
  give(state.system_health_mutex);
  return true;
}

[[nodiscard]] bool copy_network(TargetState& state,
                                network::NetworkDiagnosticsSnapshot& output) noexcept {
  if (!take(state.system_health_mutex, kRequestLockWaitTicks)) {
    return false;
  }
  output = state.snapshots->latest_network;
  give(state.system_health_mutex);
  return true;
}

[[nodiscard]] bool capture_significant_events(TargetState& state,
                                              core::SignificantEventRingSnapshot& output) noexcept {
  if (!take(state.significant_events_mutex, kRequestLockWaitTicks)) {
    return false;
  }
  if (state.significant_events == nullptr) {
    give(state.significant_events_mutex);
    return false;
  }
  output = state.significant_events->snapshot();
  give(state.significant_events_mutex);
  return true;
}

[[nodiscard]] core::SignificantEventRingStatus read_significant_event(
    TargetState& state, const core::SignificantEventRingSnapshot& snapshot,
    const std::size_t offset, core::SignificantEvent& output) noexcept {
  if (!take(state.significant_events_mutex, kRequestLockWaitTicks)) {
    return core::SignificantEventRingStatus::snapshot_expired;
  }
  if (state.significant_events == nullptr) {
    give(state.significant_events_mutex);
    return core::SignificantEventRingStatus::snapshot_expired;
  }
  const core::SignificantEventRingStatus status =
      state.significant_events->read(snapshot, offset, output);
  give(state.significant_events_mutex);
  return status;
}

[[nodiscard]] bool significant_events_snapshot_callback(
    void* const context, core::SignificantEventRingSnapshot& output) noexcept {
  output = static_cast<SignificantEventRequestContext*>(context)->snapshot;
  return true;
}

[[nodiscard]] core::SignificantEventRingStatus significant_events_read_callback(
    void* const context, const core::SignificantEventRingSnapshot& snapshot,
    const std::size_t offset, core::SignificantEvent& output) noexcept {
  return read_significant_event(*static_cast<SignificantEventRequestContext*>(context)->state,
                                snapshot, offset, output);
}

[[nodiscard]] history::TrendHistoryStatus read_history(
    TargetState& state, const history::TrendHistorySnapshot& snapshot, const std::size_t offset,
    history::TrendBucket& output) noexcept {
  if (!take(state.history_mutex, kRequestLockWaitTicks)) {
    return history::TrendHistoryStatus::snapshot_expired;
  }
  if (state.history == nullptr) {
    give(state.history_mutex);
    return history::TrendHistoryStatus::snapshot_expired;
  }
  const history::TrendHistoryStatus status = state.history->read_bucket(snapshot, offset, output);
  give(state.history_mutex);
  return status;
}

[[nodiscard]] bool response_chunk(void* const context, const std::string_view chunk) noexcept {
  return httpd_resp_send_chunk(static_cast<httpd_req_t*>(context), chunk.data(),
                               static_cast<ssize_t>(chunk.size())) == ESP_OK;
}

// The HTTP server executes one handler at a time, so streamed responses share one PSRAM buffer.
struct BufferedResponse {
  httpd_req_t* request;
  std::size_t size{};

  [[nodiscard]] bool flush() noexcept {
    const std::size_t pending = std::exchange(size, 0U);
    return pending == 0U || response_chunk(request, {response_buffer.data(), pending});
  }

  [[nodiscard]] static bool write(void* const context, const std::string_view chunk) noexcept {
    auto& response = *static_cast<BufferedResponse*>(context);
    if (chunk.size() > response_buffer.size() - response.size && !response.flush()) {
      return false;
    }
    if (chunk.size() > response_buffer.size()) {
      return response_chunk(response.request, chunk);
    }
    response.size += chunk.copy(response_buffer.data() + response.size, chunk.size());
    return true;
  }
};

[[nodiscard]] bool history_snapshot(void* const context,
                                    history::TrendHistorySnapshot& output) noexcept {
  output = static_cast<HistoryRequestContext*>(context)->snapshot;
  return true;
}

[[nodiscard]] history::TrendHistoryStatus history_bucket(
    void* const context, const history::TrendHistorySnapshot& snapshot, const std::size_t offset,
    history::TrendBucket& output) noexcept {
  return read_history(*static_cast<HistoryRequestContext*>(context)->state, snapshot, offset,
                      output);
}

[[nodiscard]] esp_err_t asset_handler(httpd_req_t* const request) noexcept {
  for (const EmbeddedWebAsset& asset : embedded_web_assets()) {
    if (asset.route != request->uri) {
      continue;
    }
    if (httpd_resp_set_type(request, asset.content_type) != ESP_OK ||
        httpd_resp_set_hdr(request, "Content-Encoding", asset.content_encoding) != ESP_OK ||
        httpd_resp_set_hdr(request, "Cache-Control", "no-cache") != ESP_OK ||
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

[[nodiscard]] esp_err_t station_handler(httpd_req_t* const request) noexcept {
  auto& state = *static_cast<TargetState*>(request->user_ctx);
  // ESP-IDF's synchronous server dispatches registered handlers on its one server task. The
  // shared request copy is therefore bounded static work storage, not per-connection state.
  StationCopyAvailability availability{};
  if (!copy_station(state, state.snapshots->request_station, availability)) {
    return send_temporarily_unavailable(request);
  }
  const std::uint64_t generation =
      availability.station ? state.snapshots->request_station.generation : 0U;
  const WebEntityTag entity = station_entity_tag(state.boot_id, generation);
  if (request_matches(request, entity)) {
    return send_not_modified(request, entity);
  }
  if (begin_json(request, entity) != ESP_OK) {
    return ESP_FAIL;
  }
  BufferedResponse response{.request = request};
  const WebStatusApiStatus status =
      stream_station_json(availability.station ? &state.snapshots->request_station : nullptr,
                          monotonic_ms(), {.context = &response, .write = BufferedResponse::write});
  if (status != WebStatusApiStatus::ok || !response.flush()) {
    return ESP_FAIL;
  }
  return httpd_resp_send_chunk(request, nullptr, 0U);
}

[[nodiscard]] esp_err_t assessment_diagnostics_handler(httpd_req_t* const request) noexcept {
  auto& state = *static_cast<TargetState*>(request->user_ctx);
  StationCopyAvailability availability{};
  if (!copy_station(state, state.snapshots->request_station, availability)) {
    return send_temporarily_unavailable(request);
  }
  if (begin_live_json(request) != ESP_OK) {
    return ESP_FAIL;
  }
  const WebStatusApiStatus status = stream_assessment_diagnostics_json(
      availability.station ? &state.snapshots->request_station.attention : nullptr,
      {.context = request, .write = response_chunk});
  if (status != WebStatusApiStatus::ok) {
    return ESP_FAIL;
  }
  return httpd_resp_send_chunk(request, nullptr, 0U);
}

[[nodiscard]] esp_err_t history_handler(httpd_req_t* const request) noexcept {
  auto& state = *static_cast<TargetState*>(request->user_ctx);
  HistoryRequest history_request{};
  const std::size_t query_length = httpd_req_get_url_query_len(request);
  if (query_length != 0U) {
    if (query_length >= kMaximumHistoryQueryBytes) {
      return send_status_json(request, kHttpBadRequest, kStatusInvalidRequest);
    }
    std::array<char, kMaximumHistoryQueryBytes> query{};
    if (httpd_req_get_url_query_str(request, query.data(), query.size()) != ESP_OK ||
        !parse_history_query({query.data(), query_length}, history_request)) {
      return send_status_json(request, kHttpBadRequest, kStatusInvalidRequest);
    }
  }
  HistoryRequestContext context{.state = &state};
  if (!capture_history(state, context.snapshot) ||
      !copy_system_time(state, state.snapshots->request_system_time)) {
    return send_temporarily_unavailable(request);
  }
  const auto& wall_time = state.snapshots->request_system_time;
  const WebEntityTag entity =
      history_entity_tag(state.boot_id, context.snapshot, history_request, wall_time);
  if (request_matches(request, entity)) {
    return send_not_modified(request, entity);
  }
  if (begin_json(request, entity) != ESP_OK) {
    return ESP_FAIL;
  }
  BufferedResponse response{.request = request};
  const WebStatusApiStatus status = stream_history_json(
      {.context = &context, .snapshot = history_snapshot, .read_bucket = history_bucket},
      &wall_time, {.context = &response, .write = BufferedResponse::write}, history_request);
  if (status != WebStatusApiStatus::ok || !response.flush()) {
    return ESP_FAIL;
  }
  return httpd_resp_send_chunk(request, nullptr, 0U);
}

[[nodiscard]] esp_err_t configuration_handler(httpd_req_t* const request) noexcept {
  auto& state = *static_cast<TargetState*>(request->user_ctx);
  bool available = false;
  if (!copy_configuration(state, state.request_configuration, available) ||
      state.configuration_registry == nullptr) {
    return send_temporarily_unavailable(request);
  }
  const std::uint64_t generation = available ? state.request_configuration.generation : 0U;
  const WebEntityTag entity = configuration_entity_tag(generation);
  if (request_matches(request, entity)) {
    return send_not_modified(request, entity);
  }
  if (begin_json(request, entity) != ESP_OK) {
    return ESP_FAIL;
  }
  const WebConfigurationApiStatus status = stream_configuration_json(
      *state.configuration_registry, available ? &state.request_configuration : nullptr,
      {.context = request, .write = response_chunk});
  if (status != WebConfigurationApiStatus::ok) {
    return ESP_FAIL;
  }
  return httpd_resp_send_chunk(request, nullptr, 0U);
}

[[nodiscard]] bool receive_mutation_body(httpd_req_t* const request,
                                         const std::size_t endpoint_maximum,
                                         std::span<std::uint8_t>& output) noexcept {
  if (request->content_len <= 0 ||
      static_cast<std::size_t>(request->content_len) > endpoint_maximum ||
      static_cast<std::size_t>(request->content_len) > mutation_body.size()) {
    return false;
  }
  output = {mutation_body.data(), static_cast<std::size_t>(request->content_len)};
  std::size_t received = 0U;
  while (received < output.size()) {
    const int chunk = httpd_req_recv(request, reinterpret_cast<char*>(output.data() + received),
                                     output.size() - received);
    if (chunk <= 0) {
      return false;
    }
    received += static_cast<std::size_t>(chunk);
  }
  mark_http_body_consumed(request);
  return true;
}

void log_owner_password_request_rejected(const OwnerPasswordTransaction transaction,
                                         const char* const reason) noexcept {
  const std::string_view transaction_name = to_string(transaction);
  ESP_LOGW(kLogTag, "event=owner_password.request_rejected transaction=%.*s reason=%s",
           static_cast<int>(transaction_name.size()), transaction_name.data(), reason);
}

void log_owner_password_changed(const OwnerPasswordTransaction transaction) noexcept {
  const std::string_view transaction_name = to_string(transaction);
  ESP_LOGI(kLogTag, "event=owner_password.changed transaction=%.*s",
           static_cast<int>(transaction_name.size()), transaction_name.data());
}

void log_owner_password_rejected(const OwnerPasswordTransaction transaction,
                                 const OwnerPasswordHttpStatus status) noexcept {
  const std::string_view transaction_name = to_string(transaction);
  ESP_LOGW(kLogTag, "event=owner_password.rejected transaction=%.*s status=%s",
           static_cast<int>(transaction_name.size()), transaction_name.data(), to_string(status));
}

[[nodiscard]] esp_err_t owner_password_handler(
    httpd_req_t* const request, const OwnerPasswordTransaction transaction) noexcept {
  auto& state = *static_cast<TargetState*>(request->user_ctx);
  if (state.owner_credentials == nullptr) {
    return send_status_json(request, kHttpServiceUnavailable, kStatusTemporarilyUnavailable, 1U);
  }

  CapturedMutationHeaders headers{};
  if (!capture_mutation_headers(request, state, headers)) {
    log_owner_password_request_rejected(transaction, "header_bound");
    return send_status_json(request, kHttpBadRequest, kStatusRequestRejected);
  }
  const WebMutationGuardStatus guard = validate_web_mutation({
      .method_allowed = request->method == HTTP_POST,
      .content_type = headers.content_type,
      .request_header = headers.request_marker,
      .host = headers.host,
      .origin = headers.origin,
  });
  if (guard != WebMutationGuardStatus::ok) {
    log_owner_password_request_rejected(transaction, to_string(guard));
    return send_guard_failure(request, guard, "POST");
  }

  state.owner_credentials->scrub_plaintext(mutation_body);
  PlaintextBodyScope plaintext_scope{*state.owner_credentials, mutation_body};
  std::span<std::uint8_t> body;
  if (!receive_mutation_body(request, kMaximumOwnerPasswordRequestBytes, body)) {
    const char* status_line =
        request->content_len > static_cast<ssize_t>(kMaximumOwnerPasswordRequestBytes)
            ? kHttpPayloadTooLarge
            : kHttpBadRequest;
    log_owner_password_request_rejected(transaction, "body_bound");
    return send_status_json(request, status_line, kStatusRequestRejected);
  }

  ParsedOwnerPasswordRequest parsed{};
  const OwnerPasswordParseStatus parsed_status =
      parse_owner_password_request(transaction, body, parsed);
  if (parsed_status != OwnerPasswordParseStatus::ok) {
    log_owner_password_request_rejected(transaction, to_string(parsed_status));
    return send_status_json(request, kHttpBadRequest, kStatusRequestRejected);
  }

  const OwnerPasswordHttpResult result = execute_owner_password_transaction(
      *state.owner_credentials, transaction, parsed, monotonic_ms());
  if (result.status == OwnerPasswordHttpStatus::ok) {
    ++state.authentication_revision;
    log_owner_password_changed(transaction);
  } else {
    log_owner_password_rejected(transaction, result.status);
  }
  return send_owner_password_result(request, result);
}

[[nodiscard]] esp_err_t owner_password_create_handler(httpd_req_t* const request) noexcept {
  return owner_password_handler(request, OwnerPasswordTransaction::create);
}

[[nodiscard]] esp_err_t owner_password_replace_handler(httpd_req_t* const request) noexcept {
  return owner_password_handler(request, OwnerPasswordTransaction::replace);
}

// Parsing and authorization run in the bounded HTTP task; only the station task may execute the
// accepted configuration transaction. NOLINTNEXTLINE(readability-function-cognitive-complexity)
[[nodiscard]] esp_err_t configuration_mutation_handler(httpd_req_t* const request) noexcept {
  auto& state = *static_cast<TargetState*>(request->user_ctx);
  if (state.owner_credentials == nullptr || state.configuration_registry == nullptr) {
    return send_status_json(request, kHttpServiceUnavailable, kStatusTemporarilyUnavailable, 1U);
  }

  CapturedMutationHeaders headers{};
  if (!capture_mutation_headers(request, state, headers)) {
    ESP_LOGW(kLogTag, "event=configuration.request_rejected reason=header_bound");
    return send_status_json(request, kHttpBadRequest, kStatusRequestRejected);
  }
  const WebMutationGuardStatus guard = validate_web_mutation({
      .method_allowed = request->method == HTTP_PATCH,
      .content_type = headers.content_type,
      .request_header = headers.request_marker,
      .host = headers.host,
      .origin = headers.origin,
  });
  if (guard != WebMutationGuardStatus::ok) {
    ESP_LOGW(kLogTag, "event=configuration.request_rejected reason=%s", to_string(guard));
    return send_guard_failure(request, guard, "PATCH");
  }

  state.owner_credentials->scrub_plaintext(mutation_body);
  PlaintextBodyScope plaintext_scope{*state.owner_credentials, mutation_body};
  ConfigurationRequestScope request_scope{state};
  std::span<std::uint8_t> body;
  if (!receive_mutation_body(request, kMaximumConfigurationMutationRequestBytes, body)) {
    const char* const status_line =
        request->content_len > static_cast<ssize_t>(kMaximumConfigurationMutationRequestBytes)
            ? kHttpPayloadTooLarge
            : kHttpBadRequest;
    ESP_LOGW(kLogTag, "event=configuration.request_rejected reason=body_bound");
    return send_status_json(request, status_line, kStatusRequestRejected);
  }

  ParsedConfigurationMutationRequest& parsed = state.parsed_configuration_mutation;
  const ConfigurationMutationParseStatus parse_status =
      parse_configuration_mutation_request(*state.configuration_registry, body, parsed);
  if (parse_status != ConfigurationMutationParseStatus::ok) {
    ESP_LOGW(kLogTag, "event=configuration.request_rejected reason=%s", to_string(parse_status));
    return send_status_json(request, kHttpBadRequest, kStatusInvalidRequest);
  }
  const WebMutationAuthorizationResult authorization =
      authorize_web_mutation(*state.owner_credentials, parsed.owner_password, monotonic_ms());
  if (authorization.status != WebMutationAuthorizationStatus::authorized) {
    ESP_LOGW(kLogTag, "event=configuration.request_rejected reason=%s",
             to_string(authorization.status));
    return send_authorization_failure(request, authorization);
  }

  if (!take(state.configuration_mutex, kRequestLockWaitTicks)) {
    return send_status_json(request, kHttpServiceUnavailable, kStatusTemporarilyUnavailable, 1U);
  }
  const ConfigurationMutationSubmitResult submitted = state.configuration_mutation_mailbox.submit(
      parsed.updates, parsed.expected_revision, parsed.client_request_id);
  if (submitted.status != ConfigurationMutationSubmitStatus::accepted) {
    give(state.configuration_mutex);
    ESP_LOGW(kLogTag, "event=configuration.request_rejected reason=operation_in_progress");
    return send_status_json(request, kHttpConflict, kStatusOperationInProgress, 1U);
  }
  const esp_err_t response_status =
      send_mutation_accepted(request, submitted.request_id, parsed.client_request_id);
  const bool released =
      response_status == ESP_OK
          ? state.configuration_mutation_mailbox.release_to_station(submitted.request_id)
          : state.configuration_mutation_mailbox.cancel_submission(submitted.request_id);
  give(state.configuration_mutex);
  if (!released) {
    ESP_LOGE(kLogTag, "event=configuration.request_release_failed request_id=%" PRIu64,
             submitted.request_id);
    return ESP_FAIL;
  }
  if (response_status != ESP_OK) {
    ESP_LOGW(kLogTag, "event=configuration.response_failed request_id=%" PRIu64,
             submitted.request_id);
    return response_status;
  }
  ESP_LOGI(kLogTag, "event=configuration.request_accepted request_id=%" PRIu64 " updates=%u",
           submitted.request_id, static_cast<unsigned>(parsed.updates.entries.size()));
  return ESP_OK;
}

[[nodiscard]] esp_err_t configuration_mutation_operation_handler(
    httpd_req_t* const request) noexcept {
  auto& state = *static_cast<TargetState*>(request->user_ctx);
  if (!take(state.configuration_mutex, kRequestLockWaitTicks)) {
    return send_temporarily_unavailable(request);
  }
  state.request_configuration_mutation = state.configuration_mutation_mailbox.snapshot();
  give(state.configuration_mutex);
  if (begin_live_json(request) != ESP_OK) {
    return ESP_FAIL;
  }
  const WebStatusApiStatus status = stream_configuration_mutation_operation_json(
      state.request_configuration_mutation, {.context = request, .write = response_chunk});
  if (status != WebStatusApiStatus::ok) {
    return ESP_FAIL;
  }
  return httpd_resp_send_chunk(request, nullptr, 0U);
}

// ESP-IDF logging macros expand to nested level checks; the source flow is a linear guarded
// transaction. NOLINTNEXTLINE(readability-function-cognitive-complexity)
[[nodiscard]] esp_err_t network_configuration_submit_handler(
    httpd_req_t* const request, const network::NetworkConfigurationChange change) noexcept {
  auto& state = *static_cast<TargetState*>(request->user_ctx);
  const std::string_view change_name = to_string(change);
  if (state.owner_credentials == nullptr) {
    return send_status_json(request, kHttpServiceUnavailable, kStatusTemporarilyUnavailable, 1U);
  }

  CapturedMutationHeaders headers{};
  if (!capture_mutation_headers(request, state, headers)) {
    ESP_LOGW(kLogTag,
             "event=network_configuration.request_rejected change=%.*s reason=header_bound",
             static_cast<int>(change_name.size()), change_name.data());
    return send_status_json(request, kHttpBadRequest, kStatusRequestRejected);
  }
  const WebMutationGuardStatus guard = validate_web_mutation({
      .method_allowed = request->method == HTTP_POST,
      .content_type = headers.content_type,
      .request_header = headers.request_marker,
      .host = headers.host,
      .origin = headers.origin,
  });
  if (guard != WebMutationGuardStatus::ok) {
    ESP_LOGW(kLogTag, "event=network_configuration.request_rejected change=%.*s reason=%s",
             static_cast<int>(change_name.size()), change_name.data(), to_string(guard));
    return send_guard_failure(request, guard, "POST");
  }

  state.owner_credentials->scrub_plaintext(mutation_body);
  PlaintextBodyScope plaintext_scope{*state.owner_credentials, mutation_body};
  NetworkRequestScope request_scope{state};
  std::span<std::uint8_t> body;
  if (!receive_mutation_body(request, kMaximumNetworkConfigurationRequestBytes, body)) {
    const char* status_line =
        request->content_len > static_cast<ssize_t>(kMaximumNetworkConfigurationRequestBytes)
            ? kHttpPayloadTooLarge
            : kHttpBadRequest;
    ESP_LOGW(kLogTag, "event=network_configuration.request_rejected change=%.*s reason=body_bound",
             static_cast<int>(change_name.size()), change_name.data());
    return send_status_json(request, status_line, kStatusRequestRejected);
  }

  ParsedNetworkConfigurationRequest& parsed = state.parsed_network_configuration;
  parsed = {};
  const NetworkConfigurationParseStatus parse_status =
      parse_network_configuration_request(change, body, parsed);
  if (parse_status != NetworkConfigurationParseStatus::ok) {
    ESP_LOGW(kLogTag, "event=network_configuration.request_rejected change=%.*s reason=%s",
             static_cast<int>(change_name.size()), change_name.data(), to_string(parse_status));
    return send_status_json(request, kHttpBadRequest, kStatusInvalidRequest);
  }
  const WebMutationAuthorizationResult authorization =
      authorize_web_mutation(*state.owner_credentials, parsed.owner_password, monotonic_ms());
  if (authorization.status != WebMutationAuthorizationStatus::authorized) {
    ESP_LOGW(kLogTag, "event=network_configuration.request_rejected change=%.*s reason=%s",
             static_cast<int>(change_name.size()), change_name.data(),
             to_string(authorization.status));
    return send_authorization_failure(request, authorization);
  }

  bool configuration_available = false;
  if (!copy_configuration(state, state.request_configuration, configuration_available) ||
      !configuration_available ||
      compose_network_configuration_candidate(change, parsed, state.request_configuration,
                                              state.merged_network_configuration) !=
          network::NetworkConfigurationStatus::ok) {
    return send_status_json(request, kHttpServiceUnavailable, kStatusTemporarilyUnavailable, 1U);
  }

  if (!take(state.network_configuration_mutex, kRequestLockWaitTicks)) {
    return send_status_json(request, kHttpServiceUnavailable, kStatusTemporarilyUnavailable, 1U);
  }
  const NetworkConfigurationSubmitResult submitted = state.network_configuration_mailbox.submit(
      state.merged_network_configuration, change, parsed.expected_revision,
      parsed.client_request_id);
  if (submitted.status != NetworkConfigurationSubmitStatus::accepted) {
    give(state.network_configuration_mutex);
    ESP_LOGW(
        kLogTag,
        "event=network_configuration.request_rejected change=%.*s reason=operation_in_progress",
        static_cast<int>(change_name.size()), change_name.data());
    return send_status_json(request, kHttpConflict, kStatusOperationInProgress, 1U);
  }
  const esp_err_t response_status =
      send_mutation_accepted(request, submitted.request_id, parsed.client_request_id);
  const bool released =
      response_status == ESP_OK
          ? state.network_configuration_mailbox.release_to_station(submitted.request_id)
          : state.network_configuration_mailbox.cancel_submission(submitted.request_id);
  give(state.network_configuration_mutex);
  if (!released) {
    ESP_LOGE(kLogTag,
             "event=network_configuration.request_release_failed change=%.*s request_id=%" PRIu64,
             static_cast<int>(change_name.size()), change_name.data(), submitted.request_id);
    return ESP_FAIL;
  }
  if (response_status != ESP_OK) {
    ESP_LOGW(kLogTag, "event=network_configuration.response_failed change=%.*s request_id=%" PRIu64,
             static_cast<int>(change_name.size()), change_name.data(), submitted.request_id);
    return response_status;
  }
  ESP_LOGI(kLogTag, "event=network_configuration.request_accepted change=%.*s request_id=%" PRIu64,
           static_cast<int>(change_name.size()), change_name.data(), submitted.request_id);
  return ESP_OK;
}

[[nodiscard]] esp_err_t network_credentials_submit_handler(httpd_req_t* const request) noexcept {
  return network_configuration_submit_handler(request,
                                              network::NetworkConfigurationChange::credentials);
}

[[nodiscard]] esp_err_t network_profile_submit_handler(httpd_req_t* const request) noexcept {
  return network_configuration_submit_handler(request,
                                              network::NetworkConfigurationChange::profile);
}

[[nodiscard]] esp_err_t network_configuration_operation_handler(
    httpd_req_t* const request) noexcept {
  auto& state = *static_cast<TargetState*>(request->user_ctx);
  if (!take(state.network_configuration_mutex, kRequestLockWaitTicks)) {
    return send_temporarily_unavailable(request);
  }
  state.request_network_configuration = state.network_configuration_mailbox.snapshot();
  const network::StationMdnsName mdns_name = state.network_names.mdns_name;
  give(state.network_configuration_mutex);

  network::OptionalIpv4Address address{};
  auto& network_snapshot = state.snapshots->request_network;
  if (state.request_network_configuration.state == NetworkConfigurationSubmissionState::succeeded &&
      copy_network(state, network_snapshot) &&
      network_snapshot.runtime.station_state == network::NetworkStationState::connected &&
      !network_snapshot.candidate_active) {
    address = network_snapshot.station_ipv4;
  }
  if (begin_live_json(request) != ESP_OK) {
    return ESP_FAIL;
  }
  const WebStatusApiStatus status = stream_network_configuration_operation_json(
      state.request_network_configuration, mdns_name.view(), address,
      {.context = request, .write = response_chunk});
  if (status != WebStatusApiStatus::ok) {
    return ESP_FAIL;
  }
  return httpd_resp_send_chunk(request, nullptr, 0U);
}

[[nodiscard]] esp_err_t system_health_handler(httpd_req_t* const request) noexcept {
  auto& state = *static_cast<TargetState*>(request->user_ctx);
  if (!copy_system_health(state, state.snapshots->request_system_health)) {
    return send_temporarily_unavailable(request);
  }
  const WebEntityTag entity =
      system_health_entity_tag(state.boot_id, state.snapshots->request_system_health.revision);
  if (request_matches(request, entity)) {
    return send_not_modified(request, entity);
  }
  if (begin_json(request, entity) != ESP_OK) {
    return ESP_FAIL;
  }
  const WebStatusApiStatus status =
      stream_system_health_json(state.snapshots->request_system_health, monotonic_ms(),
                                {.context = request, .write = response_chunk});
  if (status != WebStatusApiStatus::ok) {
    return ESP_FAIL;
  }
  return httpd_resp_send_chunk(request, nullptr, 0U);
}

[[nodiscard]] esp_err_t platform_diagnostics_handler(httpd_req_t* const request) noexcept {
  core::PlatformDiagnosticsSnapshot snapshot{};
  auto& state = *static_cast<TargetState*>(request->user_ctx);
  if (!platform::capture_platform_diagnostics(kWebTaskStackBytes, snapshot) ||
      !copy_runtime_task_diagnostics(state)) {
    return send_temporarily_unavailable(request);
  }
  snapshot.station_loop = state.snapshots->request_station_loop;
  snapshot.weather_worker = state.snapshots->request_weather_worker;
  snapshot.mqtt_worker = state.snapshots->request_mqtt_worker;
  if (begin_live_json(request) != ESP_OK) {
    return ESP_FAIL;
  }
  const WebStatusApiStatus status =
      stream_platform_diagnostics_json(snapshot, {.context = request, .write = response_chunk});
  if (status != WebStatusApiStatus::ok) {
    return ESP_FAIL;
  }
  return httpd_resp_send_chunk(request, nullptr, 0U);
}

[[nodiscard]] esp_err_t system_time_handler(httpd_req_t* const request) noexcept {
  auto& state = *static_cast<TargetState*>(request->user_ctx);
  if (!copy_system_time(state, state.snapshots->request_system_time)) {
    return send_temporarily_unavailable(request);
  }
  if (begin_live_json(request) != ESP_OK) {
    return ESP_FAIL;
  }
  const WebStatusApiStatus status = stream_system_time_json(
      state.snapshots->request_system_time, {.context = request, .write = response_chunk});
  if (status != WebStatusApiStatus::ok) {
    return ESP_FAIL;
  }
  return httpd_resp_send_chunk(request, nullptr, 0U);
}

[[nodiscard]] esp_err_t weather_handler(httpd_req_t* const request) noexcept {
  auto& state = *static_cast<TargetState*>(request->user_ctx);
  if (!copy_weather(state, state.snapshots->request_weather)) {
    return send_temporarily_unavailable(request);
  }
  if (begin_live_json(request) != ESP_OK) {
    return ESP_FAIL;
  }
  const WebStatusApiStatus status = stream_weather_json(
      state.snapshots->request_weather, {.context = request, .write = response_chunk});
  if (status != WebStatusApiStatus::ok) {
    return ESP_FAIL;
  }
  return httpd_resp_send_chunk(request, nullptr, 0U);
}

[[nodiscard]] esp_err_t mqtt_diagnostics_handler(httpd_req_t* const request) noexcept {
  auto& state = *static_cast<TargetState*>(request->user_ctx);
  if (!copy_mqtt(state, state.snapshots->request_mqtt)) {
    return send_temporarily_unavailable(request);
  }
  if (begin_live_json(request) != ESP_OK) {
    return ESP_FAIL;
  }
  const WebStatusApiStatus status = stream_mqtt_diagnostics_json(
      state.snapshots->request_mqtt, monotonic_ms(), {.context = request, .write = response_chunk});
  if (status != WebStatusApiStatus::ok) {
    return ESP_FAIL;
  }
  return httpd_resp_send_chunk(request, nullptr, 0U);
}

[[nodiscard]] esp_err_t ambient_light_handler(httpd_req_t* const request) noexcept {
  auto& state = *static_cast<TargetState*>(request->user_ctx);
  core::AmbientLightSnapshot snapshot{};
  if (!take(state.system_health_mutex, kRequestLockWaitTicks)) {
    return send_temporarily_unavailable(request);
  }
  snapshot = state.snapshots->latest_light;
  give(state.system_health_mutex);
  if (begin_live_json(request) != ESP_OK) {
    return ESP_FAIL;
  }
  if (stream_ambient_light_json(snapshot, monotonic_ms(),
                                {.context = request, .write = response_chunk}) !=
      WebStatusApiStatus::ok) {
    return ESP_FAIL;
  }
  return httpd_resp_send_chunk(request, nullptr, 0U);
}

[[nodiscard]] esp_err_t network_diagnostics_handler(httpd_req_t* const request) noexcept {
  auto& state = *static_cast<TargetState*>(request->user_ctx);
  if (!copy_network(state, state.snapshots->request_network)) {
    return send_temporarily_unavailable(request);
  }
  if (begin_live_json(request) != ESP_OK) {
    return ESP_FAIL;
  }
  const WebStatusApiStatus status =
      stream_network_diagnostics_json(state.snapshots->request_network, monotonic_ms(),
                                      {.context = request, .write = response_chunk});
  if (status != WebStatusApiStatus::ok) {
    return ESP_FAIL;
  }
  return httpd_resp_send_chunk(request, nullptr, 0U);
}

[[nodiscard]] esp_err_t time_zone_catalog_handler(httpd_req_t* const request) noexcept {
  if (begin_live_json(request) != ESP_OK) {
    return ESP_FAIL;
  }
  const WebStatusApiStatus status =
      stream_time_zone_catalog_json({.context = request, .write = response_chunk});
  if (status != WebStatusApiStatus::ok) {
    return ESP_FAIL;
  }
  return httpd_resp_send_chunk(request, nullptr, 0U);
}

[[nodiscard]] esp_err_t driver_input_diagnostics_handler(httpd_req_t* const request) noexcept {
  auto& state = *static_cast<TargetState*>(request->user_ctx);
  bool available = false;
  if (!copy_driver_input_diagnostics(state, state.snapshots->request_driver_input_diagnostics,
                                     available)) {
    return send_temporarily_unavailable(request);
  }
  if (begin_live_json(request) != ESP_OK) {
    return ESP_FAIL;
  }
  const WebStatusApiStatus status = stream_driver_input_diagnostics_json(
      available ? &state.snapshots->request_driver_input_diagnostics : nullptr,
      {.context = request, .write = response_chunk});
  if (status != WebStatusApiStatus::ok) {
    return ESP_FAIL;
  }
  return httpd_resp_send_chunk(request, nullptr, 0U);
}

[[nodiscard]] esp_err_t inventory_diagnostics_handler(httpd_req_t* const request) noexcept {
  auto& state = *static_cast<TargetState*>(request->user_ctx);
  bool available = false;
  if (!copy_inventory_diagnostics(state, state.snapshots->request_inventory_diagnostics,
                                  available)) {
    return send_temporarily_unavailable(request);
  }
  if (begin_live_json(request) != ESP_OK) {
    return ESP_FAIL;
  }
  const WebStatusApiStatus status = stream_inventory_diagnostics_json(
      available ? &state.snapshots->request_inventory_diagnostics : nullptr,
      {.context = request, .write = response_chunk});
  if (status != WebStatusApiStatus::ok) {
    return ESP_FAIL;
  }
  return httpd_resp_send_chunk(request, nullptr, 0U);
}

// Parsing and authorization run in the bounded HTTP task; only the station task may invoke
// SystemControl. NOLINTNEXTLINE(readability-function-cognitive-complexity)
[[nodiscard]] esp_err_t inventory_control_handler(httpd_req_t* const request,
                                                  const InventoryControlCommand command) noexcept {
  auto& state = *static_cast<TargetState*>(request->user_ctx);
  if (state.owner_credentials == nullptr) {
    return send_status_json(request, kHttpServiceUnavailable, kStatusTemporarilyUnavailable, 1U);
  }
  CapturedMutationHeaders headers{};
  if (!capture_mutation_headers(request, state, headers)) {
    ESP_LOGW(kLogTag, "event=inventory_control.request_rejected command=%s reason=header_bound",
             to_string(command));
    return send_status_json(request, kHttpBadRequest, kStatusRequestRejected);
  }
  const WebMutationGuardStatus guard = validate_web_mutation({
      .method_allowed = request->method == HTTP_POST,
      .content_type = headers.content_type,
      .request_header = headers.request_marker,
      .host = headers.host,
      .origin = headers.origin,
  });
  if (guard != WebMutationGuardStatus::ok) {
    ESP_LOGW(kLogTag, "event=inventory_control.request_rejected command=%s reason=%s",
             to_string(command), to_string(guard));
    return send_guard_failure(request, guard, "POST");
  }

  state.owner_credentials->scrub_plaintext(mutation_body);
  PlaintextBodyScope plaintext_scope{*state.owner_credentials, mutation_body};
  std::span<std::uint8_t> body;
  if (!receive_mutation_body(request, kMaximumInventoryControlRequestBytes, body)) {
    const char* const status_line =
        request->content_len > static_cast<ssize_t>(kMaximumInventoryControlRequestBytes)
            ? kHttpPayloadTooLarge
            : kHttpBadRequest;
    ESP_LOGW(kLogTag, "event=inventory_control.request_rejected command=%s reason=body_bound",
             to_string(command));
    return send_status_json(request, status_line, kStatusRequestRejected);
  }
  ParsedInventoryControlRequest parsed{};
  const InventoryControlParseStatus parsed_status = parse_inventory_control_request(body, parsed);
  if (parsed_status != InventoryControlParseStatus::ok) {
    ESP_LOGW(kLogTag, "event=inventory_control.request_rejected command=%s reason=%s",
             to_string(command), to_string(parsed_status));
    return send_status_json(request, kHttpBadRequest, kStatusInvalidRequest);
  }
  const WebMutationAuthorizationResult authorization =
      authorize_web_mutation(*state.owner_credentials, parsed.owner_password, monotonic_ms());
  if (authorization.status != WebMutationAuthorizationStatus::authorized) {
    ESP_LOGW(kLogTag, "event=inventory_control.request_rejected command=%s reason=%s",
             to_string(command), to_string(authorization.status));
    return send_authorization_failure(request, authorization);
  }

  if (!state.inventory_control_available.load() ||
      !take(state.inventory_control_mutex, kRequestLockWaitTicks)) {
    return send_status_json(request, kHttpServiceUnavailable, kStatusTemporarilyUnavailable, 1U);
  }
  const InventoryControlSubmitResult submitted = state.inventory_control_mailbox.submit(
      command, parsed.expected_generation, parsed.client_request_id);
  if (submitted.status != InventoryControlSubmitStatus::accepted) {
    give(state.inventory_control_mutex);
    ESP_LOGW(kLogTag,
             "event=inventory_control.request_rejected command=%s reason=operation_in_progress",
             to_string(command));
    return send_status_json(request, kHttpConflict, kStatusOperationInProgress, 1U);
  }
  const esp_err_t response_status =
      send_mutation_accepted(request, submitted.request_id, parsed.client_request_id);
  const bool released =
      response_status == ESP_OK
          ? state.inventory_control_mailbox.release_to_station(submitted.request_id)
          : state.inventory_control_mailbox.cancel_submission(submitted.request_id);
  give(state.inventory_control_mutex);
  if (!released) {
    ESP_LOGE(kLogTag,
             "event=inventory_control.request_release_failed command=%s request_id=%" PRIu64,
             to_string(command), submitted.request_id);
    return ESP_FAIL;
  }
  if (response_status != ESP_OK) {
    ESP_LOGW(kLogTag, "event=inventory_control.response_failed command=%s request_id=%" PRIu64,
             to_string(command), submitted.request_id);
    return response_status;
  }
  ESP_LOGI(kLogTag, "event=inventory_control.request_accepted command=%s request_id=%" PRIu64,
           to_string(command), submitted.request_id);
  return ESP_OK;
}

[[nodiscard]] esp_err_t inventory_rescan_handler(httpd_req_t* const request) noexcept {
  return inventory_control_handler(request, InventoryControlCommand::rescan);
}

[[nodiscard]] esp_err_t inventory_accept_handler(httpd_req_t* const request) noexcept {
  return inventory_control_handler(request, InventoryControlCommand::accept);
}

[[nodiscard]] esp_err_t inventory_reject_handler(httpd_req_t* const request) noexcept {
  return inventory_control_handler(request, InventoryControlCommand::reject);
}

[[nodiscard]] esp_err_t inventory_control_operation_handler(httpd_req_t* const request) noexcept {
  auto& state = *static_cast<TargetState*>(request->user_ctx);
  if (!take(state.inventory_control_mutex, kRequestLockWaitTicks)) {
    return send_temporarily_unavailable(request);
  }
  state.request_inventory_control = state.inventory_control_mailbox.snapshot();
  give(state.inventory_control_mutex);
  if (begin_live_json(request) != ESP_OK) {
    return ESP_FAIL;
  }
  const WebStatusApiStatus status = stream_inventory_control_operation_json(
      state.request_inventory_control, {.context = request, .write = response_chunk});
  if (status != WebStatusApiStatus::ok) {
    return ESP_FAIL;
  }
  return httpd_resp_send_chunk(request, nullptr, 0U);
}

[[nodiscard]] esp_err_t maintenance_diagnostics_handler(httpd_req_t* const request) noexcept {
  auto& state = *static_cast<TargetState*>(request->user_ctx);
  MaintenanceCopyAvailability available{};
  if (!copy_maintenance_diagnostics(state, state.snapshots->request_maintenance_diagnostics,
                                    state.snapshots->request_station, state.request_maintenance,
                                    available)) {
    return send_temporarily_unavailable(request);
  }
  if (begin_live_json(request) != ESP_OK) {
    return ESP_FAIL;
  }
  const WebStatusApiStatus status = stream_maintenance_diagnostics_json(
      available.diagnostics ? &state.snapshots->request_maintenance_diagnostics : nullptr,
      available.station ? &state.snapshots->request_station : nullptr, state.request_maintenance,
      {.context = request, .write = response_chunk});
  if (status != WebStatusApiStatus::ok) {
    return ESP_FAIL;
  }
  return httpd_resp_send_chunk(request, nullptr, 0U);
}

[[nodiscard]] esp_err_t diagnostics_overview_handler(httpd_req_t* const request) noexcept {
  auto& state = *static_cast<TargetState*>(request->user_ctx);
  auto& snapshots = *state.snapshots;
  MaintenanceCopyAvailability available{};
  const bool maintenance =
      copy_maintenance_diagnostics(state, snapshots.request_maintenance_diagnostics,
                                   snapshots.request_station, state.request_maintenance, available);
  DiagnosticsOverview overview{
      .station_copied_ms = available.station_copied_ms,
      .runtime_copied_ms = std::nullopt,
      .station = available.station ? &snapshots.request_station : nullptr,
      .maintenance = available.diagnostics ? &snapshots.request_maintenance_diagnostics : nullptr,
      .maintenance_submission = maintenance ? &state.request_maintenance : nullptr,
  };
  core::AmbientLightSnapshot light{};
  if (take(state.system_health_mutex, kRequestLockWaitTicks)) {
    snapshots.request_network = snapshots.latest_network;
    snapshots.request_mqtt = snapshots.latest_mqtt;
    snapshots.request_system_time = snapshots.latest_system_time;
    light = snapshots.latest_light;
    overview.runtime_copied_ms = monotonic_ms();
    give(state.system_health_mutex);
    overview.network = &snapshots.request_network;
    overview.mqtt = &snapshots.request_mqtt;
    overview.light = &light;
    overview.time = &snapshots.request_system_time;
  }
  if (!overview.station_copied_ms.has_value() && !overview.runtime_copied_ms.has_value()) {
    return send_temporarily_unavailable(request);
  }
  if (begin_live_json(request) != ESP_OK) {
    return ESP_FAIL;
  }
  BufferedResponse response{.request = request};
  const auto status = stream_diagnostics_overview_json(
      overview, {.context = &response, .write = BufferedResponse::write});
  if (status != WebStatusApiStatus::ok || !response.flush()) {
    return ESP_FAIL;
  }
  return httpd_resp_send_chunk(request, nullptr, 0U);
}

// Parsing and authorization run in the bounded HTTP task; only the station task may invoke a
// driver operation. NOLINTNEXTLINE(readability-function-cognitive-complexity)
[[nodiscard]] esp_err_t maintenance_execute_handler(httpd_req_t* const request) noexcept {
  auto& state = *static_cast<TargetState*>(request->user_ctx);
  if (state.owner_credentials == nullptr) {
    return send_status_json(request, kHttpServiceUnavailable, kStatusTemporarilyUnavailable, 1U);
  }
  CapturedMutationHeaders headers{};
  if (!capture_mutation_headers(request, state, headers)) {
    ESP_LOGW(kLogTag, "event=maintenance.request_rejected reason=header_bound");
    return send_status_json(request, kHttpBadRequest, kStatusRequestRejected);
  }
  const WebMutationGuardStatus guard = validate_web_mutation({
      .method_allowed = request->method == HTTP_POST,
      .content_type = headers.content_type,
      .request_header = headers.request_marker,
      .host = headers.host,
      .origin = headers.origin,
  });
  if (guard != WebMutationGuardStatus::ok) {
    ESP_LOGW(kLogTag, "event=maintenance.request_rejected reason=%s", to_string(guard));
    return send_guard_failure(request, guard, "POST");
  }

  state.owner_credentials->scrub_plaintext(mutation_body);
  PlaintextBodyScope plaintext_scope{*state.owner_credentials, mutation_body};
  std::span<std::uint8_t> body;
  if (!receive_mutation_body(request, kMaximumMaintenanceRequestBytes, body)) {
    const char* const status_line =
        request->content_len > static_cast<ssize_t>(kMaximumMaintenanceRequestBytes)
            ? kHttpPayloadTooLarge
            : kHttpBadRequest;
    ESP_LOGW(kLogTag, "event=maintenance.request_rejected reason=body_bound");
    return send_status_json(request, status_line, kStatusRequestRejected);
  }
  ParsedMaintenanceRequest parsed{};
  const MaintenanceParseStatus parsed_status = parse_maintenance_request(body, parsed);
  if (parsed_status != MaintenanceParseStatus::ok) {
    ESP_LOGW(kLogTag, "event=maintenance.request_rejected reason=%s", to_string(parsed_status));
    return send_status_json(request, kHttpBadRequest, kStatusInvalidRequest);
  }
  const WebMutationAuthorizationResult authorization =
      authorize_web_mutation(*state.owner_credentials, parsed.owner_password, monotonic_ms());
  if (authorization.status != WebMutationAuthorizationStatus::authorized) {
    ESP_LOGW(kLogTag, "event=maintenance.request_rejected reason=%s",
             to_string(authorization.status));
    return send_authorization_failure(request, authorization);
  }

  if (!take(state.maintenance_mutex, kRequestLockWaitTicks)) {
    return send_status_json(request, kHttpServiceUnavailable, kStatusTemporarilyUnavailable, 1U);
  }
  const MaintenanceSubmitResult submitted = state.maintenance_mailbox.submit(
      parsed.instance_id, parsed.operation, parsed.client_request_id, parsed.parameters);
  if (submitted.status != MaintenanceSubmitStatus::accepted) {
    give(state.maintenance_mutex);
    ESP_LOGW(kLogTag, "event=maintenance.request_rejected reason=operation_in_progress");
    return send_status_json(request, kHttpConflict, kStatusOperationInProgress, 1U);
  }
  const esp_err_t response_status =
      send_mutation_accepted(request, submitted.request_id, parsed.client_request_id);
  const bool released = response_status == ESP_OK
                            ? state.maintenance_mailbox.release_to_station(submitted.request_id)
                            : state.maintenance_mailbox.cancel_submission(submitted.request_id);
  give(state.maintenance_mutex);
  if (!released) {
    ESP_LOGE(kLogTag, "event=maintenance.request_release_failed request_id=%" PRIu64,
             submitted.request_id);
    return ESP_FAIL;
  }
  if (response_status != ESP_OK) {
    ESP_LOGW(kLogTag, "event=maintenance.response_failed request_id=%" PRIu64,
             submitted.request_id);
    return response_status;
  }
  ESP_LOGI(kLogTag,
           "event=maintenance.request_accepted operation=%.*s instance=0x%016" PRIX64
           " request_id=%" PRIu64,
           static_cast<int>(core::to_string(parsed.operation).size()),
           core::to_string(parsed.operation).data(), parsed.instance_id, submitted.request_id);
  return ESP_OK;
}

[[nodiscard]] esp_err_t manual_time_operation_handler(httpd_req_t* const request) noexcept {
  auto& state = *static_cast<TargetState*>(request->user_ctx);
  if (!take(state.manual_time_mutex, kRequestLockWaitTicks)) {
    return send_temporarily_unavailable(request);
  }
  state.request_manual_time = state.manual_time_mailbox.snapshot();
  give(state.manual_time_mutex);
  if (begin_live_json(request) != ESP_OK) {
    return ESP_FAIL;
  }
  const WebStatusApiStatus status = stream_manual_time_operation_json(
      state.request_manual_time, {.context = request, .write = response_chunk});
  if (status != WebStatusApiStatus::ok) {
    return ESP_FAIL;
  }
  return httpd_resp_send_chunk(request, nullptr, 0U);
}

// Parsing, authorization, receipt-first release, and ESP-IDF response macros form one atomic HTTP
// transaction; splitting it would duplicate the secret-scrubbing and reservation cleanup paths.
// NOLINTNEXTLINE(readability-function-cognitive-complexity)
[[nodiscard]] esp_err_t manual_time_synchronize_handler(httpd_req_t* const request) noexcept {
  auto& state = *static_cast<TargetState*>(request->user_ctx);
  if (state.owner_credentials == nullptr) {
    return send_status_json(request, kHttpServiceUnavailable, kStatusTemporarilyUnavailable, 1U);
  }
  CapturedMutationHeaders headers{};
  if (!capture_mutation_headers(request, state, headers)) {
    ESP_LOGW(kLogTag, "event=manual_time.request_rejected reason=header_bound");
    return send_status_json(request, kHttpBadRequest, kStatusRequestRejected);
  }
  const WebMutationGuardStatus guard = validate_web_mutation({
      .method_allowed = request->method == HTTP_POST,
      .content_type = headers.content_type,
      .request_header = headers.request_marker,
      .host = headers.host,
      .origin = headers.origin,
  });
  if (guard != WebMutationGuardStatus::ok) {
    ESP_LOGW(kLogTag, "event=manual_time.request_rejected reason=%s", to_string(guard));
    return send_guard_failure(request, guard, "POST");
  }

  state.owner_credentials->scrub_plaintext(mutation_body);
  PlaintextBodyScope plaintext_scope{*state.owner_credentials, mutation_body};
  std::span<std::uint8_t> body;
  if (!receive_mutation_body(request, kMaximumManualTimeRequestBytes, body)) {
    const char* const status_line =
        request->content_len > static_cast<ssize_t>(kMaximumManualTimeRequestBytes)
            ? kHttpPayloadTooLarge
            : kHttpBadRequest;
    ESP_LOGW(kLogTag, "event=manual_time.request_rejected reason=body_bound");
    return send_status_json(request, status_line, kStatusRequestRejected);
  }
  ParsedManualTimeRequest parsed{};
  const ManualTimeParseStatus parsed_status = parse_manual_time_request(body, parsed);
  if (parsed_status != ManualTimeParseStatus::ok) {
    ESP_LOGW(kLogTag, "event=manual_time.request_rejected reason=%s", to_string(parsed_status));
    return send_status_json(request, kHttpBadRequest, kStatusInvalidRequest);
  }
  const WebMutationAuthorizationResult authorization =
      authorize_web_mutation(*state.owner_credentials, parsed.owner_password, monotonic_ms());
  if (authorization.status != WebMutationAuthorizationStatus::authorized) {
    ESP_LOGW(kLogTag, "event=manual_time.request_rejected reason=%s",
             to_string(authorization.status));
    return send_authorization_failure(request, authorization);
  }

  if (!take(state.manual_time_mutex, kRequestLockWaitTicks)) {
    return send_status_json(request, kHttpServiceUnavailable, kStatusTemporarilyUnavailable, 1U);
  }
  const ManualTimeSubmitResult submitted =
      state.manual_time_mailbox.submit(parsed.utc_unix_seconds, parsed.client_request_id);
  if (submitted.status != ManualTimeSubmitStatus::accepted) {
    give(state.manual_time_mutex);
    ESP_LOGW(kLogTag, "event=manual_time.request_rejected reason=operation_in_progress");
    return send_status_json(request, kHttpConflict, kStatusOperationInProgress, 1U);
  }
  const esp_err_t response_status =
      send_mutation_accepted(request, submitted.request_id, parsed.client_request_id);
  const bool released = response_status == ESP_OK
                            ? state.manual_time_mailbox.release_to_station(submitted.request_id)
                            : state.manual_time_mailbox.cancel_submission(submitted.request_id);
  give(state.manual_time_mutex);
  if (!released) {
    ESP_LOGE(kLogTag, "event=manual_time.request_release_failed request_id=%" PRIu64,
             submitted.request_id);
    return ESP_FAIL;
  }
  if (response_status != ESP_OK) {
    ESP_LOGW(kLogTag, "event=manual_time.response_failed request_id=%" PRIu64,
             submitted.request_id);
    return response_status;
  }
  ESP_LOGI(kLogTag, "event=manual_time.request_accepted request_id=%" PRIu64, submitted.request_id);
  return ESP_OK;
}

[[nodiscard]] esp_err_t significant_events_handler(httpd_req_t* const request) noexcept {
  auto& state = *static_cast<TargetState*>(request->user_ctx);
  SignificantEventRequestContext context{.state = &state};
  if (!capture_significant_events(state, context.snapshot)) {
    return send_temporarily_unavailable(request);
  }
  if (begin_live_json(request) != ESP_OK) {
    return ESP_FAIL;
  }
  const WebStatusApiStatus status =
      stream_significant_events_json({.context = &context,
                                      .snapshot = significant_events_snapshot_callback,
                                      .read = significant_events_read_callback},
                                     {.context = request, .write = response_chunk});
  if (status != WebStatusApiStatus::ok) {
    return ESP_FAIL;
  }
  return httpd_resp_send_chunk(request, nullptr, 0U);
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

[[nodiscard]] esp_err_t bounded_route(httpd_req_t* const request) noexcept {
  auto* const binding = static_cast<RouteBinding*>(request->user_ctx);
  begin_http_request(request);
  request->user_ctx = binding->state;
  esp_err_t result = ESP_FAIL;
  if (!known_authority(*binding->state, request)) {
    result = std::string_view{request->uri}.starts_with("/api/")
                 ? send_status_json(request, kHttpForbidden, kStatusRequestRejected)
                 : redirect_to_device(request);
  } else if (request->method != HTTP_GET || request->content_len == 0U) {
    result = binding->handler(request);
  }
  request->user_ctx = binding;
  return finish_http_request(request, result);
}

[[nodiscard]] bool register_routes(TargetState& state) noexcept {
  const std::array<httpd_uri_t, kRouteCount> routes{{
      {.uri = "/", .method = HTTP_GET, .handler = asset_handler, .user_ctx = &state},
      {.uri = "/assets/index.css",
       .method = HTTP_GET,
       .handler = asset_handler,
       .user_ctx = &state},
      {.uri = "/assets/index.js", .method = HTTP_GET, .handler = asset_handler, .user_ctx = &state},
      {.uri = "/assets/icons.svg",
       .method = HTTP_GET,
       .handler = asset_handler,
       .user_ctx = &state},
      {.uri = "/api/station", .method = HTTP_GET, .handler = station_handler, .user_ctx = &state},
      {.uri = "/api/diagnostics/overview",
       .method = HTTP_GET,
       .handler = diagnostics_overview_handler,
       .user_ctx = &state},
      {.uri = "/api/diagnostics/assessment",
       .method = HTTP_GET,
       .handler = assessment_diagnostics_handler,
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
      {.uri = "/api/diagnostics/mqtt",
       .method = HTTP_GET,
       .handler = mqtt_diagnostics_handler,
       .user_ctx = &state},
      {.uri = "/api/diagnostics/light",
       .method = HTTP_GET,
       .handler = ambient_light_handler,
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
  }};
  std::size_t index = 0U;
  for (httpd_uri_t route : routes) {
    route_bindings[index] = {.state = &state, .handler = route.handler};
    route.user_ctx = &route_bindings[index];
    route.handler = bounded_route;
    ++index;
    if (httpd_register_uri_handler(state.server, &route) != ESP_OK) {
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
  if (!ensure_mutexes(target_state) ||
      !start_http_transport(target_state, history, significant_events, owner_credentials, registry,
                            configuration, system_health, system_time, weather_snapshot,
                            mqtt_snapshot, network_snapshot, network_names)) {
    return false;
  }
  if (!register_routes(target_state)) {
    stop_status_server();
    return false;
  }
  log_server_started();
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
  target_state.manual_time_mailbox = {};
  target_state.network_names = {};
}

bool status_server_running() noexcept { return target_state.server != nullptr; }

void publish_status(const core::StationSnapshot* const snapshot) noexcept {
  // Publication may wait for at most one scheduler tick while a handler copies the previous model;
  // it never waits for socket I/O and keeps no per-client backlog.
  if (!take(target_state.station_mutex, kStationLockWaitTicks)) {
    return;
  }
  target_state.has_station = snapshot != nullptr;
  if (snapshot != nullptr) {
    target_state.snapshots->latest_station = *snapshot;
  }
  give(target_state.station_mutex);
}

void publish_driver_input_diagnostics(
    const core::DriverInputDiagnosticsSnapshot* const snapshot) noexcept {
  if (!take(target_state.station_mutex, kStationLockWaitTicks)) {
    return;
  }
  target_state.has_driver_input_diagnostics = snapshot != nullptr;
  if (snapshot != nullptr) {
    target_state.snapshots->latest_driver_input_diagnostics = *snapshot;
  }
  give(target_state.station_mutex);
}

void publish_inventory_diagnostics(
    const core::InventoryDiagnosticsSnapshot* const snapshot) noexcept {
  if (!take(target_state.station_mutex, kStationLockWaitTicks)) {
    return;
  }
  target_state.has_inventory_diagnostics = snapshot != nullptr;
  if (snapshot != nullptr) {
    target_state.snapshots->latest_inventory_diagnostics = *snapshot;
  }
  give(target_state.station_mutex);
}

void publish_maintenance_diagnostics(
    const core::MaintenanceDiagnosticsSnapshot* const snapshot) noexcept {
  if (!take(target_state.station_mutex, kStationLockWaitTicks)) {
    return;
  }
  target_state.has_maintenance_diagnostics = snapshot != nullptr;
  if (snapshot != nullptr) {
    target_state.snapshots->latest_maintenance_diagnostics = *snapshot;
  }
  give(target_state.station_mutex);
}

bool publish_configuration(const core::ConfigurationSnapshot* const snapshot) noexcept {
  if (!take(target_state.configuration_mutex, kStationLockWaitTicks)) {
    return false;
  }
  target_state.has_configuration = snapshot != nullptr;
  if (snapshot != nullptr) {
    target_state.latest_configuration = *snapshot;
  }
  give(target_state.configuration_mutex);
  return true;
}

bool publish_system_health(const core::SystemHealthSnapshot& snapshot) noexcept {
  if (!take(target_state.system_health_mutex, kStationLockWaitTicks)) {
    return false;
  }
  target_state.snapshots->latest_system_health = snapshot;
  give(target_state.system_health_mutex);
  return true;
}

void publish_system_time(const time::WallClockSnapshot& snapshot) noexcept {
  if (!take(target_state.system_health_mutex, kStationLockWaitTicks)) {
    return;
  }
  target_state.snapshots->latest_system_time = snapshot;
  give(target_state.system_health_mutex);
}

bool take_manual_time_request(ManualTimeSubmissionRequest& output,
                              const core::MonotonicTimeMs now_ms) noexcept {
  if (!take(target_state.manual_time_mutex, kStationLockWaitTicks)) {
    return false;
  }
  const bool available = target_state.manual_time_mailbox.take(output, now_ms);
  give(target_state.manual_time_mutex);
  return available;
}

void publish_manual_time_result(const std::uint64_t request_id,
                                const time::ManualTimeSynchronizationResult& result,
                                const core::MonotonicTimeMs now_ms) noexcept {
  if (!take(target_state.manual_time_mutex, kStationLockWaitTicks)) {
    return;
  }
  target_state.manual_time_mailbox.publish_result(request_id, result, now_ms);
  give(target_state.manual_time_mutex);
}

void publish_weather(const weather::WeatherSnapshot& snapshot) noexcept {
  if (!take(target_state.weather_mutex, kStationLockWaitTicks)) {
    return;
  }
  target_state.snapshots->latest_weather = snapshot;
  give(target_state.weather_mutex);
}

void publish_mqtt_diagnostics(const mqtt::PublisherDiagnostics& snapshot) noexcept {
  if (!take(target_state.system_health_mutex, kStationLockWaitTicks)) {
    return;
  }
  target_state.snapshots->latest_mqtt = snapshot;
  give(target_state.system_health_mutex);
}

void publish_ambient_light(const core::AmbientLightSnapshot& snapshot) noexcept {
  if (!take(target_state.system_health_mutex, kStationLockWaitTicks)) {
    return;
  }
  target_state.snapshots->latest_light = snapshot;
  give(target_state.system_health_mutex);
}

void publish_network_diagnostics(const network::NetworkDiagnosticsSnapshot& snapshot) noexcept {
  if (!take(target_state.system_health_mutex, kStationLockWaitTicks)) {
    return;
  }
  target_state.snapshots->latest_network = snapshot;
  give(target_state.system_health_mutex);
}

void publish_runtime_task_diagnostics(
    const core::StationLoopDiagnosticsSnapshot& station_loop,
    const core::RecurringTaskDiagnosticsSnapshot& weather_worker,
    const core::RecurringTaskDiagnosticsSnapshot& mqtt_worker) noexcept {
  if (!take(target_state.system_health_mutex, kStationLockWaitTicks)) {
    return;
  }
  target_state.snapshots->latest_station_loop = station_loop;
  target_state.snapshots->latest_weather_worker = weather_worker;
  target_state.snapshots->latest_mqtt_worker = mqtt_worker;
  give(target_state.system_health_mutex);
}

bool append_significant_event(const core::SignificantEvent event) noexcept {
  if (!take(target_state.significant_events_mutex, kRequestLockWaitTicks)) {
    return false;
  }
  if (target_state.significant_events == nullptr) {
    give(target_state.significant_events_mutex);
    return false;
  }
  const core::SignificantEventRingStatus status = target_state.significant_events->append(event);
  give(target_state.significant_events_mutex);
  return status == core::SignificantEventRingStatus::ok;
}

bool take_configuration_mutation_request(ConfigurationMutationSubmissionRequest& output) noexcept {
  if (!take(target_state.configuration_mutex, kStationLockWaitTicks)) {
    return false;
  }
  const bool available = target_state.configuration_mutation_mailbox.take(output);
  give(target_state.configuration_mutex);
  return available;
}

bool publish_configuration_mutation_result(const std::uint64_t request_id,
                                           const ConfigurationMutationStatus status,
                                           const std::uint64_t resulting_revision) noexcept {
  if (!take(target_state.configuration_mutex, kStationLockWaitTicks)) {
    return false;
  }
  target_state.configuration_mutation_mailbox.publish_result(request_id, status,
                                                             resulting_revision);
  give(target_state.configuration_mutex);
  return true;
}

bool take_network_configuration_request(NetworkConfigurationSubmissionRequest& output) noexcept {
  if (!take(target_state.network_configuration_mutex, kStationLockWaitTicks)) {
    return false;
  }
  const bool available = target_state.network_configuration_mailbox.take(output);
  give(target_state.network_configuration_mutex);
  return available;
}

void publish_network_configuration_start(
    const std::uint64_t request_id,
    const network::NetworkConfigurationStartResult& result) noexcept {
  if (!take(target_state.network_configuration_mutex, kStationLockWaitTicks)) {
    target_state.pending_network_start_id = request_id;
    target_state.pending_network_start = result;
    return;
  }
  target_state.network_configuration_mailbox.publish_start(request_id, result);
  give(target_state.network_configuration_mutex);
}

void publish_network_configuration_operation(
    const network::NetworkConfigurationOperationSnapshot& snapshot) noexcept {
  if (!take(target_state.network_configuration_mutex, kStationLockWaitTicks)) {
    return;
  }
  if (target_state.pending_network_start_id != 0U) {
    target_state.network_configuration_mailbox.publish_start(target_state.pending_network_start_id,
                                                             target_state.pending_network_start);
    target_state.pending_network_start_id = 0U;
  }
  target_state.network_configuration_mailbox.publish_operation(snapshot);
  give(target_state.network_configuration_mutex);
}

void enable_inventory_control() noexcept { target_state.inventory_control_available.store(true); }

bool take_inventory_control_request(InventoryControlSubmissionRequest& output) noexcept {
  if (!take(target_state.inventory_control_mutex, kStationLockWaitTicks)) {
    return false;
  }
  if (target_state.pending_inventory_result_id != 0U) {
    target_state.inventory_control_mailbox.publish_result(target_state.pending_inventory_result_id,
                                                          target_state.pending_inventory_result);
    target_state.pending_inventory_result_id = 0U;
  }
  const bool available = target_state.inventory_control_mailbox.take(output);
  give(target_state.inventory_control_mutex);
  return available;
}

void publish_inventory_control_result(const std::uint64_t request_id,
                                      const InventoryControlExecutionStatus status) noexcept {
  if (!take(target_state.inventory_control_mutex, kStationLockWaitTicks)) {
    target_state.pending_inventory_result_id = request_id;
    target_state.pending_inventory_result = status;
    return;
  }
  target_state.inventory_control_mailbox.publish_result(request_id, status);
  give(target_state.inventory_control_mutex);
}

bool take_maintenance_request(MaintenanceSubmissionRequest& output) noexcept {
  if (!take(target_state.maintenance_mutex, kStationLockWaitTicks)) {
    return false;
  }
  const bool available = target_state.maintenance_mailbox.take(output);
  give(target_state.maintenance_mutex);
  return available;
}

void publish_maintenance_admission(const std::uint64_t request_id,
                                   const core::OperationStatus status,
                                   const core::MonotonicTimeMs now_ms) noexcept {
  if (!take(target_state.maintenance_mutex, kStationLockWaitTicks)) {
    return;
  }
  target_state.maintenance_mailbox.publish_admission(request_id, status, now_ms);
  give(target_state.maintenance_mutex);
}

void publish_maintenance_progress(const std::uint64_t request_id,
                                  const core::MaintenanceDiagnostic& diagnostic) noexcept {
  if (!take(target_state.maintenance_mutex, kStationLockWaitTicks)) {
    return;
  }
  target_state.maintenance_mailbox.publish_progress(request_id, diagnostic);
  give(target_state.maintenance_mutex);
}

history::TrendHistoryStatus ingest_status_history(const core::StationSnapshot& snapshot) noexcept {
  if (!take(target_state.history_mutex, kStationLockWaitTicks)) {
    return history::TrendHistoryStatus::invalid_model;
  }
  if (target_state.history == nullptr) {
    give(target_state.history_mutex);
    return history::TrendHistoryStatus::invalid_model;
  }
  const history::TrendHistoryStatus status = target_state.history->ingest(snapshot);
  give(target_state.history_mutex);
  return status;
}

}  // namespace enenra::web
