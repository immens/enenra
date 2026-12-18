#pragma once

/// @file
/// @brief Fixed-capacity HTTP response framing using ESP-IDF's pinned http_parser implementation.

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

#include "enenra/weather/weather.h"
#include "http_parser.h"

namespace enenra::station {

/// Worker-owned incremental parser. Each feed processes at most the supplied bounded transport
/// chunk. Does not allocate, follow redirects or decompress.
class ForecastHttpResponse final {
 public:
  void reset(std::span<std::uint8_t> payload) noexcept;
  [[nodiscard]] bool feed(std::span<const char> bytes) noexcept;
  /// Record a positive TLS read, even if parsing this fragment fails.
  [[nodiscard]] bool receive(std::span<const char> bytes, std::uint32_t elapsed_ms,
                             weather::TransferProgress& progress) noexcept;
  [[nodiscard]] bool finish() noexcept;
  [[nodiscard]] bool complete() const noexcept { return complete_; }
  [[nodiscard]] bool oversized() const noexcept { return overflow_bytes_ != 0U; }
  /// Advertised body size or a lower bound observed on overflow, saturated to uint32_t.
  [[nodiscard]] std::uint32_t overflow_bytes() const noexcept { return overflow_bytes_; }
  [[nodiscard]] std::size_t size() const noexcept { return size_; }
  /// Original fixed length, or UINT32_MAX when unknown or rejected as oversized.
  [[nodiscard]] std::uint32_t content_length() const noexcept { return content_length_; }
  [[nodiscard]] std::uint16_t status() const noexcept { return parser_.status_code; }
  [[nodiscard]] std::uint32_t retry_after_seconds() const noexcept { return retry_after_; }

 private:
  static int message_begin(http_parser* parser) noexcept;
  static int header_field(http_parser* parser, const char* data, std::size_t size) noexcept;
  static int header_value(http_parser* parser, const char* data, std::size_t size) noexcept;
  static int headers_complete(http_parser* parser) noexcept;
  static int body(http_parser* parser, const char* data, std::size_t size) noexcept;
  static int message_complete(http_parser* parser) noexcept;
  void finish_header() noexcept;

  http_parser parser_{};
  std::span<std::uint8_t> payload_;
  std::array<char, 32> header_name_{};
  std::array<char, 32> header_value_{};
  std::size_t name_size_{};
  std::size_t value_size_{};
  std::size_t header_bytes_{};
  std::size_t size_{};
  std::uint32_t retry_after_{};
  std::uint32_t overflow_bytes_{};
  std::uint32_t content_length_{UINT32_MAX};
  bool reading_value_{};
  bool header_truncated_{};
  bool headers_received_{};
  bool complete_{};
};

}  // namespace enenra::station
