#pragma once

/// @file
/// @brief Private ESP-MQTT implementation of the bounded telemetry platform seam.

#include <array>
#include <cstddef>
#include <cstdint>

#include "enenra/mqtt/mqtt_telemetry.h"
#include "freertos/FreeRTOS.h"
#include "mqtt_client.h"

namespace enenra::station {

class EspMqttPlatform final : public mqtt::IMqttPlatform {
 public:
  EspMqttPlatform() noexcept = default;
  ~EspMqttPlatform() override;

  [[nodiscard]] mqtt::PlatformResult start(
      const mqtt::ConnectionParameters& parameters) noexcept override;
  [[nodiscard]] mqtt::PlatformResult stop(bool graceful) noexcept override;
  [[nodiscard]] mqtt::PlatformResult publish_online() noexcept override;
  [[nodiscard]] mqtt::PlatformResult publish_state(std::string_view payload) noexcept override;
  [[nodiscard]] bool poll_event(mqtt::PlatformEvent& event) noexcept override;

 private:
  static void event_handler(void* argument, esp_event_base_t event_base, std::int32_t event_id,
                            void* event_data) noexcept;
  void enqueue_event(mqtt::PlatformEvent event) noexcept;
  void clear_client() noexcept;

  static constexpr std::size_t kEventCapacity = 8U;
  static constexpr std::uint64_t kOutboxLimitBytes = 20ULL * 1024U;

  mqtt::BrokerHost broker_host_{};
  mqtt::Username username_{};
  mqtt::Password password_{};
  core::BoundedText<19> client_id_{};
  core::BoundedText<32> state_topic_{};
  core::BoundedText<39> availability_topic_{};
  std::array<mqtt::PlatformEvent, kEventCapacity> events_{};
  portMUX_TYPE event_lock_ = portMUX_INITIALIZER_UNLOCKED;
  std::size_t event_head_{};
  std::size_t event_size_{};
  esp_mqtt_client_handle_t client_{};
  bool client_started_{};
  bool session_usable_{};
};

}  // namespace enenra::station
