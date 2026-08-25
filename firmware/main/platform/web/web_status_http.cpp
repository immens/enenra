#include <array>
#include <cinttypes>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <optional>
#include <span>
#include <string_view>

#include "enenra/platform/platform_diagnostics.h"
#include "enenra/web/configuration_api.h"
#include "enenra/web/owner_password_api.h"
#include "enenra/web/platform_diagnostics_api.h"
#include "enenra/web/status_api.h"
#include "enenra/web/status_runtime.h"
#include "enenra/web/system_health_api.h"
#include "enenra/web/web_assets.h"
#include "esp_http_server.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"

namespace enenra::web {
namespace {

constexpr char kLogTag[] = "web_status";
constexpr std::size_t kMaximumEntityHeaderBytes = 40U;
constexpr std::size_t kMaximumContentTypeHeaderBytes = 64U;
constexpr std::size_t kMaximumRequestMarkerHeaderBytes = 8U;
constexpr std::size_t kMaximumHostHeaderBytes = 96U;
constexpr std::size_t kMaximumOriginHeaderBytes = 160U;
constexpr std::size_t kMaximumStaticAdapterBytes = 18U * 1'024U;
constexpr std::uint32_t kWebTaskStackBytes = 6'144U;
constexpr TickType_t kStationLockWaitTicks = 1U;
constexpr TickType_t kRequestLockWaitTicks = pdMS_TO_TICKS(10U);

struct TargetState {
  history::TrendHistoryService* history{};
  auth::OwnerCredentialService* owner_credentials{};
  httpd_handle_t server{};
  StaticSemaphore_t station_mutex_storage{};
  StaticSemaphore_t history_mutex_storage{};
  StaticSemaphore_t configuration_mutex_storage{};
  StaticSemaphore_t system_health_mutex_storage{};
  SemaphoreHandle_t station_mutex{};
  SemaphoreHandle_t history_mutex{};
  SemaphoreHandle_t configuration_mutex{};
  SemaphoreHandle_t system_health_mutex{};
  const core::ConfigurationRegistry* configuration_registry{};
  core::StationSnapshot latest_station{};
  core::StationSnapshot request_station{};
  core::ConfigurationSnapshot latest_configuration{};
  core::ConfigurationSnapshot request_configuration{};
  core::SystemHealthSnapshot latest_system_health{};
  core::SystemHealthSnapshot request_system_health{};
  core::StationLoopDiagnosticsSnapshot latest_station_loop{};
  core::StationLoopDiagnosticsSnapshot request_station_loop{};
  std::array<std::uint8_t, kMaximumOwnerPasswordRequestBytes> owner_password_body{};
  std::array<char, kMaximumContentTypeHeaderBytes> content_type_header{};
  std::array<char, kMaximumRequestMarkerHeaderBytes> request_marker_header{};
  std::array<char, kMaximumHostHeaderBytes> host_header{};
  std::array<char, kMaximumOriginHeaderBytes> origin_header{};
  std::uint64_t authentication_revision{};
  bool has_station{};
  bool has_configuration{};
};

static_assert(sizeof(TargetState) <= kMaximumStaticAdapterBytes,
              "The Web status adapter exceeded its fixed static-RAM bound");

struct HistoryRequestContext {
  TargetState* state{};
  history::TrendHistorySnapshot snapshot{};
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
  if (httpd_resp_set_status(request, "304 Not Modified") != ESP_OK ||
      httpd_resp_set_hdr(request, "ETag", entity.c_str()) != ESP_OK) {
    return ESP_FAIL;
  }
  return httpd_resp_send(request, nullptr, 0U);
}

[[nodiscard]] esp_err_t send_temporarily_unavailable(httpd_req_t* const request) noexcept {
  constexpr std::string_view body{"Status snapshot temporarily unavailable"};
  if (httpd_resp_set_status(request, "503 Service Unavailable") != ESP_OK ||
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

[[nodiscard]] esp_err_t send_guard_failure(httpd_req_t* const request,
                                           const WebMutationGuardStatus status) noexcept {
  switch (status) {
    case WebMutationGuardStatus::method_not_allowed:
      if (httpd_resp_set_hdr(request, "Allow", "POST") != ESP_OK) {
        return ESP_FAIL;
      }
      return send_status_json(request, "405 Method Not Allowed", "request_rejected");
    case WebMutationGuardStatus::unsupported_media_type:
      return send_status_json(request, "415 Unsupported Media Type", "request_rejected");
    case WebMutationGuardStatus::missing_request_header:
    case WebMutationGuardStatus::invalid_host:
    case WebMutationGuardStatus::cross_origin:
      return send_status_json(request, "403 Forbidden", "request_rejected");
    case WebMutationGuardStatus::ok:
      break;
  }
  return ESP_FAIL;
}

[[nodiscard]] esp_err_t send_owner_password_result(httpd_req_t* const request,
                                                   const OwnerPasswordHttpResult result) noexcept {
  const std::string_view token = to_string(result.status);
  switch (result.status) {
    case OwnerPasswordHttpStatus::ok:
      return send_status_json(request, "200 OK", token);
    case OwnerPasswordHttpStatus::bad_request:
      return send_status_json(request, "400 Bad Request", token);
    case OwnerPasswordHttpStatus::authentication_failed:
      return send_status_json(request, "401 Unauthorized", token);
    case OwnerPasswordHttpStatus::state_conflict:
      return send_status_json(request, "409 Conflict", token);
    case OwnerPasswordHttpStatus::too_many_requests:
      return send_status_json(request, "429 Too Many Requests", token, result.retry_after_seconds);
    case OwnerPasswordHttpStatus::temporarily_unavailable:
      return send_status_json(request, "503 Service Unavailable", token, 1U);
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
    case OwnerPasswordTransaction::remove:
      return "remove";
  }
  return "invalid";
}

[[nodiscard]] esp_err_t captive_fallback_handler(httpd_req_t* const request,
                                                 const httpd_err_code_t error) noexcept {
  if (error != HTTPD_404_NOT_FOUND) {
    return ESP_FAIL;
  }
  constexpr std::string_view body{
      "<!doctype html><meta charset=utf-8><title>Enenra</title>"
      "<p><a href=\"/\">Open Enenra</a></p>"};
  if (httpd_resp_set_status(request, "302 Found") != ESP_OK ||
      httpd_resp_set_hdr(request, "Location", "/") != ESP_OK ||
      httpd_resp_set_hdr(request, "Cache-Control", "no-store, max-age=0") != ESP_OK ||
      httpd_resp_set_hdr(request, "Pragma", "no-cache") != ESP_OK ||
      httpd_resp_set_type(request, "text/html; charset=utf-8") != ESP_OK) {
    return ESP_FAIL;
  }
  return httpd_resp_send(request, body.data(), body.size());
}

[[nodiscard]] bool copy_station(TargetState& state, core::StationSnapshot& output,
                                bool& available) noexcept {
  if (!take(state.station_mutex, kRequestLockWaitTicks)) {
    return false;
  }
  available = state.has_station;
  if (available) {
    output = state.latest_station;
  }
  give(state.station_mutex);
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
  output = state.latest_system_health;
  output.revision += state.authentication_revision;
  give(state.system_health_mutex);
  if (state.owner_credentials != nullptr) {
    output.authentication =
        auth::owner_credential_health(state.owner_credentials->snapshot(monotonic_ms()));
  }
  return true;
}

[[nodiscard]] bool copy_station_loop(TargetState& state,
                                     core::StationLoopDiagnosticsSnapshot& output) noexcept {
  if (!take(state.system_health_mutex, kRequestLockWaitTicks)) {
    return false;
  }
  output = state.latest_station_loop;
  give(state.system_health_mutex);
  return true;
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
        httpd_resp_set_hdr(request, "Cache-Control", "no-cache") != ESP_OK) {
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
  bool available = false;
  if (!copy_station(state, state.request_station, available)) {
    return send_temporarily_unavailable(request);
  }
  const std::uint64_t generation = available ? state.request_station.generation : 0U;
  const WebEntityTag entity = station_entity_tag(generation);
  if (request_matches(request, entity)) {
    return send_not_modified(request, entity);
  }
  if (begin_json(request, entity) != ESP_OK) {
    return ESP_FAIL;
  }
  const WebStatusApiStatus status =
      stream_station_json(available ? &state.request_station : nullptr, monotonic_ms(),
                          {.context = request, .write = response_chunk});
  if (status != WebStatusApiStatus::ok) {
    return ESP_FAIL;
  }
  return httpd_resp_send_chunk(request, nullptr, 0U);
}

[[nodiscard]] esp_err_t history_handler(httpd_req_t* const request) noexcept {
  auto& state = *static_cast<TargetState*>(request->user_ctx);
  HistoryRequestContext context{.state = &state};
  if (!capture_history(state, context.snapshot)) {
    return send_temporarily_unavailable(request);
  }
  const WebEntityTag entity = history_entity_tag(context.snapshot.revision);
  if (request_matches(request, entity)) {
    return send_not_modified(request, entity);
  }
  if (begin_json(request, entity) != ESP_OK) {
    return ESP_FAIL;
  }
  const WebStatusApiStatus status = stream_history_json(
      {.context = &context, .snapshot = history_snapshot, .read_bucket = history_bucket},
      {.context = request, .write = response_chunk});
  if (status != WebStatusApiStatus::ok) {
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

[[nodiscard]] bool receive_owner_password_body(httpd_req_t* const request, TargetState& state,
                                               std::span<std::uint8_t>& output) noexcept {
  if (request->content_len <= 0 ||
      static_cast<std::size_t>(request->content_len) > state.owner_password_body.size()) {
    return false;
  }
  output = {state.owner_password_body.data(), static_cast<std::size_t>(request->content_len)};
  std::size_t received = 0U;
  while (received < output.size()) {
    const int chunk = httpd_req_recv(request, reinterpret_cast<char*>(output.data() + received),
                                     output.size() - received);
    if (chunk <= 0) {
      return false;
    }
    received += static_cast<std::size_t>(chunk);
  }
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
    return send_status_json(request, "503 Service Unavailable", "temporarily_unavailable", 1U);
  }

  CapturedMutationHeaders headers{};
  if (!capture_mutation_headers(request, state, headers)) {
    log_owner_password_request_rejected(transaction, "header_bound");
    return send_status_json(request, "400 Bad Request", "request_rejected");
  }
  const WebMutationGuardStatus guard = validate_web_mutation({
      .post_method = request->method == HTTP_POST,
      .content_type = headers.content_type,
      .request_header = headers.request_marker,
      .host = headers.host,
      .origin = headers.origin,
  });
  if (guard != WebMutationGuardStatus::ok) {
    log_owner_password_request_rejected(transaction, to_string(guard));
    return send_guard_failure(request, guard);
  }

  state.owner_credentials->scrub_plaintext(state.owner_password_body);
  PlaintextBodyScope plaintext_scope{*state.owner_credentials, state.owner_password_body};
  std::span<std::uint8_t> body;
  if (!receive_owner_password_body(request, state, body)) {
    const char* status_line =
        request->content_len > static_cast<ssize_t>(state.owner_password_body.size())
            ? "413 Payload Too Large"
            : "400 Bad Request";
    log_owner_password_request_rejected(transaction, "body_bound");
    return send_status_json(request, status_line, "request_rejected");
  }

  ParsedOwnerPasswordRequest parsed{};
  const OwnerPasswordParseStatus parsed_status =
      parse_owner_password_request(transaction, body, parsed);
  if (parsed_status != OwnerPasswordParseStatus::ok) {
    log_owner_password_request_rejected(transaction, to_string(parsed_status));
    return send_status_json(request, "400 Bad Request", "request_rejected");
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

[[nodiscard]] esp_err_t owner_password_remove_handler(httpd_req_t* const request) noexcept {
  return owner_password_handler(request, OwnerPasswordTransaction::remove);
}

[[nodiscard]] esp_err_t system_health_handler(httpd_req_t* const request) noexcept {
  auto& state = *static_cast<TargetState*>(request->user_ctx);
  if (!copy_system_health(state, state.request_system_health)) {
    return send_temporarily_unavailable(request);
  }
  const WebEntityTag entity = system_health_entity_tag(state.request_system_health.revision);
  if (request_matches(request, entity)) {
    return send_not_modified(request, entity);
  }
  if (begin_json(request, entity) != ESP_OK) {
    return ESP_FAIL;
  }
  const WebStatusApiStatus status = stream_system_health_json(
      state.request_system_health, monotonic_ms(), {.context = request, .write = response_chunk});
  if (status != WebStatusApiStatus::ok) {
    return ESP_FAIL;
  }
  return httpd_resp_send_chunk(request, nullptr, 0U);
}

[[nodiscard]] esp_err_t platform_diagnostics_handler(httpd_req_t* const request) noexcept {
  core::PlatformDiagnosticsSnapshot snapshot{};
  auto& state = *static_cast<TargetState*>(request->user_ctx);
  if (!platform::capture_platform_diagnostics(kWebTaskStackBytes, snapshot) ||
      !copy_station_loop(state, state.request_station_loop)) {
    return send_temporarily_unavailable(request);
  }
  snapshot.station_loop = state.request_station_loop;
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
  return state.station_mutex != nullptr && state.history_mutex != nullptr &&
         state.configuration_mutex != nullptr && state.system_health_mutex != nullptr;
}

[[nodiscard]] bool start_http_transport(TargetState& state, history::TrendHistoryService& history,
                                        auth::OwnerCredentialService& owner_credentials,
                                        const core::ConfigurationRegistry& registry,
                                        const core::ConfigurationSnapshot* const snapshot,
                                        const core::SystemHealthSnapshot& system_health) noexcept {
  state.history = &history;
  state.owner_credentials = &owner_credentials;
  state.configuration_registry = &registry;
  state.authentication_revision = 0U;
  state.has_configuration = snapshot != nullptr;
  if (snapshot != nullptr) {
    state.latest_configuration = *snapshot;
  }
  state.latest_system_health = system_health;
  httpd_config_t configuration = HTTPD_DEFAULT_CONFIG();
  configuration.max_open_sockets = 6U;
  configuration.max_uri_handlers = 11U;
  configuration.stack_size = kWebTaskStackBytes;
  configuration.recv_wait_timeout = 5U;
  configuration.send_wait_timeout = 5U;
  configuration.lru_purge_enable = false;
  if (httpd_start(&state.server, &configuration) == ESP_OK) {
    return true;
  }
  state.server = nullptr;
  state.history = nullptr;
  state.owner_credentials = nullptr;
  state.configuration_registry = nullptr;
  state.has_configuration = false;
  return false;
}

[[nodiscard]] bool register_routes(TargetState& state) noexcept {
  const std::array<httpd_uri_t, 11> routes{{
      {.uri = "/", .method = HTTP_GET, .handler = asset_handler, .user_ctx = &state},
      {.uri = "/assets/index.css",
       .method = HTTP_GET,
       .handler = asset_handler,
       .user_ctx = &state},
      {.uri = "/assets/index.js", .method = HTTP_GET, .handler = asset_handler, .user_ctx = &state},
      {.uri = "/api/station", .method = HTTP_GET, .handler = station_handler, .user_ctx = &state},
      {.uri = "/api/history", .method = HTTP_GET, .handler = history_handler, .user_ctx = &state},
      {.uri = "/api/config",
       .method = HTTP_GET,
       .handler = configuration_handler,
       .user_ctx = &state},
      {.uri = "/api/owner-password/create",
       .method = HTTP_POST,
       .handler = owner_password_create_handler,
       .user_ctx = &state},
      {.uri = "/api/owner-password/replace",
       .method = HTTP_POST,
       .handler = owner_password_replace_handler,
       .user_ctx = &state},
      {.uri = "/api/owner-password/remove",
       .method = HTTP_POST,
       .handler = owner_password_remove_handler,
       .user_ctx = &state},
      {.uri = "/api/diagnostics/system",
       .method = HTTP_GET,
       .handler = system_health_handler,
       .user_ctx = &state},
      {.uri = "/api/diagnostics/platform",
       .method = HTTP_GET,
       .handler = platform_diagnostics_handler,
       .user_ctx = &state},
  }};
  for (const httpd_uri_t& route : routes) {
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
      "event=web_status.started connections=6 routes=11 captive_fallback=redirect mutations=3");
}

}  // namespace

bool start_status_server(history::TrendHistoryService& history,
                         auth::OwnerCredentialService& owner_credentials,
                         const core::ConfigurationRegistry& registry,
                         const core::ConfigurationSnapshot* const configuration,
                         const core::SystemHealthSnapshot& system_health) noexcept {
  if (target_state.server != nullptr) {
    return target_state.history == &history &&
           target_state.owner_credentials == &owner_credentials &&
           target_state.configuration_registry == &registry;
  }
  if (!ensure_mutexes(target_state) ||
      !start_http_transport(target_state, history, owner_credentials, registry, configuration,
                            system_health)) {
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
  target_state.owner_credentials = nullptr;
  target_state.configuration_registry = nullptr;
  target_state.authentication_revision = 0U;
  target_state.has_configuration = false;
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
    target_state.latest_station = *snapshot;
  }
  give(target_state.station_mutex);
}

void publish_configuration(const core::ConfigurationSnapshot* const snapshot) noexcept {
  if (!take(target_state.configuration_mutex, kStationLockWaitTicks)) {
    return;
  }
  target_state.has_configuration = snapshot != nullptr;
  if (snapshot != nullptr) {
    target_state.latest_configuration = *snapshot;
  }
  give(target_state.configuration_mutex);
}

void publish_system_health(const core::SystemHealthSnapshot& snapshot) noexcept {
  if (!take(target_state.system_health_mutex, kStationLockWaitTicks)) {
    return;
  }
  target_state.latest_system_health = snapshot;
  give(target_state.system_health_mutex);
}

void publish_station_loop_diagnostics(
    const core::StationLoopDiagnosticsSnapshot& snapshot) noexcept {
  if (!take(target_state.system_health_mutex, kStationLockWaitTicks)) {
    return;
  }
  target_state.latest_station_loop = snapshot;
  give(target_state.system_health_mutex);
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
