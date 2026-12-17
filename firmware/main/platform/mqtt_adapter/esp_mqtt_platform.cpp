#include "esp_mqtt_platform.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <string_view>

#include "esp_err.h"
#include "esp_event.h"
#include "esp_timer.h"
#include "sdkconfig.h"

namespace enenra::station {
namespace {

static_assert(CONFIG_MQTT_EVENT_QUEUE_SIZE >= 2,
              "ESP-MQTT must have room for a native event during transport abort");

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

bool EspMqttPlatform::initialize() noexcept {
  if (task_ != nullptr) {
    return true;
  }
  ack_queue_ =
      xQueueCreateStatic(kEventCapacity, sizeof(int), ack_storage_.data(), &ack_queue_storage_);
  if (ack_queue_ == nullptr) {
    return false;
  }
  task_ = xTaskCreateStaticPinnedToCore(worker_entry, "mqtt_owner", kWorkerStackBytes, this, 4U,
                                        task_stack_.data(), &task_storage_, 0);
  return task_ != nullptr;
}

mqtt::PlatformResult EspMqttPlatform::start(const mqtt::ConnectionParameters& parameters) noexcept {
  if (task_ == nullptr) {
    return {.status = mqtt::PlatformStatus::unavailable};
  }
  Control command{};
  if (parameters.broker_host.empty() || parameters.client_id.empty() ||
      parameters.state_topic.empty() || parameters.availability_topic.empty() ||
      parameters.broker_port == 0U || parameters.keep_alive_seconds == 0U ||
      parameters.reconnect_timeout_ms == 0U ||
      (!parameters.password.empty() && parameters.username.empty()) ||
      !command.broker_host.assign(parameters.broker_host) ||
      !command.username.assign(parameters.username) ||
      !command.client_id.assign(parameters.client_id) ||
      !command.state_topic.assign(parameters.state_topic) ||
      !command.availability_topic.assign(parameters.availability_topic) ||
      !command.password.assign(parameters.password)) {
    command.username.clear_sensitive();
    return {.status = mqtt::PlatformStatus::invalid_configuration};
  }
  command.generation = generation_.load() == std::numeric_limits<std::uint32_t>::max()
                           ? 1U
                           : generation_.load() + 1U;
  generation_.store(command.generation);
  command.broker_port = parameters.broker_port;
  command.keep_alive_seconds = parameters.keep_alive_seconds;
  command.reconnect_timeout_ms = parameters.reconnect_timeout_ms;
  command.enabled = true;
  command.graceful = true;
  post_control(command);
  return {};
}

mqtt::PlatformResult EspMqttPlatform::worker_start() noexcept {
  esp_mqtt_client_config_t configuration{};
  configuration.task.priority = 5;  // DEC-175; core selection is in the shared sdkconfig defaults.
  configuration.broker.address.hostname = control_.broker_host.c_str();
  configuration.broker.address.transport = MQTT_TRANSPORT_OVER_TCP;
  configuration.broker.address.port = control_.broker_port;
  configuration.credentials.client_id = control_.client_id.c_str();
  configuration.credentials.username =
      control_.username.view().empty() ? nullptr : control_.username.c_str();
  configuration.credentials.authentication.password =
      control_.password.empty() ? nullptr : control_.password.c_str();
  configuration.session.last_will.topic = control_.availability_topic.c_str();
  configuration.session.last_will.msg = "offline";
  configuration.session.last_will.msg_len = 7;
  configuration.session.last_will.qos = 1;
  configuration.session.last_will.retain = 1;
  configuration.session.disable_clean_session = false;
  configuration.session.keepalive = control_.keep_alive_seconds;
  configuration.session.protocol_ver = MQTT_PROTOCOL_V_3_1_1;
  configuration.network.reconnect_timeout_ms = static_cast<int>(control_.reconnect_timeout_ms);
  configuration.network.timeout_ms = 1'000;
  configuration.network.disable_auto_reconnect = true;
  configuration.outbox.limit = kOutboxLimitBytes;

  client_ = esp_mqtt_client_init(&configuration);
  // ESP-MQTT owns its credential copy after init returns, including during reconnect.
  control_.password.clear_sensitive();
  control_.username.clear_sensitive();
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
  if (task_ == nullptr) {
    return {};
  }
  Control command{};
  command.generation = generation_.load() == std::numeric_limits<std::uint32_t>::max()
                           ? 1U
                           : generation_.load() + 1U;
  generation_.store(command.generation);
  command.graceful = graceful;
  post_control(command);
  return {};
}

bool EspMqttPlatform::worker_stop(const bool graceful) noexcept {
  if (client_ == nullptr) {
    return true;
  }
  bool acknowledged = false;
  if (graceful && !abort_requested_ && session_usable_) {
    xQueueReset(ack_queue_);
    const int message_id = esp_mqtt_client_enqueue(client_, control_.availability_topic.c_str(),
                                                   "offline", 7, 1, 1, false);
    acknowledged = message_id >= 0 && wait_ack({.message_id = message_id, .timeout_ms = 5'000U});
    if (!acknowledged) {
      stop_failure_detail_ = ESP_ERR_TIMEOUT;
    }
  }
  // stop() sends DISCONNECT, suppressing the Will even when offline was never delivered.
  // Close from an MQTT-task custom event first on failure; never race a raw socket from another
  // task.
  if (client_started_ && !acknowledged && !abort_transport()) {
    return false;  // Retain ownership and retry, rather than falsely suppressing the Will.
  }
  if (client_started_) {
    static_cast<void>(esp_mqtt_client_stop(client_));
  }
  clear_client();
  return true;
}

mqtt::PlatformResult EspMqttPlatform::publish_online() noexcept {
  if (task_ == nullptr) {
    return {.status = mqtt::PlatformStatus::unavailable};
  }
  online_generation_.store(generation_.load());
  xTaskNotifyGive(task_);
  return {};
}

mqtt::PlatformResult EspMqttPlatform::publish_state(const std::string_view payload) noexcept {
  if (task_ == nullptr || payload.empty() || payload.size() > transport_payload_->bytes.size()) {
    return {.status = mqtt::PlatformStatus::unavailable};
  }
  if (payload_busy_.exchange(true)) {
    return {.status = mqtt::PlatformStatus::busy};
  }
  std::copy(payload.begin(), payload.end(), transport_payload_->bytes.begin());
  transport_payload_->size = payload.size();
  payload_generation_.store(generation_.load());
  xTaskNotifyGive(task_);
  return {.status = mqtt::PlatformStatus::pending};
}

bool EspMqttPlatform::poll_event(mqtt::PlatformEvent& event) noexcept {
  for (std::size_t count = 0U; count < kEventCapacity; ++count) {
    portENTER_CRITICAL(&event_lock_);
    if (event_size_ == 0U) {
      portEXIT_CRITICAL(&event_lock_);
      return false;
    }
    const Event record = events_[event_head_];
    event_head_ = (event_head_ + 1U) % events_.size();
    --event_size_;
    portEXIT_CRITICAL(&event_lock_);
    if (record.generation == generation_.load()) {
      event = record.value;
      return true;
    }
  }
  return false;
}

void EspMqttPlatform::event_handler(void* const argument, const esp_event_base_t event_base,
                                    const std::int32_t event_id, void* const event_data) noexcept {
  static_cast<void>(event_base);
  auto* const self = static_cast<EspMqttPlatform*>(argument);
  if (self == nullptr) {
    return;
  }
  switch (static_cast<esp_mqtt_event_id_t>(event_id)) {
    case MQTT_EVENT_BEFORE_CONNECT: {
      char scheme[] = MQTT_OVER_TCP_SCHEME;
      self->transport_ = esp_mqtt_client_get_transport(self->client_, scheme);
      break;
    }
    case MQTT_EVENT_CONNECTED:
      self->session_usable_.store(true);
      self->enqueue_event({.id = mqtt::PlatformEventId::connected});
      break;
    case MQTT_EVENT_DISCONNECTED:
      self->session_usable_.store(false);
      self->enqueue_event({.id = mqtt::PlatformEventId::disconnected});
      break;
    case MQTT_EVENT_ERROR:
      self->session_usable_.store(false);
      self->enqueue_event(
          {.id = mqtt::PlatformEventId::error,
           .detail = mqtt_error_detail(static_cast<esp_mqtt_event_handle_t>(event_data))});
      break;
    case MQTT_EVENT_PUBLISHED: {
      const int id = static_cast<esp_mqtt_event_handle_t>(event_data)->msg_id;
      static_cast<void>(xQueueSend(self->ack_queue_, &id, 0U));
      break;
    }
    case MQTT_USER_EVENT: {
      if (self->transport_ != nullptr) {
        static_cast<void>(esp_transport_close(self->transport_));
      }
      self->session_usable_.store(false);
      self->abort_completed_.store(true);
      const int ack = kAbortAck;
      static_cast<void>(xQueueSend(self->ack_queue_, &ack, 0U));
      break;
    }
    default:
      break;
  }
}

void EspMqttPlatform::enqueue_event(const mqtt::PlatformEvent event) noexcept {
  portENTER_CRITICAL(&event_lock_);
  if (event_size_ < events_.size()) {
    const std::size_t index = (event_head_ + event_size_) % events_.size();
    events_[index] = {.value = event, .generation = control_.generation};
    ++event_size_;
  } else {
    events_[event_head_] = {.value = {.id = mqtt::PlatformEventId::error, .detail = 0xFFFF'FFFFU},
                            .generation = control_.generation};
  }
  portEXIT_CRITICAL(&event_lock_);
}

void EspMqttPlatform::clear_client() noexcept {
  if (client_ != nullptr) {
    static_cast<void>(esp_mqtt_client_destroy(client_));
  }
  client_ = nullptr;
  transport_ = nullptr;
  client_started_ = false;
  abort_requested_ = false;
  abort_completed_ = false;
  session_usable_ = false;
}

bool EspMqttPlatform::wait_ack(const AckWait wait) noexcept {
  const auto started = static_cast<std::uint64_t>(esp_timer_get_time()) / 1'000U;
  const auto deadline = core::monotonic_deadline_after(started, wait.timeout_ms);
  for (;;) {
    const auto now = static_cast<std::uint64_t>(esp_timer_get_time()) / 1'000U;
    if (now >= deadline) {
      return false;
    }
    int received{};
    const auto remaining = static_cast<std::uint32_t>(deadline - now);
    if (xQueueReceive(ack_queue_, &received, pdMS_TO_TICKS(remaining)) != pdPASS) {
      return false;
    }
    if (received == wait.message_id) {
      return true;
    }
  }
}

bool EspMqttPlatform::abort_transport() noexcept {
  if (!abort_requested_) {
    esp_mqtt_event_t event{};
    event.event_id = MQTT_USER_EVENT;
    abort_requested_ = esp_mqtt_dispatch_custom_event(client_, &event) == ESP_OK;
  }
  if (abort_requested_ && !abort_completed_.load()) {
    // The queue wakes the worker. Completion survives a delayed or dropped acknowledgement.
    static_cast<void>(wait_ack({.message_id = kAbortAck, .timeout_ms = 3'000U}));
  }
  return abort_completed_.load();
}

void EspMqttPlatform::worker_entry(void* const argument) noexcept {
  static_cast<EspMqttPlatform*>(argument)->worker_loop();
}

core::RecurringTaskDiagnosticsSnapshot EspMqttPlatform::diagnostics() const noexcept {
  core::RecurringTaskDiagnosticsSnapshot result{};
  result.available = diagnostics_available_.load();
  result.task_stack.total_bytes = kWorkerStackBytes;
  result.task_stack.minimum_free_bytes = minimum_free_stack_bytes_.load();
  result.task_stack.peak_used_percent_hundredths =
      core::used_percent_hundredths(kWorkerStackBytes, result.task_stack.minimum_free_bytes);
  result.task_execution.affinity_core = 0;
  result.task_execution.observed_core = observed_core_.load();
  result.task_execution.priority = effective_priority_.load();
  return result;
}

void EspMqttPlatform::post_control(Control& command) noexcept {
  taskENTER_CRITICAL(&control_lock_);
  pending_control_ = command;
  taskEXIT_CRITICAL(&control_lock_);
  command.password.clear_sensitive();
  command.username.clear_sensitive();
  xTaskNotifyGive(task_);
}

bool EspMqttPlatform::take_control(Control& command) noexcept {
  taskENTER_CRITICAL(&control_lock_);
  const bool pending = pending_control_.generation != 0U;
  if (pending) {
    command = pending_control_;
    pending_control_.password.clear_sensitive();
    pending_control_.username.clear_sensitive();
    pending_control_.generation = 0U;
  }
  taskEXIT_CRITICAL(&control_lock_);
  return pending;
}

void EspMqttPlatform::worker_loop() noexcept {
  Control next{};
  for (;;) {
    minimum_free_stack_bytes_.store(
        std::min(minimum_free_stack_bytes_.load(),
                 static_cast<std::uint32_t>(uxTaskGetStackHighWaterMark(nullptr))));
    observed_core_.store(static_cast<std::uint8_t>(xPortGetCoreID()));
    effective_priority_.store(static_cast<std::uint8_t>(uxTaskPriorityGet(nullptr)));
    diagnostics_available_.store(true);
    static_cast<void>(ulTaskNotifyTake(pdTRUE, portMAX_DELAY));
    if (take_control(next)) {
      apply_control(next);
    }
    publish_pending();
  }
}

void EspMqttPlatform::apply_control(Control& next) noexcept {
  while (!worker_stop(next.graceful)) {
    // The SDK remains the sole transport owner. A stalled resolver/client may delay teardown,
    // but not station work. Coalesce newer control requests instead of accumulating history.
    vTaskDelay(pdMS_TO_TICKS(100U));
    static_cast<void>(take_control(next));
  }
  control_ = next;
  next.password.clear_sensitive();
  next.username.clear_sensitive();
  if (stop_failure_detail_ != 0U) {
    enqueue_event({.id = mqtt::PlatformEventId::stop_failed, .detail = stop_failure_detail_});
    stop_failure_detail_ = 0U;
  }
  if (control_.enabled && control_.generation == generation_.load()) {
    const auto result = worker_start();
    if (!result.succeeded()) {
      enqueue_event({.id = mqtt::PlatformEventId::error, .detail = result.detail});
    }
  } else {
    control_.password.clear_sensitive();
    control_.username.clear_sensitive();
  }
}

void EspMqttPlatform::publish_pending() noexcept {
  const auto online = online_generation_.exchange(0U);
  bool online_ok = true;
  if (online != 0U && online == control_.generation && online == generation_.load() &&
      client_ != nullptr && session_usable_) {
    online_ok = esp_mqtt_client_publish(client_, control_.availability_topic.c_str(), "online", 6,
                                        1, 1) >= 0;
    if (!online_ok) {
      enqueue_event({.id = mqtt::PlatformEventId::error});
    }
  }
  const auto payload = payload_generation_.exchange(0U);
  if (payload != 0U) {
    if (online_ok && payload == control_.generation && payload == generation_.load() &&
        client_ != nullptr && session_usable_) {
      // Direct QoS 0 send keeps the SDK outbox reserved for availability acknowledgements.
      const int result = esp_mqtt_client_publish(client_, control_.state_topic.c_str(),
                                                 transport_payload_->bytes.data(),
                                                 static_cast<int>(transport_payload_->size), 0, 1);
      enqueue_event(
          {.id = result < 0 ? mqtt::PlatformEventId::error : mqtt::PlatformEventId::state_published,
           .detail = result < 0 ? static_cast<std::uint32_t>(-result) : 0U});
    }
    payload_busy_.store(false);
  }
}

}  // namespace enenra::station
