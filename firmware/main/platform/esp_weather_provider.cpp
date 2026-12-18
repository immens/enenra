#include "platform/esp_weather_provider.h"

#include <algorithm>
#include <cerrno>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <span>

#include "esp_crt_bundle.h"
#include "esp_err.h"
#include "esp_http_client.h"
#include "esp_timer.h"
#include "esp_tls_errors.h"
#include "mbedtls/net_sockets.h"
#include "mbedtls/platform_util.h"
#include "mbedtls/ssl.h"

namespace enenra::station {
namespace {

constexpr TickType_t kWorkerRetryDelayTicks = pdMS_TO_TICKS(10U);

[[nodiscard]] bool would_block(const int result) noexcept {
  return result == ESP_TLS_ERR_SSL_WANT_READ || result == ESP_TLS_ERR_SSL_WANT_WRITE;
}

[[nodiscard]] std::uint64_t monotonic_ms() noexcept {
  return static_cast<std::uint64_t>(esp_timer_get_time()) / 1'000U;
}

// ESP-TLS owns the descriptor. Keep its nonblocking mbedTLS callbacks and observe
// only read counts after the request, without inspecting the encrypted buffer.
struct ResponseSocket {
  weather::TransferProgress& progress;
  std::uint64_t start_ms;
  mbedtls_net_context net{-1};

  void observe(esp_tls_t* client) noexcept {
    auto* ssl = static_cast<mbedtls_ssl_context*>(esp_tls_get_ssl_context(client));
    if (ssl == nullptr || esp_tls_get_conn_sockfd(client, &net.fd) != ESP_OK || net.fd < 0) {
      return;
    }
    progress.socket_bytes = 0U;
    mbedtls_ssl_set_bio(ssl, this, send, receive, nullptr);
  }

  static int send(void* context, const unsigned char* data, std::size_t size) noexcept {
    return mbedtls_net_send(&static_cast<ResponseSocket*>(context)->net, data, size);
  }

  static int receive(void* context, unsigned char* data, std::size_t size) noexcept {
    auto& socket = *static_cast<ResponseSocket*>(context);
    const int count = mbedtls_net_recv(&socket.net, data, size);
    auto& progress = socket.progress;
    progress.socket_want_bytes = 0U;
    if (count > 0) {
      progress.socket_bytes += static_cast<std::uint32_t>(count);
      progress.socket_bytes_since_http += static_cast<std::uint32_t>(count);
      progress.socket_last_byte_ms = weather::TransferProgress::offset_ms(
          core::monotonic_elapsed(monotonic_ms(), socket.start_ms));
    } else if (count == MBEDTLS_ERR_SSL_WANT_READ) {
      if (progress.socket_waits != UINT16_MAX) {
        ++progress.socket_waits;
      }
      progress.socket_want_bytes =
          static_cast<std::uint16_t>(std::min<std::size_t>(size, UINT16_MAX));
    }
    return count;
  }
};

}  // namespace

bool WeatherProvider::initialize() noexcept {
  if (initialized_) {
    return true;
  }
  result_queue_ =
      xQueueCreateStatic(1U, sizeof(WorkerResult), result_storage_.data(), &result_queue_storage_);
  if (result_queue_ == nullptr) {
    return false;
  }
  task_ = xTaskCreateStaticPinnedToCore(worker_entry, "weather", kWorkerStackBytes, this,
                                        kWorkerPriority, task_stack_.data(), &task_storage_,
                                        kWorkerCore);
  initialized_ = task_ != nullptr;
  return initialized_;
}

const weather::WeatherProfile* WeatherProvider::profile(
    const weather::ProviderId provider) const noexcept {
  const auto* protocol = weather::find_weather_protocol(provider);
  return protocol == nullptr ? nullptr : &protocol->profile();
}

bool WeatherProvider::start(const weather::ForecastRequest& request) noexcept {
  const auto* selected = profile(request.provider);
  if (!initialized_ || request_active_ || request.generation == 0U || selected == nullptr ||
      selected->requires_key != !request.api_key.view().empty()) {
    return false;
  }
  WorkerResult stale{};
  static_cast<void>(xQueueReceive(result_queue_, &stale, 0U));
  generation_ = request.generation;
  taskENTER_CRITICAL(&state_lock_);
  active_generation_ = generation_;
  pending_command_ = request;
  taskEXIT_CRITICAL(&state_lock_);
  request_active_ = true;
  xTaskNotifyGive(task_);
  return true;
}

weather::ProviderPollStatus WeatherProvider::poll(weather::ProviderResult& output) noexcept {
  if (!request_active_) {
    return weather::ProviderPollStatus::idle;
  }
  WorkerResult completed{};
  if (xQueueReceive(result_queue_, &completed, 0U) != pdPASS) {
    return weather::ProviderPollStatus::pending;
  }
  if (completed.generation != generation_) {
    return weather::ProviderPollStatus::pending;
  }
  output = completed;
  request_active_ = false;
  invalidate_command();
  return weather::ProviderPollStatus::complete;
}

void WeatherProvider::cancel() noexcept {
  invalidate_command();
  request_active_ = false;
  WorkerResult stale{};
  static_cast<void>(xQueueReceive(result_queue_, &stale, 0U));
}

core::RecurringTaskDiagnosticsSnapshot WeatherProvider::diagnostics() const noexcept {
  core::RecurringTaskDiagnosticsSnapshot result{};
  taskENTER_CRITICAL(&state_lock_);
  result.available = diagnostics_available_;
  if (!result.available) {
    taskEXIT_CRITICAL(&state_lock_);
    return result;
  }
  result.task_stack.total_bytes = kWorkerStackBytes;
  result.task_stack.minimum_free_bytes = minimum_free_stack_bytes_;
  result.task_execution.observed_core = static_cast<std::uint8_t>(observed_core_);
  result.task_execution.priority = static_cast<std::uint8_t>(effective_priority_);
  taskEXIT_CRITICAL(&state_lock_);
  result.task_stack.peak_used_percent_hundredths = core::used_percent_hundredths(
      result.task_stack.total_bytes, result.task_stack.minimum_free_bytes);
  result.task_execution.affinity_core = static_cast<std::int8_t>(kWorkerCore);
  return result;
}

void WeatherProvider::worker_entry(void* const context) noexcept {
  static_cast<WeatherProvider*>(context)->worker_loop();
}

void WeatherProvider::worker_loop() noexcept {
  while (true) {
    capture_worker_diagnostics();
    WorkerCommand command{};
    static_cast<void>(ulTaskNotifyTake(pdTRUE, portMAX_DELAY));
    taskENTER_CRITICAL(&state_lock_);
    command = pending_command_;
    pending_command_.generation = 0U;
    pending_command_.api_key.clear_sensitive();
    taskEXIT_CRITICAL(&state_lock_);
    if (command.generation != 0U && active_generation() == command.generation) {
      execute(command);
    }
    mbedtls_platform_zeroize(&command.api_key, sizeof(command.api_key));
  }
}

void WeatherProvider::execute(const WorkerCommand& command) noexcept {
  WorkerResult result{.generation = command.generation};
  const auto* protocol = weather::find_weather_protocol(command.provider);
  if (protocol == nullptr) {
    result.status = weather::ProviderResultStatus::internal_error;
    publish(result);
    return;
  }
  auto request_status = protocol->build_url(command.query, storage_->url);
  const auto path = weather::validated_forecast_path(*protocol, storage_->url);
  const auto capacity = protocol->payload_capacity();
  auto body = std::span{reinterpret_cast<char*>(storage_->payload.data()),
                        weather::kMaximumForecastRequestBodyBytes};
  std::size_t body_size{};
  if (request_status == weather::ForecastCodecStatus::ok) {
    request_status = protocol->build_json_body(command.query, body, body_size);
  }
  if (request_status != weather::ForecastCodecStatus::ok || path.empty() || capacity == 0U ||
      capacity > storage_->payload.size() || body_size > body.size() ||
      !weather::valid_forecast_authentication(protocol->authentication(), command.api_key.view())) {
    result.status = weather::ProviderResultStatus::internal_error;
    result.detail = static_cast<std::uint32_t>(request_status);
    publish(result);
    return;
  }

  response_.reset(std::span(storage_->payload).first(capacity));
  request_deadline_ms_ = core::monotonic_deadline_after(monotonic_ms(), kRequestDeadlineMs);
  client_ = esp_tls_init();
  if (client_ == nullptr) {
    result.status = weather::ProviderResultStatus::internal_error;
    result.detail = static_cast<std::uint32_t>(ESP_ERR_NO_MEM);
    publish(result);
    return;
  }

  auto& progress = result.transfer;
  // The callback context lives through complete(), including ESP-TLS teardown.
  ResponseSocket socket{progress, request_deadline_ms_ - kRequestDeadlineMs};
  esp_err_t status = connect_and_send(command, *protocol, path, {body.data(), body_size});
  if (status == ESP_OK) {
    socket.observe(client_);
    status = receive(command, progress);
  }
  if (!request_current(command)) {
    status = ESP_ERR_HTTP_READ_TIMEOUT;
  }
  complete(status, *protocol, command.query, result);
  capture_worker_diagnostics();
  progress.minimum_free_stack_bytes = minimum_free_stack_bytes_;
  progress.body_bytes = static_cast<std::uint32_t>(response_.size());
  progress.content_length = response_.content_length();
  progress.complete = response_.complete();
  progress.elapsed_ms = elapsed_ms();
  if (result.status == weather::ProviderResultStatus::success && !request_current(command)) {
    result.status = weather::ProviderResultStatus::timeout;
    result.detail = static_cast<std::uint32_t>(ESP_ERR_HTTP_READ_TIMEOUT);
  }
  publish(result);
}

std::uint32_t WeatherProvider::elapsed_ms() const noexcept {
  const auto start = request_deadline_ms_ - kRequestDeadlineMs;
  return static_cast<std::uint32_t>(core::monotonic_elapsed(monotonic_ms(), start));
}

bool WeatherProvider::request_current(const WorkerCommand& command) const noexcept {
  return active_generation() == command.generation && monotonic_ms() < request_deadline_ms_;
}

esp_err_t WeatherProvider::send(const WorkerCommand& command,
                                const std::string_view bytes) noexcept {
  std::size_t sent = 0U;
  while (sent < bytes.size() && request_current(command)) {
    const int count =
        static_cast<int>(esp_tls_conn_write(client_, bytes.data() + sent, bytes.size() - sent));
    if (count > 0) {
      sent += static_cast<std::size_t>(count);
    } else if (!would_block(count)) {
      return ESP_ERR_HTTP_WRITE_DATA;
    } else {
      vTaskDelay(kWorkerRetryDelayTicks);
    }
  }
  return request_current(command) ? ESP_OK : ESP_ERR_HTTP_READ_TIMEOUT;
}

esp_err_t WeatherProvider::connect_and_send(const WorkerCommand& command,
                                            const weather::IForecastProtocol& protocol,
                                            const std::string_view path,
                                            const std::string_view body) noexcept {
  esp_tls_cfg_t configuration{};
  configuration.crt_bundle_attach = esp_crt_bundle_attach;
  // In the pinned ESP-TLS async connector, select() mutates its stored fd_sets. Returning from a
  // short select timeout can therefore leave later retries watching empty sets forever. Let the
  // isolated worker spend the request's complete bounded deadline on this one connect step; body
  // progression remains non-blocking and cancellation is checked between all later steps.
  configuration.timeout_ms = static_cast<int>(kRequestDeadlineMs);
  configuration.non_block = true;
  const auto host = protocol.host();
  int connected = 0;
  while (connected == 0 && request_current(command)) {
    connected = esp_tls_conn_new_async(host.data(), static_cast<int>(host.size()), 443,
                                       &configuration, client_);
    if (connected == 0) {
      vTaskDelay(kWorkerRetryDelayTicks);
    }
  }
  if (!request_current(command)) {
    return ESP_ERR_HTTP_READ_TIMEOUT;
  }
  if (connected < 0) {
    return ESP_ERR_HTTP_CONNECT;
  }
  return send_request(command, protocol, path, body);
}

esp_err_t WeatherProvider::send_request(const WorkerCommand& command,
                                        const weather::IForecastProtocol& protocol,
                                        const std::string_view path,
                                        const std::string_view body) noexcept {
  using weather::ForecastKeyLocation;
  const auto auth = protocol.authentication();
  const bool query_key = auth.location == ForecastKeyLocation::query;
  const std::string_view separator = path.find('?') == std::string_view::npos ? "?" : "&";
  const std::array<std::string_view, 3> prefix{body.empty() ? "GET " : "POST ", path,
                                               query_key ? separator : ""};
  auto status = send_parts(command, prefix);
  if (status == ESP_OK && query_key) {
    status = send_query_key(command, auth.name);
  }
  if (status != ESP_OK) {
    return status;
  }
  const std::array<std::string_view, 3> headers{
      " HTTP/1.1\r\nHost: ", protocol.host(),
      "\r\nAccept: application/json\r\nConnection: close\r\n"};
  status = send_parts(command, headers);
  if (status == ESP_OK && auth.location == ForecastKeyLocation::header) {
    status = send_parts(
        command, std::array<std::string_view, 4>{auth.name, ": ", command.api_key.view(), "\r\n"});
  }
  if (status != ESP_OK) {
    return status;
  }
  return body.empty() ? send(command, "\r\n") : send_json_body(command, body);
}

esp_err_t WeatherProvider::send_parts(const WorkerCommand& command,
                                      const std::span<const std::string_view> parts) noexcept {
  for (const auto part : parts) {
    const auto status = send(command, part);
    if (status != ESP_OK) {
      return status;
    }
  }
  return ESP_OK;
}

esp_err_t WeatherProvider::send_json_body(const WorkerCommand& command,
                                          const std::string_view body) noexcept {
  std::array<char, 80> header{};
  const int size =
      std::snprintf(header.data(), header.size(),
                    "Content-Type: application/json\r\nContent-Length: %zu\r\n\r\n", body.size());
  if (size < 0 || static_cast<std::size_t>(size) >= header.size()) {
    return ESP_ERR_INVALID_SIZE;
  }
  return send_parts(command,
                    std::array<std::string_view, 2>{
                        std::string_view{header.data(), static_cast<std::size_t>(size)}, body});
}

esp_err_t WeatherProvider::send_query_key(const WorkerCommand& command,
                                          const std::string_view parameter) noexcept {
  auto status = send(command, parameter);
  if (status == ESP_OK) {
    status = send(command, "=");
  }
  auto remaining = command.api_key.view();
  while (status == ESP_OK && !remaining.empty()) {
    const auto count = weather::encode_query_value(remaining, receive_buffer_);
    status = send(command, {receive_buffer_.data(), count});
    mbedtls_platform_zeroize(receive_buffer_.data(), count);
  }
  return status;
}

esp_err_t WeatherProvider::receive(const WorkerCommand& command,
                                   weather::TransferProgress& progress) noexcept {
  auto previous = elapsed_ms();
  progress.sent_ms = weather::TransferProgress::offset_ms(previous);
  while (request_current(command)) {
    errno = 0;
    const int count = static_cast<int>(
        esp_tls_conn_read(client_, receive_buffer_.data(), receive_buffer_.size()));
    const auto now = elapsed_ms();
    progress.max_poll_gap_ms = std::max(progress.max_poll_gap_ms, now - previous);
    previous = now;
    if (!request_current(command)) {
      return ESP_ERR_HTTP_READ_TIMEOUT;
    }
    if (count > 0) {
      if (!response_.receive({receive_buffer_.data(), static_cast<std::size_t>(count)}, now,
                             progress)) {
        return ESP_ERR_HTTP_INCOMPLETE_DATA;
      }
      if (response_.complete()) {
        return ESP_OK;
      }
    } else if (count == 0) {
      return response_.finish() ? ESP_OK : ESP_ERR_HTTP_INCOMPLETE_DATA;
    } else if (!would_block(count)) {
      return ESP_ERR_MBEDTLS_SSL_READ_FAILED;
    } else {
      ++progress.read_waits;
      vTaskDelay(kWorkerRetryDelayTicks);
    }
  }
  progress.max_poll_gap_ms = std::max(progress.max_poll_gap_ms, elapsed_ms() - previous);
  return ESP_ERR_HTTP_READ_TIMEOUT;
}

void WeatherProvider::publish(const WorkerResult& result) noexcept {
  if (active_generation() != result.generation) {
    return;
  }
  static_cast<void>(xQueueOverwrite(result_queue_, &result));
}

void WeatherProvider::capture_worker_diagnostics() noexcept {
  const std::uint32_t free_bytes = uxTaskGetStackHighWaterMark(nullptr);
  taskENTER_CRITICAL(&state_lock_);
  minimum_free_stack_bytes_ = std::min(minimum_free_stack_bytes_, free_bytes);
  observed_core_ = static_cast<std::uint32_t>(xPortGetCoreID());
  effective_priority_ = static_cast<std::uint32_t>(uxTaskPriorityGet(nullptr));
  diagnostics_available_ = true;
  taskEXIT_CRITICAL(&state_lock_);
}

std::uint32_t WeatherProvider::active_generation() const noexcept {
  taskENTER_CRITICAL(&state_lock_);
  const std::uint32_t result = active_generation_;
  taskEXIT_CRITICAL(&state_lock_);
  return result;
}

void WeatherProvider::invalidate_command() noexcept {
  taskENTER_CRITICAL(&state_lock_);
  active_generation_ = 0U;
  pending_command_.generation = 0U;
  pending_command_.api_key.clear_sensitive();
  taskEXIT_CRITICAL(&state_lock_);
}

void WeatherProvider::complete(const esp_err_t status, const weather::IForecastProtocol& protocol,
                               const weather::ForecastQuery& query, WorkerResult& result) noexcept {
  result.retry_after_seconds = response_.retry_after_seconds();
  result.http_status = response_.status();
  if (status == ESP_ERR_HTTP_READ_TIMEOUT) {
    result.status = classify_transport_error(status, result);
  } else if (result.http_status == 401U) {
    result.status = weather::ProviderResultStatus::authentication_failed;
  } else if (result.http_status == 429U) {
    result.status = weather::ProviderResultStatus::rate_limited;
  } else if (response_.oversized()) {
    result.status = weather::ProviderResultStatus::response_too_large;
    result.detail = response_.overflow_bytes();
  } else if (status != ESP_OK) {
    result.status = classify_transport_error(status, result);
  } else if (result.http_status != 200U) {
    result.status = weather::ProviderResultStatus::http_error;
  } else {
    const auto parsed = protocol.decode(
        std::span<std::uint8_t>{storage_->payload.data(), response_.size()}, query, result.data);
    if (parsed == weather::ForecastCodecStatus::ok) {
      result.status = weather::ProviderResultStatus::success;
    } else if (parsed == weather::ForecastCodecStatus::provider_error) {
      result.status = weather::ProviderResultStatus::provider_error;
    } else if (parsed == weather::ForecastCodecStatus::location_unavailable) {
      result.status = weather::ProviderResultStatus::location_unavailable;
    } else {
      result.status = weather::ProviderResultStatus::payload_invalid;
      result.detail = static_cast<std::uint32_t>(parsed);
    }
  }
  if (status == ESP_OK && result.http_status >= 400U && result.http_status < 500U) {
    protocol.classify_http_error({storage_->payload.data(), response_.size()}, query, result);
  }
  cleanup();
}

weather::ProviderResultStatus WeatherProvider::classify_transport_error(
    const esp_err_t status, WorkerResult& result) noexcept {
  auto& detail = result.detail;
  if (status == ESP_ERR_HTTP_INCOMPLETE_DATA) {
    // A parser/EOF failure is not the errno left by an earlier nonblocking socket retry.
    detail = static_cast<std::uint32_t>(status);
    return weather::ProviderResultStatus::payload_invalid;
  }
  // A retry that exhausted our deadline is not a terminal socket failure.
  const int socket_error = status == ESP_ERR_HTTP_READ_TIMEOUT ? 0 : errno;
  int tls_code{};
  int tls_flags{};
  esp_tls_error_handle_t error_handle{};
  if (client_ != nullptr) {
    static_cast<void>(esp_tls_get_error_handle(client_, &error_handle));
  }
  const esp_err_t tls_error = error_handle == nullptr ? ESP_OK
                                                      : esp_tls_get_and_clear_last_error(
                                                            error_handle, &tls_code, &tls_flags);
  // ESP-TLS captures -ret during handshake; restore the TLS library's original signed error.
  result.transport_error = {.tls_code = tls_code > 0 ? -tls_code : tls_code,
                            .certificate_flags = static_cast<std::uint32_t>(tls_flags),
                            .socket_errno = socket_error};
  if (tls_error != ESP_OK) {
    detail = static_cast<std::uint32_t>(tls_error);
  } else if (tls_code != 0) {
    detail = static_cast<std::uint32_t>(tls_code);
  } else if (tls_flags != 0) {
    detail = static_cast<std::uint32_t>(tls_flags);
  } else if (socket_error != 0) {
    detail = static_cast<std::uint32_t>(socket_error);
  } else {
    detail = static_cast<std::uint32_t>(status);
  }
  if (tls_error == ESP_ERR_ESP_TLS_CANNOT_RESOLVE_HOSTNAME) {
    return weather::ProviderResultStatus::dns_failed;
  }
  if (status == ESP_ERR_HTTP_READ_TIMEOUT || (tls_error == ESP_OK && socket_error == ETIMEDOUT) ||
      tls_error == ESP_ERR_ESP_TLS_CONNECTION_TIMEOUT ||
      tls_error == ESP_ERR_ESP_TLS_SERVER_HANDSHAKE_TIMEOUT) {
    return weather::ProviderResultStatus::timeout;
  }
  if (tls_error != ESP_OK && tls_error != ESP_ERR_ESP_TLS_FAILED_CONNECT_TO_HOST) {
    return weather::ProviderResultStatus::tls_failed;
  }
  return weather::ProviderResultStatus::connection_failed;
}

void WeatherProvider::cleanup() noexcept {
  if (client_ != nullptr) {
    static_cast<void>(esp_tls_conn_destroy(client_));
    client_ = nullptr;
  }
}

}  // namespace enenra::station
