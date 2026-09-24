#include "platform/open_meteo_provider.h"

#include <algorithm>
#include <cerrno>
#include <cstdint>
#include <cstring>
#include <limits>
#include <span>

#include "esp_crt_bundle.h"
#include "esp_err.h"
#include "esp_http_client.h"
#include "esp_timer.h"
#include "esp_tls_errors.h"

namespace enenra::station {
namespace {

constexpr TickType_t kWorkerRetryDelayTicks = pdMS_TO_TICKS(10U);

[[nodiscard]] bool would_block(const int result) noexcept {
  return result == ESP_TLS_ERR_SSL_WANT_READ || result == ESP_TLS_ERR_SSL_WANT_WRITE;
}

[[nodiscard]] std::uint64_t monotonic_ms() noexcept {
  return static_cast<std::uint64_t>(esp_timer_get_time()) / 1'000U;
}

}  // namespace

bool EspOpenMeteoProvider::initialize() noexcept {
  if (initialized_) {
    return true;
  }
  command_queue_ = xQueueCreateStatic(1U, sizeof(WorkerCommand), command_storage_.data(),
                                      &command_queue_storage_);
  result_queue_ =
      xQueueCreateStatic(1U, sizeof(WorkerResult), result_storage_.data(), &result_queue_storage_);
  if (command_queue_ == nullptr || result_queue_ == nullptr) {
    return false;
  }
  task_ = xTaskCreateStaticPinnedToCore(worker_entry, "weather", kWorkerStackBytes, this,
                                        kWorkerPriority, task_stack_.data(), &task_storage_,
                                        kWorkerCore);
  initialized_ = task_ != nullptr;
  return initialized_;
}

bool EspOpenMeteoProvider::start(const weather::ForecastRequest& request) noexcept {
  if (!initialized_ || request_active_) {
    return false;
  }
  WorkerResult stale{};
  static_cast<void>(xQueueReceive(result_queue_, &stale, 0U));
  generation_ = generation_ == std::numeric_limits<std::uint32_t>::max() ? 1U : generation_ + 1U;
  const WorkerCommand command{.request = request, .generation = generation_};
  set_active_generation(generation_);
  if (xQueueOverwrite(command_queue_, &command) != pdPASS) {
    set_active_generation(0U);
    return false;
  }
  request_active_ = true;
  return true;
}

weather::ProviderPollStatus EspOpenMeteoProvider::poll(weather::ProviderResult& output) noexcept {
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
  output = completed.result;
  request_active_ = false;
  set_active_generation(0U);
  return weather::ProviderPollStatus::complete;
}

void EspOpenMeteoProvider::cancel() noexcept {
  set_active_generation(0U);
  request_active_ = false;
  WorkerResult stale{};
  static_cast<void>(xQueueReceive(result_queue_, &stale, 0U));
}

core::RecurringTaskDiagnosticsSnapshot EspOpenMeteoProvider::diagnostics() const noexcept {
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

void EspOpenMeteoProvider::worker_entry(void* const context) noexcept {
  static_cast<EspOpenMeteoProvider*>(context)->worker_loop();
}

void EspOpenMeteoProvider::worker_loop() noexcept {
  while (true) {
    capture_worker_diagnostics();
    WorkerCommand command{};
    if (xQueueReceive(command_queue_, &command, portMAX_DELAY) == pdPASS &&
        active_generation() == command.generation) {
      execute(command);
    }
  }
}

void EspOpenMeteoProvider::execute(const WorkerCommand& command) noexcept {
  weather::ProviderResult result{};
  const weather::OpenMeteoCodecStatus url_status =
      weather::build_open_meteo_forecast_url(command.request, storage_->url);
  if (url_status != weather::OpenMeteoCodecStatus::ok) {
    result.status = weather::ProviderResultStatus::internal_error;
    result.detail = static_cast<std::uint32_t>(url_status);
    publish(command, result);
    return;
  }

  response_.reset(storage_->payload);
  request_deadline_ms_ = core::monotonic_deadline_after(monotonic_ms(), kRequestDeadlineMs);
  client_ = esp_tls_init();
  if (client_ == nullptr) {
    result.status = weather::ProviderResultStatus::internal_error;
    result.detail = static_cast<std::uint32_t>(ESP_ERR_NO_MEM);
    publish(command, result);
    return;
  }

  esp_err_t status = transfer(command);
  capture_worker_diagnostics();
  if (!request_current(command)) {
    status = ESP_ERR_HTTP_READ_TIMEOUT;
  }
  complete(status, result);
  publish(command, result);  // Also rejects cancelled generations after cleanup.
}

bool EspOpenMeteoProvider::request_current(const WorkerCommand& command) const noexcept {
  return active_generation() == command.generation && monotonic_ms() < request_deadline_ms_;
}

esp_err_t EspOpenMeteoProvider::send(const WorkerCommand& command,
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

esp_err_t EspOpenMeteoProvider::transfer(const WorkerCommand& command) noexcept {
  esp_tls_cfg_t configuration{};
  configuration.crt_bundle_attach = esp_crt_bundle_attach;
  // In the pinned ESP-TLS async connector, select() mutates its stored fd_sets. Returning from a
  // short select timeout can therefore leave later retries watching empty sets forever. Let the
  // isolated worker spend the request's complete bounded deadline on this one connect step; body
  // progression remains non-blocking and cancellation is checked between all later steps.
  configuration.timeout_ms = static_cast<int>(kRequestDeadlineMs);
  configuration.non_block = true;
  int connected = 0;
  while (connected == 0 && request_current(command)) {
    connected = esp_tls_conn_http_new_async(storage_->url.c_str(), &configuration, client_);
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
  // The codec owns the fixed HTTPS endpoint. No redirect, alternate host or HTTP implementation
  // here.
  const std::string_view url = storage_->url.view();
  constexpr std::string_view scheme = "https://";
  const auto path = url.find('/', scheme.size());
  if (!url.starts_with(scheme) || path == std::string_view::npos) {
    return ESP_ERR_INVALID_ARG;
  }
  const std::array<std::string_view, 5> request{
      {"GET ", url.substr(path),
       " HTTP/1.1\r\nHost: ", url.substr(scheme.size(), path - scheme.size()),
       "\r\nAccept: application/json\r\nConnection: close\r\n\r\n"}};
  for (const auto part : request) {
    const auto status = send(command, part);
    if (status != ESP_OK) {
      return status;
    }
  }
  return receive(command);
}

esp_err_t EspOpenMeteoProvider::receive(const WorkerCommand& command) noexcept {
  while (request_current(command)) {
    const int count = static_cast<int>(
        esp_tls_conn_read(client_, receive_buffer_.data(), receive_buffer_.size()));
    if (!request_current(command)) {
      return ESP_ERR_HTTP_READ_TIMEOUT;
    }
    if (count > 0) {
      if (!response_.feed({receive_buffer_.data(), static_cast<std::size_t>(count)})) {
        return ESP_ERR_HTTP_INCOMPLETE_DATA;
      }
      if (response_.complete()) {
        return ESP_OK;
      }
    } else if (count == 0) {
      return response_.finish() ? ESP_OK : ESP_ERR_HTTP_INCOMPLETE_DATA;
    } else if (!would_block(count)) {
      return ESP_ERR_HTTP_FETCH_HEADER;
    } else {
      vTaskDelay(kWorkerRetryDelayTicks);
    }
  }
  return ESP_ERR_HTTP_READ_TIMEOUT;
}

void EspOpenMeteoProvider::publish(const WorkerCommand& command,
                                   const weather::ProviderResult& result) noexcept {
  if (active_generation() != command.generation) {
    return;
  }
  const WorkerResult completed{.result = result, .generation = command.generation};
  static_cast<void>(xQueueOverwrite(result_queue_, &completed));
}

void EspOpenMeteoProvider::capture_worker_diagnostics() noexcept {
  const std::uint32_t free_bytes = uxTaskGetStackHighWaterMark(nullptr);
  taskENTER_CRITICAL(&state_lock_);
  minimum_free_stack_bytes_ = std::min(minimum_free_stack_bytes_, free_bytes);
  observed_core_ = static_cast<std::uint32_t>(xPortGetCoreID());
  effective_priority_ = static_cast<std::uint32_t>(uxTaskPriorityGet(nullptr));
  diagnostics_available_ = true;
  taskEXIT_CRITICAL(&state_lock_);
}

std::uint32_t EspOpenMeteoProvider::active_generation() const noexcept {
  taskENTER_CRITICAL(&state_lock_);
  const std::uint32_t result = active_generation_;
  taskEXIT_CRITICAL(&state_lock_);
  return result;
}

void EspOpenMeteoProvider::set_active_generation(const std::uint32_t generation) noexcept {
  taskENTER_CRITICAL(&state_lock_);
  active_generation_ = generation;
  taskEXIT_CRITICAL(&state_lock_);
}

void EspOpenMeteoProvider::complete(const esp_err_t status,
                                    weather::ProviderResult& result) noexcept {
  result.retry_after_seconds = response_.retry_after_seconds();
  result.http_status = response_.status();
  if (status == ESP_ERR_HTTP_READ_TIMEOUT) {
    result.status = weather::ProviderResultStatus::timeout;
    result.detail = static_cast<std::uint32_t>(status);
  } else if (result.http_status == 429U) {
    result.status = weather::ProviderResultStatus::rate_limited;
  } else if (response_.oversized()) {
    result.status = weather::ProviderResultStatus::response_too_large;
  } else if (status != ESP_OK) {
    result.status = classify_transport_error(status, result.detail);
  } else if (result.http_status != 200U) {
    result.status = weather::ProviderResultStatus::http_error;
  } else {
    const weather::OpenMeteoCodecStatus parsed = weather::parse_open_meteo_forecast(
        std::span<std::uint8_t>{storage_->payload.data(), response_.size()}, result.data);
    result.status = parsed == weather::OpenMeteoCodecStatus::ok
                        ? weather::ProviderResultStatus::success
                        : weather::ProviderResultStatus::payload_invalid;
    result.detail = static_cast<std::uint32_t>(parsed);
  }
  cleanup();
}

weather::ProviderResultStatus EspOpenMeteoProvider::classify_transport_error(
    const esp_err_t status, std::uint32_t& detail) noexcept {
  if (status == ESP_ERR_HTTP_INCOMPLETE_DATA) {
    // A parser/EOF failure is not the errno left by an earlier nonblocking socket retry.
    detail = static_cast<std::uint32_t>(status);
    return weather::ProviderResultStatus::payload_invalid;
  }
  const int socket_error = errno;
  int tls_code{};
  int tls_flags{};
  esp_tls_error_handle_t error_handle{};
  if (client_ != nullptr) {
    static_cast<void>(esp_tls_get_error_handle(client_, &error_handle));
  }
  const esp_err_t tls_error = error_handle == nullptr ? ESP_OK
                                                      : esp_tls_get_and_clear_last_error(
                                                            error_handle, &tls_code, &tls_flags);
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
  if (status == ESP_ERR_HTTP_READ_TIMEOUT || socket_error == ETIMEDOUT ||
      tls_error == ESP_ERR_ESP_TLS_CONNECTION_TIMEOUT ||
      tls_error == ESP_ERR_ESP_TLS_SERVER_HANDSHAKE_TIMEOUT) {
    return weather::ProviderResultStatus::timeout;
  }
  if (tls_error != ESP_OK && tls_error != ESP_ERR_ESP_TLS_FAILED_CONNECT_TO_HOST) {
    return weather::ProviderResultStatus::tls_failed;
  }
  return weather::ProviderResultStatus::connection_failed;
}

void EspOpenMeteoProvider::cleanup() noexcept {
  if (client_ != nullptr) {
    static_cast<void>(esp_tls_conn_destroy(client_));
    client_ = nullptr;
  }
}

}  // namespace enenra::station
