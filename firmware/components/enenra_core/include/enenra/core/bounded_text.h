#pragma once

/// @file
/// @brief Self-owned fixed-capacity text for bounded public contracts.

#include <array>
#include <cstddef>
#include <cstdint>
#include <string_view>

namespace enenra::core {

/// NUL-terminated text whose storage and maximum length are part of the value type.
template <std::size_t Capacity>
class BoundedText final {
  static_assert(Capacity <= 0xFFU);

 public:
  [[nodiscard]] constexpr bool assign(const std::string_view value) noexcept {
    if (value.size() > Capacity) {
      return false;
    }
    storage_ = {};
    for (std::size_t index = 0; index < value.size(); ++index) {
      storage_[index] = value[index];
    }
    length_ = static_cast<std::uint8_t>(value.size());
    return true;
  }

  [[nodiscard]] constexpr std::string_view view() const noexcept {
    return {storage_.data(), length_};
  }
  [[nodiscard]] constexpr const char* c_str() const noexcept { return storage_.data(); }
  [[nodiscard]] constexpr std::uint8_t size() const noexcept { return length_; }
  [[nodiscard]] constexpr const std::array<char, Capacity + 1U>& storage() const noexcept {
    return storage_;
  }

  friend constexpr bool operator==(const BoundedText&, const BoundedText&) noexcept = default;

 private:
  std::array<char, Capacity + 1U> storage_{};
  std::uint8_t length_{};
};

}  // namespace enenra::core
