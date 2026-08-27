#include <algorithm>
#include <array>
#include <cmath>
#include <limits>

#include "enenra/json/json.h"

namespace enenra::json {

void Reader::skip_space() noexcept {
  while (position_ < body_.size()) {
    const std::uint8_t value = body_[position_];
    if (value != ' ' && value != '\t' && value != '\r' && value != '\n') {
      return;
    }
    ++position_;
  }
}

bool Reader::consume(const std::uint8_t expected) noexcept {
  skip_space();
  if (position_ >= body_.size() || body_[position_] != expected) {
    return false;
  }
  ++position_;
  return true;
}

bool Reader::next_is(const std::uint8_t value) noexcept {
  skip_space();
  return position_ < body_.size() && body_[position_] == value;
}

bool Reader::complete() noexcept {
  skip_space();
  return position_ == body_.size();
}

ReadStatus Reader::string(const std::span<std::uint8_t> output, const std::size_t maximum_size,
                          std::size_t& output_size) noexcept {
  skip_space();
  output_size = 0U;
  if (!consume_raw('"')) {
    return ReadStatus::malformed;
  }
  while (position_ < body_.size()) {
    const std::uint8_t value = body_[position_++];
    if (value == '"') {
      return ReadStatus::ok;
    }
    if (value < 0x20U) {
      return ReadStatus::malformed;
    }
    if (value != '\\') {
      if (!append(value, output, maximum_size, output_size)) {
        return ReadStatus::capacity_exceeded;
      }
      continue;
    }
    const ReadStatus escaped = escape(output, maximum_size, output_size);
    if (escaped != ReadStatus::ok) {
      return escaped;
    }
  }
  return ReadStatus::malformed;
}

ReadStatus Reader::in_place_string(const std::size_t maximum_size,
                                   std::span<const std::uint8_t>& output) noexcept {
  skip_space();
  if (position_ >= body_.size() || body_[position_] != '"') {
    return ReadStatus::malformed;
  }
  const std::size_t decoded_start = position_ + 1U;
  std::size_t decoded_size = 0U;
  const ReadStatus status = string(body_.subspan(decoded_start), maximum_size, decoded_size);
  output = status == ReadStatus::ok
               ? std::span<const std::uint8_t>{body_.data() + decoded_start, decoded_size}
               : std::span<const std::uint8_t>{};
  return status;
}

bool Reader::boolean(bool& output) noexcept {
  skip_space();
  if (literal("true")) {
    output = true;
    return true;
  }
  if (literal("false")) {
    output = false;
    return true;
  }
  return false;
}

bool Reader::null_value() noexcept {
  skip_space();
  return literal("null");
}

bool Reader::unsigned_value(std::uint64_t& output) noexcept {
  skip_space();
  const std::size_t start = position_;
  std::size_t end{};
  if (!scan_number(end) || body_[start] == '-') {
    return false;
  }
  const std::span<std::uint8_t> token = body_.subspan(start, end - start);
  if (std::find(token.begin(), token.end(), '.') != token.end() ||
      std::find(token.begin(), token.end(), 'e') != token.end() ||
      std::find(token.begin(), token.end(), 'E') != token.end()) {
    return false;
  }
  output = 0U;
  for (std::size_t index = start; index < end; ++index) {
    const std::uint64_t digit = body_[index] - '0';
    if (output > (std::numeric_limits<std::uint64_t>::max() - digit) / 10U) {
      return false;
    }
    output = (output * 10U) + digit;
  }
  position_ = end;
  return true;
}

bool Reader::signed_value(std::int64_t& output) noexcept {
  skip_space();
  const std::size_t start = position_;
  std::size_t end{};
  if (!scan_number(end)) {
    return false;
  }
  const std::span<std::uint8_t> token = body_.subspan(start, end - start);
  if (std::find(token.begin(), token.end(), '.') != token.end() ||
      std::find(token.begin(), token.end(), 'e') != token.end() ||
      std::find(token.begin(), token.end(), 'E') != token.end()) {
    return false;
  }
  const bool negative = body_[start] == '-';
  std::uint64_t magnitude{};
  for (std::size_t index = start + static_cast<std::size_t>(negative); index < end; ++index) {
    const std::uint64_t digit = body_[index] - '0';
    if (magnitude > (static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max()) +
                     static_cast<std::uint64_t>(negative) - digit) /
                        10U) {
      return false;
    }
    magnitude = (magnitude * 10U) + digit;
  }
  if (!negative) {
    output = static_cast<std::int64_t>(magnitude);
  } else if (magnitude == (std::uint64_t{1} << 63U)) {
    output = std::numeric_limits<std::int64_t>::min();
  } else {
    output = -static_cast<std::int64_t>(magnitude);
  }
  position_ = end;
  return true;
}

bool Reader::number(double& output) noexcept {
  skip_space();
  const std::size_t start = position_;
  std::size_t end{};
  if (!scan_number(end)) {
    return false;
  }
  std::size_t index = start;
  const bool negative = body_[index] == '-';
  index += static_cast<std::size_t>(negative);
  double value{};
  while (index < end && body_[index] >= '0' && body_[index] <= '9') {
    value = (value * 10.0) + static_cast<double>(body_[index++] - '0');
  }
  if (index < end && body_[index] == '.') {
    ++index;
    double scale = 0.1;
    while (index < end && body_[index] >= '0' && body_[index] <= '9') {
      value += static_cast<double>(body_[index++] - '0') * scale;
      scale *= 0.1;
    }
  }
  int exponent{};
  if (index < end && (body_[index] == 'e' || body_[index] == 'E')) {
    ++index;
    const bool exponent_negative = index < end && body_[index] == '-';
    index += static_cast<std::size_t>(index < end && (body_[index] == '-' || body_[index] == '+'));
    while (index < end) {
      if (exponent > 1'000) {
        return false;
      }
      exponent = (exponent * 10) + static_cast<int>(body_[index++] - '0');
    }
    if (exponent_negative) {
      exponent = -exponent;
    }
  }
  value *= std::pow(10.0, exponent);
  output = negative ? -value : value;
  if (!std::isfinite(output)) {
    return false;
  }
  position_ = end;
  return true;
}

// This is one bounded iterative JSON-value state machine; splitting its transitions across helper
// calls would obscure depth ownership without reducing the parser's real complexity.
// NOLINTNEXTLINE(readability-function-cognitive-complexity)
bool Reader::skip_value() noexcept {
  skip_space();
  if (position_ >= body_.size()) {
    return false;
  }
  if (body_[position_] == '"') {
    return skip_string();
  }
  if (body_[position_] == 't') {
    return literal("true");
  }
  if (body_[position_] == 'f') {
    return literal("false");
  }
  if (body_[position_] == 'n') {
    return literal("null");
  }
  if (body_[position_] != '{' && body_[position_] != '[') {
    std::size_t end{};
    if (!scan_number(end)) {
      return false;
    }
    position_ = end;
    return true;
  }

  std::array<std::uint8_t, 16> closers{};
  std::size_t depth{};
  while (position_ < body_.size()) {
    const std::uint8_t value = body_[position_];
    if (value == '"') {
      if (!skip_string()) {
        return false;
      }
      continue;
    }
    if (value == '{' || value == '[') {
      if (depth >= closers.size()) {
        return false;
      }
      closers[depth++] = value == '{' ? '}' : ']';
      ++position_;
      continue;
    }
    if (value == '}' || value == ']') {
      if (depth == 0U || closers[depth - 1U] != value) {
        return false;
      }
      ++position_;
      if (--depth == 0U) {
        return true;
      }
      continue;
    }
    ++position_;
  }
  return false;
}

bool Reader::consume_raw(const std::uint8_t expected) noexcept {
  if (position_ >= body_.size() || body_[position_] != expected) {
    return false;
  }
  ++position_;
  return true;
}

bool Reader::literal(const std::string_view value) noexcept {
  if (value.size() > body_.size() - position_) {
    return false;
  }
  for (std::size_t index = 0U; index < value.size(); ++index) {
    if (body_[position_ + index] != static_cast<std::uint8_t>(value[index])) {
      return false;
    }
  }
  position_ += value.size();
  return true;
}

bool Reader::append(const std::uint8_t value, const std::span<std::uint8_t> output,
                    const std::size_t maximum_size, std::size_t& output_size) noexcept {
  if (output_size >= maximum_size || output_size >= output.size()) {
    return false;
  }
  output[output_size++] = value;
  return true;
}

bool Reader::hex_quad(std::uint32_t& output) noexcept {
  if (body_.size() - position_ < 4U) {
    return false;
  }
  output = 0U;
  for (std::size_t index = 0U; index < 4U; ++index) {
    const std::uint8_t value = body_[position_++];
    std::uint8_t nibble{};
    if (value >= '0' && value <= '9') {
      nibble = value - '0';
    } else if (value >= 'a' && value <= 'f') {
      nibble = static_cast<std::uint8_t>(value - 'a' + 10U);
    } else if (value >= 'A' && value <= 'F') {
      nibble = static_cast<std::uint8_t>(value - 'A' + 10U);
    } else {
      return false;
    }
    output = (output << 4U) | nibble;
  }
  return true;
}

ReadStatus Reader::append_code_point(const std::uint32_t code_point,
                                     const std::span<std::uint8_t> output,
                                     const std::size_t maximum_size,
                                     std::size_t& output_size) noexcept {
  std::array<std::uint8_t, 4> encoded{};
  std::size_t encoded_size{};
  if (code_point <= 0x7FU) {
    encoded[0] = static_cast<std::uint8_t>(code_point);
    encoded_size = 1U;
  } else if (code_point <= 0x7FFU) {
    encoded[0] = static_cast<std::uint8_t>(0xC0U | (code_point >> 6U));
    encoded[1] = static_cast<std::uint8_t>(0x80U | (code_point & 0x3FU));
    encoded_size = 2U;
  } else if (code_point <= 0xFFFFU) {
    encoded[0] = static_cast<std::uint8_t>(0xE0U | (code_point >> 12U));
    encoded[1] = static_cast<std::uint8_t>(0x80U | ((code_point >> 6U) & 0x3FU));
    encoded[2] = static_cast<std::uint8_t>(0x80U | (code_point & 0x3FU));
    encoded_size = 3U;
  } else if (code_point <= 0x10FFFFU) {
    encoded[0] = static_cast<std::uint8_t>(0xF0U | (code_point >> 18U));
    encoded[1] = static_cast<std::uint8_t>(0x80U | ((code_point >> 12U) & 0x3FU));
    encoded[2] = static_cast<std::uint8_t>(0x80U | ((code_point >> 6U) & 0x3FU));
    encoded[3] = static_cast<std::uint8_t>(0x80U | (code_point & 0x3FU));
    encoded_size = 4U;
  } else {
    return ReadStatus::malformed;
  }
  for (std::size_t index = 0U; index < encoded_size; ++index) {
    if (!append(encoded[index], output, maximum_size, output_size)) {
      return ReadStatus::capacity_exceeded;
    }
  }
  return ReadStatus::ok;
}

ReadStatus Reader::unicode_escape(const std::span<std::uint8_t> output,
                                  const std::size_t maximum_size,
                                  std::size_t& output_size) noexcept {
  std::uint32_t code_point{};
  if (!hex_quad(code_point)) {
    return ReadStatus::malformed;
  }
  if (code_point >= 0xD800U && code_point <= 0xDBFFU) {
    if (body_.size() - position_ < 6U || body_[position_] != '\\' || body_[position_ + 1U] != 'u') {
      return ReadStatus::malformed;
    }
    position_ += 2U;
    std::uint32_t low{};
    if (!hex_quad(low) || low < 0xDC00U || low > 0xDFFFU) {
      return ReadStatus::malformed;
    }
    code_point = 0x10000U + ((code_point - 0xD800U) << 10U) + (low - 0xDC00U);
  } else if (code_point >= 0xDC00U && code_point <= 0xDFFFU) {
    return ReadStatus::malformed;
  }
  return append_code_point(code_point, output, maximum_size, output_size);
}

ReadStatus Reader::escape(const std::span<std::uint8_t> output, const std::size_t maximum_size,
                          std::size_t& output_size) noexcept {
  if (position_ >= body_.size()) {
    return ReadStatus::malformed;
  }
  const std::uint8_t value = body_[position_++];
  if (value == 'u') {
    return unicode_escape(output, maximum_size, output_size);
  }
  std::uint8_t decoded{};
  switch (value) {
    case '"':
    case '\\':
    case '/':
      decoded = value;
      break;
    case 'b':
      decoded = '\b';
      break;
    case 'f':
      decoded = '\f';
      break;
    case 'n':
      decoded = '\n';
      break;
    case 'r':
      decoded = '\r';
      break;
    case 't':
      decoded = '\t';
      break;
    default:
      return ReadStatus::malformed;
  }
  return append(decoded, output, maximum_size, output_size) ? ReadStatus::ok
                                                            : ReadStatus::capacity_exceeded;
}

// Kept as one lexical state machine so escape and cursor transitions remain locally auditable.
// NOLINTNEXTLINE(readability-function-cognitive-complexity)
bool Reader::skip_string() noexcept {
  if (!consume_raw('"')) {
    return false;
  }
  bool escaped = false;
  while (position_ < body_.size()) {
    const std::uint8_t value = body_[position_++];
    if (escaped) {
      if (value == 'u') {
        if (body_.size() - position_ < 4U) {
          return false;
        }
        for (std::size_t index = 0U; index < 4U; ++index) {
          const std::uint8_t digit = body_[position_++];
          const bool hexadecimal = (digit >= '0' && digit <= '9') ||
                                   (digit >= 'a' && digit <= 'f') || (digit >= 'A' && digit <= 'F');
          if (!hexadecimal) {
            return false;
          }
        }
      } else if (value != '"' && value != '\\' && value != '/' && value != 'b' && value != 'f' &&
                 value != 'n' && value != 'r' && value != 't') {
        return false;
      }
      escaped = false;
    } else if (value == '\\') {
      escaped = true;
    } else if (value == '"') {
      return true;
    } else if (value < 0x20U) {
      return false;
    }
  }
  return false;
}

// Kept as one implementation of the JSON number grammar; helper fragmentation would duplicate
// cursor boundary conditions between integer, fraction, and exponent states.
// NOLINTNEXTLINE(readability-function-cognitive-complexity)
bool Reader::scan_number(std::size_t& end) const noexcept {
  std::size_t index = position_;
  if (index < body_.size() && body_[index] == '-') {
    ++index;
  }
  if (index >= body_.size()) {
    return false;
  }
  if (body_[index] == '0') {
    ++index;
    if (index < body_.size() && body_[index] >= '0' && body_[index] <= '9') {
      return false;
    }
  } else if (body_[index] >= '1' && body_[index] <= '9') {
    while (index < body_.size() && body_[index] >= '0' && body_[index] <= '9') {
      ++index;
    }
  } else {
    return false;
  }
  if (index < body_.size() && body_[index] == '.') {
    ++index;
    const std::size_t fractional_start = index;
    while (index < body_.size() && body_[index] >= '0' && body_[index] <= '9') {
      ++index;
    }
    if (fractional_start == index) {
      return false;
    }
  }
  if (index < body_.size() && (body_[index] == 'e' || body_[index] == 'E')) {
    ++index;
    if (index < body_.size() && (body_[index] == '+' || body_[index] == '-')) {
      ++index;
    }
    const std::size_t exponent_start = index;
    while (index < body_.size() && body_[index] >= '0' && body_[index] <= '9') {
      ++index;
    }
    if (exponent_start == index) {
      return false;
    }
  }
  end = index;
  return true;
}

}  // namespace enenra::json
