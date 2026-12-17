#include <algorithm>
#include <array>
#include <cinttypes>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <optional>
#include <span>
#include <string_view>

#include "enenra/web/http_authority.h"
#include "enenra/web/owner_password_api.h"
#include "esp_log.h"
#include "http_transport.h"
#include "lwip/sockets.h"
#include "web_status_http_internal.h"

namespace enenra::web::http_detail {
namespace {

constexpr char kHttpOk[] = "200 OK";
constexpr char kHttpAccepted[] = "202 Accepted";
constexpr char kHttpUnauthorized[] = "401 Unauthorized";
constexpr char kHttpMethodNotAllowed[] = "405 Method Not Allowed";
constexpr char kHttpConflict[] = "409 Conflict";
constexpr char kHttpPayloadTooLarge[] = "413 Payload Too Large";
constexpr char kHttpUnsupportedMediaType[] = "415 Unsupported Media Type";
constexpr char kHttpTooManyRequests[] = "429 Too Many Requests";
constexpr std::string_view kStatusTemporarilyUnavailable{"temporarily_unavailable"};
constexpr std::string_view kStatusAuthenticationFailed{"authentication_failed"};
constexpr std::string_view kStatusTooManyRequests{"too_many_requests"};
constexpr std::string_view kStatusOperationInProgress{"operation_in_progress"};
constexpr std::size_t kMaximumInternalAdapterBytes = 28U * 1'024U;
constexpr std::size_t kMaximumMutationRequestBytes =
    std::max({kMaximumOwnerPasswordRequestBytes, kMaximumNetworkConfigurationRequestBytes,
              kMaximumConfigurationMutationRequestBytes, kMaximumInventoryControlRequestBytes,
              kMaximumMaintenanceRequestBytes, kMaximumManualTimeRequestBytes});
std::array<std::uint8_t, kMaximumMutationRequestBytes> mutation_body;
static_assert(sizeof(TargetState) + sizeof(mutation_body) <= kMaximumInternalAdapterBytes,
              "The Web status adapter exceeded its fixed internal-SRAM bound");

class PlaintextBodyScope final {
 public:
  explicit PlaintextBodyScope(auth::OwnerCredentialService& service) noexcept
      : service_(&service) {}
  ~PlaintextBodyScope() {
    if (receiving_) {
      service_->scrub_plaintext(mutation_body);
    }
  }

  void prepare_receive() noexcept {
    service_->scrub_plaintext(mutation_body);
    receiving_ = true;
  }

  PlaintextBodyScope(const PlaintextBodyScope&) noexcept = delete;
  PlaintextBodyScope& operator=(const PlaintextBodyScope&) noexcept = delete;

 private:
  auth::OwnerCredentialService* service_{};
  bool receiving_{};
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

struct MutationReceiptDelivery {
  esp_err_t response_status;
  bool settled;
};

// Keep the reservation private to the HTTP handler until the receipt send finishes.
template <typename Mailbox>
[[nodiscard]] MutationReceiptDelivery deliver_mutation_receipt(
    httpd_req_t* const request, Mailbox& mailbox, const SemaphoreHandle_t held_mutex,
    const std::uint64_t request_id, const std::uint64_t client_request_id) noexcept {
  const esp_err_t response_status = send_mutation_accepted(request, request_id, client_request_id);
  const bool settled = response_status == ESP_OK ? mailbox.release_to_station(request_id)
                                                 : mailbox.cancel_submission(request_id);
  give(held_mutex);
  return {response_status, settled};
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

struct MutationIntakeRejection {
  const char* reason;
  const char* status_line{kHttpBadRequest};
  WebMutationGuardStatus guard{WebMutationGuardStatus::ok};

  [[nodiscard]] esp_err_t send(httpd_req_t* const request, const char* const allow) const noexcept {
    return guard == WebMutationGuardStatus::ok
               ? send_status_json(request, status_line, kStatusRequestRejected)
               : send_guard_failure(request, guard, allow);
  }
};

[[nodiscard]] std::optional<MutationIntakeRejection> receive_guarded_mutation_body(
    httpd_req_t* const request, TargetState& state, const httpd_method_t method,
    const std::size_t maximum, PlaintextBodyScope& plaintext,
    std::span<std::uint8_t>& body) noexcept {
  CapturedMutationHeaders headers{};
  if (!capture_mutation_headers(request, state, headers)) {
    return MutationIntakeRejection{.reason = "header_bound"};
  }
  const auto guard = validate_web_mutation({
      .method_allowed = request->method == method,
      .content_type = headers.content_type,
      .request_header = headers.request_marker,
      .host = headers.host,
      .origin = headers.origin,
  });
  if (guard != WebMutationGuardStatus::ok) {
    return MutationIntakeRejection{.reason = to_string(guard), .guard = guard};
  }

  plaintext.prepare_receive();
  if (!receive_mutation_body(request, maximum, body)) {
    return MutationIntakeRejection{
        .reason = "body_bound",
        .status_line = request->content_len > static_cast<ssize_t>(maximum) ? kHttpPayloadTooLarge
                                                                            : kHttpBadRequest,
    };
  }
  return std::nullopt;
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

  PlaintextBodyScope plaintext_scope{*state.owner_credentials};
  std::span<std::uint8_t> body;
  if (const auto rejection = receive_guarded_mutation_body(
          request, state, HTTP_POST, kMaximumOwnerPasswordRequestBytes, plaintext_scope, body)) {
    log_owner_password_request_rejected(transaction, rejection->reason);
    return rejection->send(request, "POST");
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

}  // namespace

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

  PlaintextBodyScope plaintext_scope{*state.owner_credentials};
  std::span<std::uint8_t> body;
  if (const auto rejection = receive_guarded_mutation_body(
          request, state, HTTP_PATCH, kMaximumConfigurationMutationRequestBytes, plaintext_scope,
          body)) {
    ESP_LOGW(kLogTag, "event=configuration.request_rejected reason=%s", rejection->reason);
    return rejection->send(request, "PATCH");
  }
  ConfigurationRequestScope request_scope{state};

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
  const auto [response_status, settled] = deliver_mutation_receipt(
      request, state.configuration_mutation_mailbox, state.configuration_mutex,
      submitted.request_id, parsed.client_request_id);
  if (!settled) {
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

// ESP-IDF logging macros expand to nested level checks.
// NOLINTNEXTLINE(readability-function-cognitive-complexity)
[[nodiscard]] esp_err_t network_configuration_submit_handler(
    httpd_req_t* const request, const network::NetworkConfigurationChange change) noexcept {
  auto& state = *static_cast<TargetState*>(request->user_ctx);
  const std::string_view change_name = to_string(change);
  if (state.owner_credentials == nullptr) {
    return send_status_json(request, kHttpServiceUnavailable, kStatusTemporarilyUnavailable, 1U);
  }

  PlaintextBodyScope plaintext_scope{*state.owner_credentials};
  std::span<std::uint8_t> body;
  if (const auto rejection = receive_guarded_mutation_body(request, state, HTTP_POST,
                                                           kMaximumNetworkConfigurationRequestBytes,
                                                           plaintext_scope, body)) {
    ESP_LOGW(kLogTag, "event=network_configuration.request_rejected change=%.*s reason=%s",
             static_cast<int>(change_name.size()), change_name.data(), rejection->reason);
    return rejection->send(request, "POST");
  }
  NetworkRequestScope request_scope{state};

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

  if (!take(state.configuration_mutex, kRequestLockWaitTicks)) {
    return send_status_json(request, kHttpServiceUnavailable, kStatusTemporarilyUnavailable, 1U);
  }
  const bool candidate_ready =
      state.has_configuration &&
      compose_network_configuration_candidate(change, parsed, state.latest_configuration,
                                              state.merged_network_configuration) ==
          network::NetworkConfigurationStatus::ok;
  give(state.configuration_mutex);
  if (!candidate_ready) {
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
  const auto [response_status, settled] = deliver_mutation_receipt(
      request, state.network_configuration_mailbox, state.network_configuration_mutex,
      submitted.request_id, parsed.client_request_id);
  if (!settled) {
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

// Parsing and authorization run in the HTTP task; the station task owns SystemControl.
// NOLINTNEXTLINE(readability-function-cognitive-complexity)
[[nodiscard]] esp_err_t inventory_control_handler(httpd_req_t* const request,
                                                  const InventoryControlCommand command) noexcept {
  auto& state = *static_cast<TargetState*>(request->user_ctx);
  if (state.owner_credentials == nullptr) {
    return send_status_json(request, kHttpServiceUnavailable, kStatusTemporarilyUnavailable, 1U);
  }
  PlaintextBodyScope plaintext_scope{*state.owner_credentials};
  std::span<std::uint8_t> body;
  if (const auto rejection = receive_guarded_mutation_body(
          request, state, HTTP_POST, kMaximumInventoryControlRequestBytes, plaintext_scope, body)) {
    ESP_LOGW(kLogTag, "event=inventory_control.request_rejected command=%s reason=%s",
             to_string(command), rejection->reason);
    return rejection->send(request, "POST");
  }
  ParsedInventoryControlRequest parsed{};
  const InventoryControlParseStatus parsed_status = parse_inventory_control_request(body, parsed);
  if (parsed_status != InventoryControlParseStatus::ok ||
      (command == InventoryControlCommand::rescan) != (parsed.proposal_id == 0U)) {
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
      command, parsed.expected_generation, parsed.client_request_id, parsed.proposal_id);
  if (submitted.status != InventoryControlSubmitStatus::accepted) {
    give(state.inventory_control_mutex);
    ESP_LOGW(kLogTag,
             "event=inventory_control.request_rejected command=%s reason=operation_in_progress",
             to_string(command));
    return send_status_json(request, kHttpConflict, kStatusOperationInProgress, 1U);
  }
  const auto [response_status, settled] = deliver_mutation_receipt(
      request, state.inventory_control_mailbox, state.inventory_control_mutex, submitted.request_id,
      parsed.client_request_id);
  if (!settled) {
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

// Parsing and authorization run in the HTTP task; the station task owns driver operations.
// NOLINTNEXTLINE(readability-function-cognitive-complexity)
[[nodiscard]] esp_err_t maintenance_execute_handler(httpd_req_t* const request) noexcept {
  auto& state = *static_cast<TargetState*>(request->user_ctx);
  if (state.owner_credentials == nullptr) {
    return send_status_json(request, kHttpServiceUnavailable, kStatusTemporarilyUnavailable, 1U);
  }
  PlaintextBodyScope plaintext_scope{*state.owner_credentials};
  std::span<std::uint8_t> body;
  if (const auto rejection = receive_guarded_mutation_body(
          request, state, HTTP_POST, kMaximumMaintenanceRequestBytes, plaintext_scope, body)) {
    ESP_LOGW(kLogTag, "event=maintenance.request_rejected reason=%s", rejection->reason);
    return rejection->send(request, "POST");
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
  const auto [response_status, settled] =
      deliver_mutation_receipt(request, state.maintenance_mailbox, state.maintenance_mutex,
                               submitted.request_id, parsed.client_request_id);
  if (!settled) {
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

// ESP-IDF logging macros expand the authorization and receipt failure paths.
// NOLINTNEXTLINE(readability-function-cognitive-complexity)
[[nodiscard]] esp_err_t manual_time_synchronize_handler(httpd_req_t* const request) noexcept {
  auto& state = *static_cast<TargetState*>(request->user_ctx);
  if (state.owner_credentials == nullptr) {
    return send_status_json(request, kHttpServiceUnavailable, kStatusTemporarilyUnavailable, 1U);
  }
  PlaintextBodyScope plaintext_scope{*state.owner_credentials};
  std::span<std::uint8_t> body;
  if (const auto rejection = receive_guarded_mutation_body(
          request, state, HTTP_POST, kMaximumManualTimeRequestBytes, plaintext_scope, body)) {
    ESP_LOGW(kLogTag, "event=manual_time.request_rejected reason=%s", rejection->reason);
    return rejection->send(request, "POST");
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
  const auto [response_status, settled] =
      deliver_mutation_receipt(request, state.manual_time_mailbox, state.manual_time_mutex,
                               submitted.request_id, parsed.client_request_id);
  if (!settled) {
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

}  // namespace enenra::web::http_detail
