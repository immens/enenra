#include "enenra/weather/forecast_protocol.h"

#include <algorithm>

#include "enenra/weather/open_meteo_codec.h"

namespace enenra::weather {

const IForecastProtocol& weatherapi_protocol() noexcept;
const IForecastProtocol& yandex_protocol() noexcept;

const IForecastProtocol* find_weather_protocol(const ProviderId provider) noexcept {
  switch (provider) {
    case ProviderId::open_meteo:
      return &open_meteo_protocol();
    case ProviderId::weatherapi:
      return &weatherapi_protocol();
    case ProviderId::yandex:
      return &yandex_protocol();
    case ProviderId::count:
      return nullptr;
  }
  return nullptr;
}

std::string_view validated_forecast_path(const IForecastProtocol& protocol,
                                         const ForecastUrl& url) noexcept {
  if (url.size >= url.bytes.size()) {
    return {};
  }
  auto path = url.view();
  constexpr std::string_view scheme{"https://"};
  const auto host = protocol.host();
  if (host.empty() || !path.starts_with(scheme)) {
    return {};
  }
  path.remove_prefix(scheme.size());
  if (!path.starts_with(host)) {
    return {};
  }
  path.remove_prefix(host.size());
  if (!path.starts_with('/') || path.starts_with("//") ||
      std::ranges::any_of(path, [](const char byte) {
        return byte < '!' || byte > '~' || byte == '#' || byte == '\\';
      })) {
    return {};
  }
  return path;
}

bool valid_forecast_authentication(const ForecastAuthentication authentication,
                                   const std::string_view key) noexcept {
  switch (authentication.location) {
    case ForecastKeyLocation::none:
      return authentication.name.empty() && key.empty();
    case ForecastKeyLocation::query:
    case ForecastKeyLocation::header:
      return !authentication.name.empty() && !key.empty() &&
             std::ranges::all_of(authentication.name,
                                 [](const char byte) {
                                   return (byte >= 'A' && byte <= 'Z') ||
                                          (byte >= 'a' && byte <= 'z') ||
                                          (byte >= '0' && byte <= '9') || byte == '-' ||
                                          byte == '_';
                                 }) &&
             std::ranges::all_of(key, [](const char byte) { return byte >= ' ' && byte <= '~'; });
  }
  return false;
}

std::size_t encode_query_value(std::string_view& remaining, const std::span<char> output) noexcept {
  constexpr std::string_view hex{"0123456789ABCDEF"};
  std::size_t size{};
  while (!remaining.empty() && size < output.size()) {
    const auto byte = static_cast<unsigned char>(remaining.front());
    const bool unreserved = (byte >= 'A' && byte <= 'Z') || (byte >= 'a' && byte <= 'z') ||
                            (byte >= '0' && byte <= '9') || byte == '-' || byte == '_' ||
                            byte == '.' || byte == '~';
    if (unreserved) {
      output[size++] = static_cast<char>(byte);
    } else {
      if (output.size() - size < 3U) {
        break;
      }
      output[size++] = '%';
      output[size++] = hex[byte >> 4U];
      output[size++] = hex[byte & 0x0FU];
    }
    remaining.remove_prefix(1U);
  }
  return size;
}

}  // namespace enenra::weather
