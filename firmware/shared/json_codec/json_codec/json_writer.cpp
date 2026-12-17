#include <array>
#include <cmath>
#include <cstdio>

#include "enenra/core/utf8.h"
#include "enenra/json/json.h"

namespace enenra::json {

Writer::Writer(const ChunkSink sink) noexcept : sink_(sink), valid_(sink_.write != nullptr) {}

bool Writer::append(const std::string_view value) noexcept {
  std::size_t offset = 0U;
  while (valid_ && offset < value.size()) {
    if (size_ == buffer_.size() && !flush()) {
      return false;
    }
    const std::size_t available = buffer_.size() - size_;
    const std::size_t remaining = value.size() - offset;
    const std::size_t count = available < remaining ? available : remaining;
    for (std::size_t index = 0U; index < count; ++index) {
      buffer_[size_ + index] = value[offset + index];
    }
    size_ += count;
    offset += count;
  }
  return valid_;
}

bool Writer::quoted(const std::string_view value) noexcept {
  if (!core::is_valid_utf8({reinterpret_cast<const std::uint8_t*>(value.data()), value.size()})) {
    valid_ = false;
    return false;
  }
  if (!append("\"")) {
    return false;
  }
  for (const unsigned char character : value) {
    if (!quoted_byte(character)) {
      return false;
    }
  }
  return append("\"");
}

bool Writer::unsigned_value(const std::uint64_t value) noexcept {
  std::array<char, 24> encoded{};
  const int length =
      std::snprintf(encoded.data(), encoded.size(), "%llu", static_cast<unsigned long long>(value));
  return length > 0 && static_cast<std::size_t>(length) < encoded.size() &&
         append(std::string_view{encoded.data(), static_cast<std::size_t>(length)});
}

bool Writer::signed_value(const std::int64_t value) noexcept {
  std::array<char, 24> encoded{};
  const int length =
      std::snprintf(encoded.data(), encoded.size(), "%lld", static_cast<long long>(value));
  return length > 0 && static_cast<std::size_t>(length) < encoded.size() &&
         append(std::string_view{encoded.data(), static_cast<std::size_t>(length)});
}

bool Writer::float_value(const float value) noexcept {
  if (!std::isfinite(value)) {
    valid_ = false;
    return false;
  }
  std::array<char, 24> encoded{};
  const int length =
      std::snprintf(encoded.data(), encoded.size(), "%.9g", static_cast<double>(value));
  return length > 0 && static_cast<std::size_t>(length) < encoded.size() &&
         append(std::string_view{encoded.data(), static_cast<std::size_t>(length)});
}

bool Writer::hex_identity(const std::uint64_t value) noexcept {
  std::array<char, 21> encoded{};
  const int length = std::snprintf(encoded.data(), encoded.size(), "\"0x%016llX\"",
                                   static_cast<unsigned long long>(value));
  return length > 0 && static_cast<std::size_t>(length) < encoded.size() &&
         append(std::string_view{encoded.data(), static_cast<std::size_t>(length)});
}

bool Writer::finish() noexcept { return valid_ && flush(); }

bool Writer::quoted_byte(const unsigned char character) noexcept {
  switch (character) {
    case '"':
      return append("\\\"");
    case '\\':
      return append("\\\\");
    case '\b':
      return append("\\b");
    case '\f':
      return append("\\f");
    case '\n':
      return append("\\n");
    case '\r':
      return append("\\r");
    case '\t':
      return append("\\t");
    default:
      break;
  }
  if (character < 0x20U) {
    constexpr char hexadecimal[] = "0123456789ABCDEF";
    const std::array<char, 6> escaped{'\\',
                                      'u',
                                      '0',
                                      '0',
                                      hexadecimal[(character >> 4U) & 0x0FU],
                                      hexadecimal[character & 0x0FU]};
    return append(std::string_view{escaped.data(), escaped.size()});
  }
  const char byte = static_cast<char>(character);
  return append(std::string_view{&byte, 1U});
}

bool Writer::flush() noexcept {
  if (!valid_) {
    return false;
  }
  if (size_ == 0U) {
    return true;
  }
  valid_ = sink_.write(sink_.context, std::string_view{buffer_.data(), size_});
  size_ = 0U;
  return valid_;
}

}  // namespace enenra::json
