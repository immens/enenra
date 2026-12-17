#include "enenra/core/host_address.h"

namespace enenra::core {
namespace {

// lwIP also accepts hexadecimal parts in one- to four-part IPv4 literals.
// Keep ordinary DNS names such as 0.pool.ntp.org and 0x10.example intact.
bool numeric_labels(std::string_view text) noexcept {
  for (std::size_t count = 0U; count < 4U; ++count) {
    const auto end = text.find('.');
    const auto label = text.substr(0U, end);
    const bool hex = label.starts_with("0x") || label.starts_with("0X");
    const auto digits = hex ? label.substr(2U) : label;
    if (digits.find_first_not_of(hex ? "0123456789abcdefABCDEF" : "0123456789") !=
        std::string_view::npos) {
      return false;
    }
    if (end == std::string_view::npos) {
      return true;
    }
    text.remove_prefix(end + 1U);
  }
  return false;
}

}  // namespace

bool parse_host_address(const std::string_view text, HostAddress& output) noexcept {
  output = {};
  if (text.empty()) {
    return false;
  }
  if (text.find_first_not_of("0123456789.") != std::string_view::npos) {
    return !numeric_labels(text);
  }
  std::size_t start{};
  for (std::size_t index = 0U; index < output.octets.size(); ++index) {
    const auto end = text.find('.', start);
    const auto part = text.substr(start, end - start);
    if (part.empty() || part.size() > 3U ||
        (end == std::string_view::npos) != (index == output.octets.size() - 1U)) {
      return false;
    }
    unsigned value{};
    for (const char digit : part) {
      value = (value * 10U) + static_cast<unsigned>(digit - '0');
    }
    if (value > 255U) {
      return false;
    }
    output.octets[index] = static_cast<std::uint8_t>(value);
    if (index != 0U) {
      output.decimal[output.size++] = '.';
    }
    std::size_t first{};
    while (first + 1U < part.size() && part[first] == '0') {
      ++first;
    }
    for (const char digit : part.substr(first)) {
      output.decimal[output.size++] = digit;
    }
    if (end != std::string_view::npos) {
      start = end + 1U;
    }
  }
  output.numeric = true;
  return true;
}

}  // namespace enenra::core
