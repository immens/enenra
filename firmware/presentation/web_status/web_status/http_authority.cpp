#include "enenra/web/http_authority.h"

#include <charconv>

namespace enenra::web {
namespace {

struct Authority {
  std::string_view host;
  std::uint16_t port{80U};
  bool valid{};
};

Authority parse(const std::string_view value) noexcept {
  Authority result{};
  const auto colon = value.find(':');
  result.host = value.substr(0U, colon);
  if (colon != std::string_view::npos) {
    unsigned port{};
    const auto parsed =
        std::from_chars(value.data() + colon + 1U, value.data() + value.size(), port);
    if (parsed.ec != std::errc{} || parsed.ptr != value.data() + value.size() || port == 0U ||
        port > 65'535U) {
      return {};
    }
    result.port = static_cast<std::uint16_t>(port);
  }
  if (result.host.ends_with('.')) {
    result.host.remove_suffix(1U);
  }
  if (result.host.empty()) {
    return {};
  }
  for (const char ch : result.host) {
    const bool valid_character = (ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') ||
                                 (ch >= '0' && ch <= '9') || ch == '-' || ch == '.';
    if (!valid_character) {
      return {};
    }
  }
  result.valid = true;
  return result;
}

bool equal_name(const std::string_view first, const std::string_view second) noexcept {
  if (first.size() != second.size()) {
    return false;
  }
  const auto lower = [](const char ch) {
    return ch >= 'A' && ch <= 'Z' ? static_cast<char>(ch + ('a' - 'A')) : ch;
  };
  for (std::size_t index = 0; index < first.size(); ++index) {
    if (lower(first[index]) != lower(second[index])) {
      return false;
    }
  }
  return true;
}

}  // namespace

bool device_http_authority(const std::string_view authority, const HttpEndpoint endpoint) noexcept {
  const auto parsed = parse(authority);
  if (!parsed.valid || parsed.port != endpoint.port) {
    return false;
  }
  return parsed.host == endpoint.local_ipv4 || equal_name(parsed.host, endpoint.hostname) ||
         (parsed.host.size() == endpoint.hostname.size() + 6U &&
          equal_name(parsed.host.substr(0U, endpoint.hostname.size()), endpoint.hostname) &&
          equal_name(parsed.host.substr(endpoint.hostname.size()), ".local"));
}

bool same_http_authority(const std::string_view first, const std::string_view second) noexcept {
  const auto left = parse(first);
  const auto right = parse(second);
  return left.valid && right.valid && left.port == right.port && equal_name(left.host, right.host);
}

}  // namespace enenra::web
