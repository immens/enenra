#pragma once

/// @file
/// @brief Self-owned fixed-capacity text for bounded public contracts.

#include <array>
#include <cstddef>
#include <cstdint>
#include <string_view>
#include <type_traits>

namespace enenra::core {

/// NUL-terminated text whose storage and maximum length are part of the value type.
template <std::size_t Capacity>
class BoundedText final {
  static_assert(Capacity <= 0xFFFFU);
  using Length = std::conditional_t<Capacity <= 0xFFU, std::uint8_t, std::uint16_t>;

 public:
  [[nodiscard]] constexpr bool assign(const std::string_view value) noexcept {
    if (value.size() > Capacity) {
      return false;
    }
    storage_ = {};
    for (std::size_t index = 0; index < value.size(); ++index) {
      storage_[index] = value[index];
    }
    length_ = static_cast<Length>(value.size());
    return true;
  }

  /// Erase the full backing store, including bytes beyond the current logical length.
  void clear_sensitive() noexcept {
    volatile char* bytes = storage_.data();
    for (std::size_t index = 0U; index < storage_.size(); ++index) {
      bytes[index] = 0;
    }
    length_ = 0U;
  }

  [[nodiscard]] constexpr bool empty() const noexcept { return length_ == 0U; }
  [[nodiscard]] constexpr std::string_view view() const noexcept {
    return {storage_.data(), length_};
  }
  [[nodiscard]] constexpr const char* c_str() const noexcept { return storage_.data(); }
  [[nodiscard]] constexpr Length size() const noexcept { return length_; }
  [[nodiscard]] constexpr const std::array<char, Capacity + 1U>& storage() const noexcept {
    return storage_;
  }

  friend constexpr bool operator==(const BoundedText&, const BoundedText&) noexcept = default;

 private:
  std::array<char, Capacity + 1U> storage_{};
  Length length_{};
};

}  // namespace enenra::core
