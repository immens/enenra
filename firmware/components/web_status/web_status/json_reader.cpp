#include "json_reader.h"

#include <array>
#include <limits>

namespace enenra::web::detail {

void JsonReader::skip_space() noexcept {
  while (position_ < body_.size()) {
    const std::uint8_t value = body_[position_];
    if (value != ' ' && value != '\t' && value != '\r' && value != '\n') {
      return;
    }
    ++position_;
  }
}

bool JsonReader::consume(const std::uint8_t expected) noexcept {
  skip_space();
  if (position_ >= body_.size() || body_[position_] != expected) {
    return false;
  }
  ++position_;
  return true;
}

bool JsonReader::next_is(const std::uint8_t value) noexcept {
  skip_space();
  return position_ < body_.size() && body_[position_] == value;
}

bool JsonReader::complete() noexcept {
  skip_space();
  return position_ == body_.size();
}

JsonReadStatus JsonReader::string(const std::span<std::uint8_t> output,
                                  const std::size_t maximum_size,
                                  std::size_t& output_size) noexcept {
  skip_space();
  output_size = 0U;
  if (!consume_raw('"')) {
    return JsonReadStatus::malformed;
  }
  while (position_ < body_.size()) {
    const std::uint8_t value = body_[position_++];
    if (value == '"') {
      return JsonReadStatus::ok;
    }
    if (value < 0x20U) {
      return JsonReadStatus::malformed;
    }
    if (value != '\\') {
      if (!append(value, output, maximum_size, output_size)) {
        return JsonReadStatus::capacity_exceeded;
      }
      continue;
    }
    const JsonReadStatus escaped = escape(output, maximum_size, output_size);
    if (escaped != JsonReadStatus::ok) {
      return escaped;
    }
  }
  return JsonReadStatus::malformed;
}

JsonReadStatus JsonReader::in_place_string(const std::size_t maximum_size,
                                           std::span<const std::uint8_t>& output) noexcept {
  skip_space();
  if (position_ >= body_.size() || body_[position_] != '"') {
    return JsonReadStatus::malformed;
  }
  const std::size_t decoded_start = position_ + 1U;
  std::size_t decoded_size = 0U;
  const JsonReadStatus status = string(body_.subspan(decoded_start), maximum_size, decoded_size);
  output = status == JsonReadStatus::ok
               ? std::span<const std::uint8_t>{body_.data() + decoded_start, decoded_size}
               : std::span<const std::uint8_t>{};
  return status;
}

bool JsonReader::boolean(bool& output) noexcept {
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

bool JsonReader::null_value() noexcept {
  skip_space();
  return literal("null");
}

bool JsonReader::unsigned_value(std::uint64_t& output) noexcept {
  skip_space();
  if (position_ >= body_.size() || body_[position_] < '0' || body_[position_] > '9') {
    return false;
  }
  if (body_[position_] == '0' && position_ + 1U < body_.size() && body_[position_ + 1U] >= '0' &&
      body_[position_ + 1U] <= '9') {
    return false;
  }
  output = 0U;
  while (position_ < body_.size() && body_[position_] >= '0' && body_[position_] <= '9') {
    const std::uint64_t digit = body_[position_++] - '0';
    if (output > (std::numeric_limits<std::uint64_t>::max() - digit) / 10U) {
      return false;
    }
    output = (output * 10U) + digit;
  }
  return true;
}

bool JsonReader::consume_raw(const std::uint8_t expected) noexcept {
  if (position_ >= body_.size() || body_[position_] != expected) {
    return false;
  }
  ++position_;
  return true;
}

bool JsonReader::literal(const std::string_view value) noexcept {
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

bool JsonReader::append(const std::uint8_t value, const std::span<std::uint8_t> output,
                        const std::size_t maximum_size, std::size_t& output_size) noexcept {
  if (output_size >= maximum_size || output_size >= output.size()) {
    return false;
  }
  output[output_size++] = value;
  return true;
}

bool JsonReader::hex_quad(std::uint32_t& output) noexcept {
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

JsonReadStatus JsonReader::append_code_point(const std::uint32_t code_point,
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
    return JsonReadStatus::malformed;
  }
  for (std::size_t index = 0U; index < encoded_size; ++index) {
    if (!append(encoded[index], output, maximum_size, output_size)) {
      return JsonReadStatus::capacity_exceeded;
    }
  }
  return JsonReadStatus::ok;
}

JsonReadStatus JsonReader::unicode_escape(const std::span<std::uint8_t> output,
                                          const std::size_t maximum_size,
                                          std::size_t& output_size) noexcept {
  std::uint32_t code_point{};
  if (!hex_quad(code_point)) {
    return JsonReadStatus::malformed;
  }
  if (code_point >= 0xD800U && code_point <= 0xDBFFU) {
    if (body_.size() - position_ < 6U || body_[position_] != '\\' || body_[position_ + 1U] != 'u') {
      return JsonReadStatus::malformed;
    }
    position_ += 2U;
    std::uint32_t low{};
    if (!hex_quad(low) || low < 0xDC00U || low > 0xDFFFU) {
      return JsonReadStatus::malformed;
    }
    code_point = 0x10000U + ((code_point - 0xD800U) << 10U) + (low - 0xDC00U);
  } else if (code_point >= 0xDC00U && code_point <= 0xDFFFU) {
    return JsonReadStatus::malformed;
  }
  return append_code_point(code_point, output, maximum_size, output_size);
}

JsonReadStatus JsonReader::escape(const std::span<std::uint8_t> output,
                                  const std::size_t maximum_size,
                                  std::size_t& output_size) noexcept {
  if (position_ >= body_.size()) {
    return JsonReadStatus::malformed;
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
      return JsonReadStatus::malformed;
  }
  return append(decoded, output, maximum_size, output_size) ? JsonReadStatus::ok
                                                            : JsonReadStatus::capacity_exceeded;
}

}  // namespace enenra::web::detail
