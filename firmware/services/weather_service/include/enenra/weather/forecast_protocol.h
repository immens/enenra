#pragma once

/// @file
/// @brief Host-testable request and response codec behind the shared forecast transport.

#include "enenra/weather/weather.h"

namespace enenra::weather {

inline constexpr std::size_t kMaximumForecastUrlBytes = 512U;
inline constexpr std::size_t kMaximumForecastRequestBodyBytes = 256U;
inline constexpr std::size_t kCompactForecastPayloadBytes = 4U * 1'024U;
// WeatherAPI can return full hourly records for both dates despite the field selectors.
inline constexpr std::size_t kMaximumForecastPayloadBytes = 48U * 1'024U;

struct ForecastUrl {
  std::array<char, kMaximumForecastUrlBytes> bytes{};
  std::uint16_t size{};

  [[nodiscard]] std::string_view view() const noexcept { return {bytes.data(), size}; }
};

enum class ForecastCodecStatus : std::uint8_t {
  ok,
  invalid_request,
  capacity_exceeded,
  malformed_json,
  missing_field,
  invalid_value,
  inconsistent_arrays,
  provider_error,
  location_unavailable,
};

enum class ForecastKeyLocation : std::uint8_t { none, query, header };

/// Static authentication rule supplied by the selected protocol. The name carries no secret.
struct ForecastAuthentication {
  ForecastKeyLocation location{};
  std::string_view name;
};

/// One protocol per admitted access profile. Codecs own no transport or mutable cache.
class IForecastProtocol {
 public:
  virtual ~IForecastProtocol() = default;
  [[nodiscard]] virtual const WeatherProfile& profile() const noexcept = 0;
  [[nodiscard]] virtual std::string_view host() const noexcept = 0;
  [[nodiscard]] virtual std::size_t payload_capacity() const noexcept {
    return kCompactForecastPayloadBytes;
  }
  [[nodiscard]] virtual ForecastAuthentication authentication() const noexcept { return {}; }
  [[nodiscard]] virtual ForecastCodecStatus build_url(const ForecastQuery& query,
                                                      ForecastUrl& output) const noexcept = 0;
  /// An empty body selects GET. A nonempty body is sent as a key-free JSON POST.
  [[nodiscard]] virtual ForecastCodecStatus build_json_body(const ForecastQuery& /*query*/,
                                                            std::span<char> /*output*/,
                                                            std::size_t& size) const noexcept {
    size = 0U;
    return ForecastCodecStatus::ok;
  }
  [[nodiscard]] virtual ForecastCodecStatus decode(std::span<std::uint8_t> payload,
                                                   const ForecastQuery& query,
                                                   WeatherData& output) const noexcept = 0;
  /// Optional interpretation of a complete HTTP error body. Only typed statuses/codes leave the
  /// codec.
  virtual void classify_http_error(std::span<std::uint8_t> /*payload*/,
                                   const ForecastQuery& /*query*/,
                                   ProviderResult& /*result*/) const noexcept {}
};

[[nodiscard]] const IForecastProtocol* find_weather_protocol(ProviderId provider) noexcept;

/// Returns a safe origin-form request target only for the protocol's exact HTTPS host.
[[nodiscard]] std::string_view validated_forecast_path(const IForecastProtocol& protocol,
                                                       const ForecastUrl& url) noexcept;

/// Validates the static field name and rejects bytes unsafe in an HTTP credential.
[[nodiscard]] bool valid_forecast_authentication(ForecastAuthentication authentication,
                                                 std::string_view key) noexcept;

/// Writes whole percent-encoded bytes to the caller's transport scratch and advances remaining.
[[nodiscard]] std::size_t encode_query_value(std::string_view& remaining,
                                             std::span<char> output) noexcept;

}  // namespace enenra::weather
