#pragma once

/// @file
/// @brief Bounded NVS reads reported in the calling repository's result type.

#include <cstddef>
#include <cstdint>
#include <span>

#include "esp_err.h"
#include "nvs.h"

namespace enenra::station {

// Only missing keys and insufficient capacity have special meaning across all three stores.
template <typename Result>
[[nodiscard]] Result read_nvs_blob(nvs_handle_t handle, const char* key,
                                   std::span<std::uint8_t> output) noexcept {
  using Status = decltype(Result::status);
  if (handle == 0U || key == nullptr) {
    return {.status = Status::io_error,
            .detail = static_cast<std::uint32_t>(ESP_ERR_INVALID_STATE)};
  }
  std::size_t size{};
  esp_err_t status = nvs_get_blob(handle, key, nullptr, &size);
  if (status == ESP_ERR_NVS_NOT_FOUND) {
    return {.status = Status::not_found};
  }
  if (status == ESP_OK) {
    if (size > output.size()) {
      return {.status = Status::capacity_exceeded, .size = size};
    }
    size = output.size();
    status = nvs_get_blob(handle, key, output.data(), &size);
    if (status == ESP_OK) {
      return {.status = Status::ok, .size = size};
    }
  }
  return {.status = Status::io_error, .detail = static_cast<std::uint32_t>(status)};
}
}  // namespace enenra::station
