#include "esp_mqtt_platform.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <string_view>

#include "esp_err.h"
#include "esp_event.h"

namespace enenra::station {
namespace {

[[nodiscard]] mqtt::PlatformResult platform_error(const esp_err_t error) noexcept {
  return {.status = error == ESP_ERR_INVALID_ARG ? mqtt::PlatformStatus::invalid_configuration
                                                 : mqtt::PlatformStatus::command_failed,
          .detail = static_cast<std::uint32_t>(error)};
}

[[nodiscard]] std::uint32_t mqtt_error_detail(const esp_mqtt_event_handle_t event) noexcept {
  if (event == nullptr || event->error_handle == nullptr) {
    return 0U;
  }
  const esp_mqtt_error_codes_t& error = *event->error_handle;
  if (error.esp_tls_last_esp_err != ESP_OK) {
    return static_cast<std::uint32_t>(error.esp_tls_last_esp_err);
  }
  if (error.esp_transport_sock_errno != 0) {
    return static_cast<std::uint32_t>(error.esp_transport_sock_errno);
  }
  return (static_cast<std::uint32_t>(error.error_type) << 16U) |
         static_cast<std::uint32_t>(error.connect_return_code);
}

}  // namespace

EspMqttPlatform::~EspMqttPlatform() { static_cast<void>(stop(false)); }

mqtt::PlatformResult EspMqttPlatform::start(const mqtt::ConnectionParameters& parameters) noexcept {
  if (client_ != nullptr || parameters.broker_host.empty() || parameters.client_id.empty() ||
      parameters.state_topic.empty() || parameters.availability_topic.empty() ||
      parameters.broker_port == 0U || parameters.keep_alive_seconds == 0U ||
      parameters.reconnect_timeout_ms == 0U ||
      (!parameters.password.empty() && parameters.username.empty()) ||
      !broker_host_.assign(parameters.broker_host) || !username_.assign(parameters.username) ||
      !password_.assign(parameters.password) || !client_id_.assign(parameters.client_id) ||
      !state_topic_.assign(parameters.state_topic) ||
      !availability_topic_.assign(parameters.availability_topic)) {
    return {.status = mqtt::PlatformStatus::invalid_configuration};
  }

  esp_mqtt_client_config_t configuration{};
  configuration.task.priority = 5;  // DEC-175; core selection is in the shared sdkconfig defaults.
  configuration.broker.address.hostname = broker_host_.c_str();
  configuration.broker.address.transport = MQTT_TRANSPORT_OVER_TCP;
  configuration.broker.address.port = parameters.broker_port;
  configuration.credentials.client_id = client_id_.c_str();
  configuration.credentials.username = username_.view().empty() ? nullptr : username_.c_str();
  configuration.credentials.authentication.password =
      password_.empty() ? nullptr : password_.c_str();
  configuration.session.last_will.topic = availability_topic_.c_str();
  configuration.session.last_will.msg = "offline";
  configuration.session.last_will.msg_len = 7;
  configuration.session.last_will.qos = 1;
  configuration.session.last_will.retain = 1;
  configuration.session.disable_clean_session = false;
  configuration.session.keepalive = parameters.keep_alive_seconds;
  configuration.session.protocol_ver = MQTT_PROTOCOL_V_3_1_1;
  configuration.network.reconnect_timeout_ms = static_cast<int>(parameters.reconnect_timeout_ms);
  configuration.network.disable_auto_reconnect = true;
  configuration.outbox.limit = kOutboxLimitBytes;

  client_ = esp_mqtt_client_init(&configuration);
  if (client_ == nullptr) {
    clear_client();
    return {.status = mqtt::PlatformStatus::unavailable};
  }
  esp_err_t error = esp_mqtt_client_register_event(client_, MQTT_EVENT_ANY, event_handler, this);
  if (error == ESP_OK) {
    error = esp_mqtt_client_start(client_);
  }
  if (error != ESP_OK) {
    clear_client();
    return platform_error(error);
  }
  client_started_ = true;
  return {};
}

mqtt::PlatformResult EspMqttPlatform::stop(const bool graceful) noexcept {
  if (client_ == nullptr) {
    return {};
  }
  mqtt::PlatformResult result{};
  if (graceful && session_usable_) {
    const int message_id =
        esp_mqtt_client_enqueue(client_, availability_topic_.c_str(), "offline", 7, 1, 1, false);
    if (message_id < 0) {
      result = {.status = mqtt::PlatformStatus::command_failed,
                .detail = static_cast<std::uint32_t>(-message_id)};
    }
  }
  if (client_started_) {
    const esp_err_t stopped = esp_mqtt_client_stop(client_);
    if (stopped != ESP_OK && result.succeeded()) {
      result = platform_error(stopped);
    }
  }
  const esp_err_t destroyed = esp_mqtt_client_destroy(client_);
  if (destroyed != ESP_OK && result.succeeded()) {
    result = platform_error(destroyed);
  }
  client_ = nullptr;
  client_started_ = false;
  session_usable_ = false;
  return result;
}

mqtt::PlatformResult EspMqttPlatform::publish_online() noexcept {
  if (client_ == nullptr || !session_usable_) {
    return {.status = mqtt::PlatformStatus::unavailable};
  }
  const int message_id =
      esp_mqtt_client_enqueue(client_, availability_topic_.c_str(), "online", 6, 1, 1, false);
  return message_id < 0 ? mqtt::PlatformResult{.status = mqtt::PlatformStatus::command_failed,
                                               .detail = static_cast<std::uint32_t>(-message_id)}
                        : mqtt::PlatformResult{};
}

mqtt::PlatformResult EspMqttPlatform::publish_state(const std::string_view payload) noexcept {
  if (client_ == nullptr || !session_usable_ || payload.empty() ||
      payload.size() > static_cast<std::size_t>(std::numeric_limits<int>::max())) {
    return {.status = mqtt::PlatformStatus::unavailable};
  }
  const int message_id = esp_mqtt_client_enqueue(client_, state_topic_.c_str(), payload.data(),
                                                 static_cast<int>(payload.size()), 0, 1, true);
  return message_id < 0 ? mqtt::PlatformResult{.status = mqtt::PlatformStatus::command_failed,
                                               .detail = static_cast<std::uint32_t>(-message_id)}
                        : mqtt::PlatformResult{};
}

bool EspMqttPlatform::poll_event(mqtt::PlatformEvent& event) noexcept {
  portENTER_CRITICAL(&event_lock_);
  if (event_size_ == 0U) {
    portEXIT_CRITICAL(&event_lock_);
    return false;
  }
  event = events_[event_head_];
  event_head_ = (event_head_ + 1U) % events_.size();
  --event_size_;
  portEXIT_CRITICAL(&event_lock_);
  if (event.id == mqtt::PlatformEventId::connected) {
    session_usable_ = true;
  } else if (event.id == mqtt::PlatformEventId::disconnected ||
             event.id == mqtt::PlatformEventId::error) {
    session_usable_ = false;
  }
  return true;
}

void EspMqttPlatform::event_handler(void* const argument, const esp_event_base_t event_base,
                                    const std::int32_t event_id, void* const event_data) noexcept {
  static_cast<void>(event_base);
  auto* const self = static_cast<EspMqttPlatform*>(argument);
  if (self == nullptr) {
    return;
  }
  switch (static_cast<esp_mqtt_event_id_t>(event_id)) {
    case MQTT_EVENT_CONNECTED:
      self->enqueue_event({.id = mqtt::PlatformEventId::connected});
      break;
    case MQTT_EVENT_DISCONNECTED:
      self->enqueue_event({.id = mqtt::PlatformEventId::disconnected});
      break;
    case MQTT_EVENT_ERROR:
      self->enqueue_event(
          {.id = mqtt::PlatformEventId::error,
           .detail = mqtt_error_detail(static_cast<esp_mqtt_event_handle_t>(event_data))});
      break;
    default:
      break;
  }
}

void EspMqttPlatform::enqueue_event(const mqtt::PlatformEvent event) noexcept {
  portENTER_CRITICAL(&event_lock_);
  if (event_size_ < events_.size()) {
    const std::size_t index = (event_head_ + event_size_) % events_.size();
    events_[index] = event;
    ++event_size_;
  } else {
    events_[event_head_] = {.id = mqtt::PlatformEventId::error, .detail = 0xFFFF'FFFFU};
  }
  portEXIT_CRITICAL(&event_lock_);
}

void EspMqttPlatform::clear_client() noexcept {
  if (client_ != nullptr) {
    static_cast<void>(esp_mqtt_client_destroy(client_));
  }
  client_ = nullptr;
  client_started_ = false;
  session_usable_ = false;
}

}  // namespace enenra::station
