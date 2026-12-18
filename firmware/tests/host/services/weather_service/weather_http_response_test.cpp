#include <doctest/doctest.h>

#include <array>
#include <string>
#include <string_view>

#include "platform/forecast_http_response.h"

namespace {
using enenra::station::ForecastHttpResponse;

bool fragmented(ForecastHttpResponse& response, const std::string_view data) {
  for (const char& byte : data) {
    if (!response.feed({&byte, 1U})) {
      return false;
    }
  }
  return true;
}
}  // namespace

TEST_CASE("WTHR-013 distinguish fragmented headers, chunk framing and body progress") {
  using enenra::weather::TransferProgress;
  std::array<std::uint8_t, 32> payload{};
  ForecastHttpResponse response;
  response.reset(payload);
  TransferProgress progress{};
  constexpr std::string_view partial = "HTTP/1.1 200 OK\r\nTransfer-Encoding: chunked\r\n";
  CHECK(response.receive(partial, 42U, progress));
  CHECK_EQ(response.status(), 200U);
  CHECK_EQ(progress.headers_complete_ms, TransferProgress::kAbsentMs);
  CHECK_EQ(progress.first_body_ms, TransferProgress::kAbsentMs);
  CHECK_EQ(TransferProgress::offset_ms(UINT32_MAX), TransferProgress::kAbsentMs - 1U);
  CHECK_EQ(progress.received_bytes, partial.size());
  progress.socket_bytes = 123U;
  progress.socket_bytes_since_http = 42U;
  CHECK(response.receive(std::string_view{"\r\n2\r\n"}, 60U, progress));
  CHECK_EQ(progress.socket_bytes, 123U);
  CHECK_EQ(progress.socket_bytes_since_http, 0U);
  CHECK_EQ(progress.headers_complete_ms, 60U);
  CHECK_EQ(progress.first_body_ms, TransferProgress::kAbsentMs);
  CHECK(response.receive(std::string_view{"a"}, 80U, progress));
  CHECK_EQ(progress.first_body_ms, 80U);
  CHECK_FALSE(response.complete());
  CHECK(response.receive(std::string_view{"b\r\n0\r\n\r\n"}, 95U, progress));
  CHECK(response.complete());
  CHECK_EQ(progress.first_byte_ms, 42U);
  CHECK_EQ(progress.headers_complete_ms, 60U);
  CHECK_EQ(progress.first_body_ms, 80U);
  CHECK_EQ(progress.last_byte_ms, 95U);
  CHECK_EQ(progress.received_bytes, partial.size() + 14U);
  CHECK_EQ(response.size(), 2U);

  response.reset(payload);
  progress = {};
  CHECK(response.receive(std::string_view{"HTTP/1.1 200 OK\r\nContent-Length: 3\r\n\r\na"}, 1U,
                         progress));
  CHECK_EQ(progress.headers_complete_ms, 1U);
  CHECK_EQ(progress.first_body_ms, 1U);
  CHECK_FALSE(response.finish());
}

TEST_CASE("WTHR-013 bounded HTTP framing accepts fragmented fixed and chunked responses") {
  std::array<std::uint8_t, 32> payload{};
  ForecastHttpResponse response;
  response.reset(payload);
  CHECK(fragmented(response, "HTTP/1.1 200 OK\r\nContent-Length: 3\r\n\r\nabc"));
  CHECK(response.complete());
  CHECK_EQ(response.content_length(), 3U);
  CHECK_EQ(response.size(), 3U);
  response.reset(payload);
  CHECK(fragmented(response,
                   "HTTP/1.1 429 Too Many Requests\r\nRetry-After: 120\r\nTransfer-Encoding: "
                   "chunked\r\n\r\n2\r\nab\r\n1\r\nc\r\n0\r\n\r\n"));
  CHECK(response.complete());
  CHECK_EQ(response.retry_after_seconds(), 120U);
  CHECK_EQ(response.status(), 429U);
  CHECK_EQ(response.content_length(), UINT32_MAX);
  CHECK_EQ(response.size(), 3U);
}

TEST_CASE("WTHR-013 HTTP overflow aborts immediately instead of draining the peer") {
  std::array<std::uint8_t, 2> payload{};
  ForecastHttpResponse response;
  response.reset(payload);
  CHECK_FALSE(fragmented(response, "HTTP/1.1 200 OK\r\nContent-Length: 3\r\n\r\n"));
  CHECK(response.oversized());
  CHECK_EQ(response.overflow_bytes(), 3U);
  CHECK_EQ(response.size(), 0U);
  response.reset(payload);
  CHECK_FALSE(
      fragmented(response, "HTTP/1.1 200 OK\r\nTransfer-Encoding: chunked\r\n\r\n3\r\nabc"));
  CHECK(response.oversized());
  CHECK_EQ(response.overflow_bytes(), 3U);
  CHECK_LE(response.size(), payload.size());
  response.reset(payload);
  CHECK_EQ(response.overflow_bytes(), 0U);
  CHECK_FALSE(fragmented(response, "HTTP/1.1 200 OK\r\nContent-Length: 4294967296\r\n\r\n"));
  CHECK_EQ(response.overflow_bytes(), UINT32_MAX);
}

TEST_CASE("WTHR-013 truncated response is never a successful acquisition") {
  std::array<std::uint8_t, 32> payload{};
  ForecastHttpResponse response;
  response.reset(payload);
  CHECK(fragmented(response, "HTTP/1.1 200 OK\r\nContent-Length: 3\r\n\r\nab"));
  CHECK_EQ(response.content_length(), 3U);
  CHECK_EQ(response.size(), 2U);
  CHECK_FALSE(response.complete());
  CHECK_FALSE(response.finish());
  response.reset(payload);
  CHECK(fragmented(response, "HTTP/1.1 200 OK\r\nConnection: close\r\n\r\nabc"));
  CHECK_EQ(response.content_length(), UINT32_MAX);
  CHECK_FALSE(response.complete());
  CHECK(response.finish());
}

TEST_CASE("WTHR-013 response headers and Retry-After are bounded") {
  std::array<std::uint8_t, 32> payload{};
  ForecastHttpResponse response;
  response.reset(payload);
  CHECK_FALSE(fragmented(response, "HTTP/1.1 200 OK\r\nX-Long: " + std::string(4'097U, 'a')));
  response.reset(payload);
  CHECK(fragmented(
      response,
      "HTTP/1.1 429 Too Many Requests\r\nRetry-After: 42949672960\r\nContent-Length: 0\r\n\r\n"));
  CHECK(response.complete());
  CHECK_EQ(response.retry_after_seconds(), 0U);
}
