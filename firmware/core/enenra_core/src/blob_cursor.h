#pragma once

/// @file
/// @brief Bounded little-endian byte cursors for persisted records.

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

namespace enenra::core::detail {

class BlobWriter final {
 public:
  BlobWriter(std::span<std::uint8_t> bytes, std::size_t& size) noexcept
      : bytes_(bytes), size_(&size) {
    *size_ = 0U;
  }

  [[nodiscard]] bool write_u8(const std::uint8_t value) noexcept {
    return write_bytes({&value, 1U});
  }
  [[nodiscard]] bool write_u16(const std::uint16_t value) noexcept {
    const std::array<std::uint8_t, 2> bytes{static_cast<std::uint8_t>(value),
                                            static_cast<std::uint8_t>(value >> 8U)};
    return write_bytes(bytes);
  }
  [[nodiscard]] bool write_u32(const std::uint32_t value) noexcept {
    const std::array<std::uint8_t, 4> bytes{
        static_cast<std::uint8_t>(value), static_cast<std::uint8_t>(value >> 8U),
        static_cast<std::uint8_t>(value >> 16U), static_cast<std::uint8_t>(value >> 24U)};
    return write_bytes(bytes);
  }
  [[nodiscard]] bool write_u64(const std::uint64_t value) noexcept {
    for (std::uint8_t shift = 0U; shift < 64U; shift += 8U) {
      if (!write_u8(static_cast<std::uint8_t>(value >> shift))) {
        return false;
      }
    }
    return true;
  }
  [[nodiscard]] bool write_bytes(const std::span<const std::uint8_t> bytes) noexcept {
    if (bytes.size() > bytes_.size() - *size_) {
      return false;
    }
    std::copy(bytes.begin(), bytes.end(), bytes_.subspan(*size_, bytes.size()).begin());
    *size_ += bytes.size();
    return true;
  }

 private:
  std::span<std::uint8_t> bytes_;
  std::size_t* size_{};
};

class BlobReader final {
 public:
  explicit BlobReader(const std::span<const std::uint8_t> bytes) noexcept : bytes_(bytes) {}

  [[nodiscard]] bool read_u8(std::uint8_t& value) noexcept {
    if (position_ >= bytes_.size()) {
      return false;
    }
    value = bytes_[position_++];
    return true;
  }
  [[nodiscard]] bool read_u16(std::uint16_t& value) noexcept {
    std::uint8_t low{};
    std::uint8_t high{};
    if (!read_u8(low) || !read_u8(high)) {
      return false;
    }
    value = static_cast<std::uint16_t>(low) | static_cast<std::uint16_t>(high) << 8U;
    return true;
  }
  [[nodiscard]] bool read_u32(std::uint32_t& value) noexcept {
    value = 0U;
    for (std::uint8_t shift = 0U; shift < 32U; shift += 8U) {
      std::uint8_t byte{};
      if (!read_u8(byte)) {
        return false;
      }
      value |= static_cast<std::uint32_t>(byte) << shift;
    }
    return true;
  }
  [[nodiscard]] bool read_u64(std::uint64_t& value) noexcept {
    value = 0U;
    for (std::uint8_t shift = 0U; shift < 64U; shift += 8U) {
      std::uint8_t byte{};
      if (!read_u8(byte)) {
        return false;
      }
      value |= static_cast<std::uint64_t>(byte) << shift;
    }
    return true;
  }
  [[nodiscard]] bool read_bytes(const std::span<std::uint8_t> output) noexcept {
    if (output.size() > bytes_.size() - position_) {
      return false;
    }
    const std::span<const std::uint8_t> source = bytes_.subspan(position_, output.size());
    std::copy(source.begin(), source.end(), output.begin());
    position_ += output.size();
    return true;
  }
  [[nodiscard]] std::span<const std::uint8_t> read_view(const std::size_t size) noexcept {
    if (size > bytes_.size() - position_) {
      return {};
    }
    const std::span<const std::uint8_t> result = bytes_.subspan(position_, size);
    position_ += size;
    return result;
  }
  [[nodiscard]] std::size_t position() const noexcept { return position_; }

 private:
  std::span<const std::uint8_t> bytes_;
  std::size_t position_{};
};

// Callers have already checked the complete record's minimum size.
[[nodiscard]] inline std::uint32_t read_trailing_crc32(
    const std::span<const std::uint8_t> bytes) noexcept {
  const std::size_t offset = bytes.size() - sizeof(std::uint32_t);
  return static_cast<std::uint32_t>(bytes[offset]) |
         static_cast<std::uint32_t>(bytes[offset + 1U]) << 8U |
         static_cast<std::uint32_t>(bytes[offset + 2U]) << 16U |
         static_cast<std::uint32_t>(bytes[offset + 3U]) << 24U;
}

}  // namespace enenra::core::detail
