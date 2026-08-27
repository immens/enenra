#pragma once

/// @file
/// @brief Target-private asynchronous ESP-IDF Open-Meteo HTTPS adapter.

#include <array>
#include <cstddef>
#include <cstdint>

#include "enenra/weather/open_meteo_codec.h"
#include "esp_http_client.h"

namespace enenra::station {

/// Caller-owned bounded bulk transport storage placed in static PSRAM by the composition root.
struct OpenMeteoProviderStorage {
  weather::ForecastUrl url{};
  std::array<std::uint8_t, weather::kMaximumForecastPayloadBytes> payload{};
  weather::ProviderResult result{};
};

/// Drives ESP-IDF's HTTPS-only non-blocking client from the station service cadence.
///
/// The adapter creates no task or project-owned dynamic allocation. ESP-IDF owns the HTTP/TLS
/// handle allocation until one request completes or is cancelled. start(), poll(), and cancel()
/// shall be called serially from one task.
class EspOpenMeteoProvider final : public weather::IWeatherProvider {
 public:
  explicit EspOpenMeteoProvider(OpenMeteoProviderStorage& storage) noexcept : storage_(&storage) {}
  ~EspOpenMeteoProvider() override;

  [[nodiscard]] bool start(const weather::ForecastRequest& request) noexcept override;
  [[nodiscard]] weather::ProviderPollStatus poll(weather::ProviderResult& output) noexcept override;
  void cancel() noexcept override;

 private:
  static esp_err_t event_handler(esp_http_client_event_t* event) noexcept;
  void capture_header(const esp_http_client_event_t& event) noexcept;
  void capture_data(const char* data, int size) noexcept;
  void complete(esp_err_t status) noexcept;
  void cleanup() noexcept;
  [[nodiscard]] weather::ProviderResultStatus classify_transport_error(
      esp_err_t status, std::uint32_t& detail) noexcept;

  OpenMeteoProviderStorage* storage_{};
  esp_http_client_handle_t client_{};
  std::size_t payload_size_{};
  std::uint32_t retry_after_seconds_{};
  bool payload_overflow_{};
  bool result_ready_{};
};

}  // namespace enenra::station
