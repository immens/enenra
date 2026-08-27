#include "platform/open_meteo_provider.h"

#include <algorithm>
#include <cerrno>
#include <cstdint>
#include <cstring>
#include <limits>
#include <span>

#include "esp_crt_bundle.h"
#include "esp_err.h"
#include "esp_tls_errors.h"

namespace enenra::station {
namespace {

constexpr int kRequestTimeoutMs = 15'000;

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

}  // namespace

EspOpenMeteoProvider::~EspOpenMeteoProvider() { cleanup(); }

bool EspOpenMeteoProvider::start(const weather::ForecastRequest& request) noexcept {
  if (client_ != nullptr || result_ready_ ||
      weather::build_open_meteo_forecast_url(request, storage_->url) !=
          weather::OpenMeteoCodecStatus::ok) {
    return false;
  }
  payload_size_ = 0U;
  retry_after_seconds_ = 0U;
  payload_overflow_ = false;
  storage_->result = {};

  esp_http_client_config_t configuration{};
  configuration.url = storage_->url.c_str();
  configuration.event_handler = event_handler;
  configuration.user_data = this;
  configuration.crt_bundle_attach = esp_crt_bundle_attach;
  configuration.timeout_ms = kRequestTimeoutMs;
  configuration.buffer_size = 1'024;
  configuration.buffer_size_tx = 512;
  configuration.disable_auto_redirect = true;
  configuration.is_async = true;
  client_ = esp_http_client_init(&configuration);
  return client_ != nullptr;
}

weather::ProviderPollStatus EspOpenMeteoProvider::poll(weather::ProviderResult& output) noexcept {
  if (result_ready_) {
    output = storage_->result;
    result_ready_ = false;
    return weather::ProviderPollStatus::complete;
  }
  if (client_ == nullptr) {
    return weather::ProviderPollStatus::idle;
  }
  const esp_err_t status = esp_http_client_perform(client_);
  if (status == ESP_ERR_HTTP_EAGAIN || status == ESP_ERR_HTTP_CONNECTING) {
    return weather::ProviderPollStatus::pending;
  }
  complete(status);
  output = storage_->result;
  result_ready_ = false;
  return weather::ProviderPollStatus::complete;
}

void EspOpenMeteoProvider::cancel() noexcept {
  cleanup();
  payload_size_ = 0U;
  retry_after_seconds_ = 0U;
  payload_overflow_ = false;
  result_ready_ = false;
  storage_->result = {};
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

void EspOpenMeteoProvider::complete(const esp_err_t status) noexcept {
  weather::ProviderResult result{};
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
  storage_->result = result;
  result_ready_ = true;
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
