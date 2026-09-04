#include "platform/open_meteo_provider.h"

#include <algorithm>
#include <cerrno>
#include <cstdint>
#include <cstring>
#include <limits>
#include <span>

#include "esp_crt_bundle.h"
#include "esp_err.h"
#include "esp_timer.h"
#include "esp_tls_errors.h"

namespace enenra::station {
namespace {

constexpr TickType_t kWorkerRetryDelayTicks = pdMS_TO_TICKS(10U);

[[nodiscard]] bool ascii_equal_case_insensitive(const char* left, const char* right) noexcept {
  if (left == nullptr || right == nullptr) {
    return false;
  }
  while (*left != '\0' && *right != '\0') {
    const auto lower = [](const unsigned char value) {
      return value >= 'A' && value <= 'Z' ? static_cast<unsigned char>(value + ('a' - 'A')) : value;
    };
    if (lower(static_cast<unsigned char>(*left)) != lower(static_cast<unsigned char>(*right))) {
      return false;
    }
    ++left;
    ++right;
  }
  return *left == '\0' && *right == '\0';
}

[[nodiscard]] bool parse_delay_seconds(const char* value, std::uint32_t& output) noexcept {
  if (value == nullptr || *value == '\0') {
    return false;
  }
  std::uint64_t parsed{};
  for (const char* current = value; *current != '\0'; ++current) {
    if (*current < '0' || *current > '9') {
      return false;
    }
    parsed = parsed * 10U + static_cast<unsigned>(*current - '0');
    if (parsed > std::numeric_limits<std::uint32_t>::max()) {
      return false;
    }
  }
  output = static_cast<std::uint32_t>(parsed);
  return true;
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

  payload_size_ = 0U;
  retry_after_seconds_ = 0U;
  payload_overflow_ = false;
  esp_http_client_config_t configuration{};
  configuration.url = storage_->url.c_str();
  configuration.event_handler = event_handler;
  configuration.user_data = this;
  configuration.crt_bundle_attach = esp_crt_bundle_attach;
  configuration.timeout_ms = kTransportStepTimeoutMs;
  configuration.buffer_size = 1'024;
  configuration.buffer_size_tx = 512;
  configuration.disable_auto_redirect = true;
  configuration.is_async = true;
  client_ = esp_http_client_init(&configuration);
  if (client_ == nullptr) {
    result.status = weather::ProviderResultStatus::internal_error;
    result.detail = static_cast<std::uint32_t>(ESP_ERR_NO_MEM);
    publish(command, result);
    return;
  }

  const std::uint64_t started_ms = monotonic_ms();
  while (active_generation() == command.generation) {
    const esp_err_t status = esp_http_client_perform(client_);
    capture_worker_diagnostics();
    if (status != ESP_ERR_HTTP_EAGAIN && status != ESP_ERR_HTTP_CONNECTING) {
      complete(status, result);
      publish(command, result);
      return;
    }
    if (monotonic_ms() - started_ms >= kRequestDeadlineMs) {
      result.status = weather::ProviderResultStatus::timeout;
      result.detail = static_cast<std::uint32_t>(ESP_ERR_HTTP_READ_TIMEOUT);
      cleanup();
      publish(command, result);
      return;
    }
    vTaskDelay(kWorkerRetryDelayTicks);
  }
  cleanup();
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

esp_err_t EspOpenMeteoProvider::event_handler(esp_http_client_event_t* const event) noexcept {
  if (event == nullptr || event->user_data == nullptr) {
    return ESP_ERR_INVALID_ARG;
  }
  auto& self = *static_cast<EspOpenMeteoProvider*>(event->user_data);
  if (event->event_id == HTTP_EVENT_ON_HEADER) {
    self.capture_header(*event);
  } else if (event->event_id == HTTP_EVENT_ON_DATA) {
    self.capture_data(static_cast<const char*>(event->data), event->data_len);
  }
  return ESP_OK;
}

void EspOpenMeteoProvider::capture_header(const esp_http_client_event_t& event) noexcept {
  if (ascii_equal_case_insensitive(event.header_key, "Retry-After")) {
    std::uint32_t parsed{};
    if (parse_delay_seconds(event.header_value, parsed)) {
      retry_after_seconds_ = parsed;
    }
  }
}

void EspOpenMeteoProvider::capture_data(const char* const data, const int size) noexcept {
  if (data == nullptr || size <= 0 || payload_overflow_) {
    return;
  }
  const std::size_t count = static_cast<std::size_t>(size);
  if (count > storage_->payload.size() - payload_size_) {
    payload_overflow_ = true;
    return;
  }
  std::memcpy(storage_->payload.data() + payload_size_, data, count);
  payload_size_ += count;
}

void EspOpenMeteoProvider::complete(const esp_err_t status,
                                    weather::ProviderResult& result) noexcept {
  result.retry_after_seconds = retry_after_seconds_;
  if (status != ESP_OK) {
    result.status = classify_transport_error(status, result.detail);
  } else {
    const int http_status = esp_http_client_get_status_code(client_);
    result.http_status = http_status > 0 && http_status <= std::numeric_limits<std::uint16_t>::max()
                             ? static_cast<std::uint16_t>(http_status)
                             : 0U;
    if (http_status == 429) {
      result.status = weather::ProviderResultStatus::rate_limited;
    } else if (http_status != 200) {
      result.status = weather::ProviderResultStatus::http_error;
    } else if (payload_overflow_) {
      result.status = weather::ProviderResultStatus::response_too_large;
    } else {
      const weather::OpenMeteoCodecStatus parsed = weather::parse_open_meteo_forecast(
          std::span<std::uint8_t>{storage_->payload.data(), payload_size_}, result.data);
      result.status = parsed == weather::OpenMeteoCodecStatus::ok
                          ? weather::ProviderResultStatus::success
                          : weather::ProviderResultStatus::payload_invalid;
      result.detail = static_cast<std::uint32_t>(parsed);
    }
  }
  cleanup();
}

weather::ProviderResultStatus EspOpenMeteoProvider::classify_transport_error(
    const esp_err_t status, std::uint32_t& detail) noexcept {
  const int socket_error = client_ == nullptr ? 0 : esp_http_client_get_errno(client_);
  int tls_code{};
  int tls_flags{};
  const esp_err_t tls_error = client_ == nullptr ? ESP_OK
                                                 : esp_http_client_get_and_clear_last_tls_error(
                                                       client_, &tls_code, &tls_flags);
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
    static_cast<void>(esp_http_client_cleanup(client_));
    client_ = nullptr;
  }
}

}  // namespace enenra::station
