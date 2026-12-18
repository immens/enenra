#include "platform/forecast_http_response.h"

#include <algorithm>
#include <charconv>
#include <cstring>
#include <string_view>

namespace enenra::station {

void ForecastHttpResponse::reset(const std::span<std::uint8_t> payload) noexcept {
  *this = {};
  payload_ = payload;
  http_parser_init(&parser_, HTTP_RESPONSE);
  parser_.data = this;
}

bool ForecastHttpResponse::receive(const std::span<const char> bytes,
                                   const std::uint32_t elapsed_ms,
                                   weather::TransferProgress& progress) noexcept {
  const auto offset = weather::TransferProgress::offset_ms(elapsed_ms);
  if (progress.first_byte_ms == weather::TransferProgress::kAbsentMs) {
    progress.first_byte_ms = offset;
  }
  progress.last_byte_ms = offset;
  progress.socket_bytes_since_http = 0U;
  progress.received_bytes += static_cast<std::uint32_t>(
      std::min<std::size_t>(bytes.size(), UINT32_MAX - progress.received_bytes));
  const bool valid = feed(bytes);
  if (headers_received_ && progress.headers_complete_ms == weather::TransferProgress::kAbsentMs) {
    progress.headers_complete_ms = offset;
  }
  if (size_ != 0U && progress.first_body_ms == weather::TransferProgress::kAbsentMs) {
    progress.first_body_ms = offset;
  }
  return valid;
}

bool ForecastHttpResponse::feed(const std::span<const char> bytes) noexcept {
  if (complete_ || oversized()) {
    return false;
  }
  const http_parser_settings settings{
      .on_message_begin = message_begin,
      .on_url = nullptr,
      .on_status = nullptr,
      .on_header_field = header_field,
      .on_header_value = header_value,
      .on_headers_complete = headers_complete,
      .on_body = body,
      .on_message_complete = message_complete,
      .on_chunk_header = nullptr,
      .on_chunk_complete = nullptr,
  };
  const auto consumed = http_parser_execute(&parser_, &settings, bytes.data(), bytes.size());
  return consumed == bytes.size() && HTTP_PARSER_ERRNO(&parser_) == HPE_OK;
}

bool ForecastHttpResponse::finish() noexcept { return complete_ || (feed({}) && complete_); }

int ForecastHttpResponse::message_begin(http_parser* const parser) noexcept {
  return static_cast<ForecastHttpResponse*>(parser->data)->complete_ ? 1 : 0;
}

int ForecastHttpResponse::header_field(http_parser* const parser, const char* const data,
                                       const std::size_t size) noexcept {
  auto& self = *static_cast<ForecastHttpResponse*>(parser->data);
  if (self.reading_value_) {
    self.finish_header();
  }
  self.header_bytes_ += size;
  if (self.header_bytes_ > 4'096U) {
    return 1;
  }
  const auto copied = std::min(size, self.header_name_.size() - self.name_size_);
  for (std::size_t index = 0; index < copied; ++index) {
    const char ch = data[index];
    self.header_name_[self.name_size_ + index] =
        ch >= 'A' && ch <= 'Z' ? static_cast<char>(ch + ('a' - 'A')) : ch;
  }
  self.name_size_ += copied;
  self.header_truncated_ = self.header_truncated_ || copied != size;
  return 0;
}

int ForecastHttpResponse::header_value(http_parser* const parser, const char* const data,
                                       const std::size_t size) noexcept {
  auto& self = *static_cast<ForecastHttpResponse*>(parser->data);
  self.reading_value_ = true;
  self.header_bytes_ += size;
  if (self.header_bytes_ > 4'096U) {
    return 1;
  }
  const auto copied = std::min(size, self.header_value_.size() - self.value_size_);
  std::memcpy(self.header_value_.data() + self.value_size_, data, copied);
  self.value_size_ += copied;
  self.header_truncated_ = self.header_truncated_ || copied != size;
  return 0;
}

void ForecastHttpResponse::finish_header() noexcept {
  if (!header_truncated_ && std::string_view{header_name_.data(), name_size_} == "retry-after") {
    std::uint32_t value{};
    const auto parsed =
        std::from_chars(header_value_.data(), header_value_.data() + value_size_, value);
    if (parsed.ec == std::errc{} && parsed.ptr == header_value_.data() + value_size_) {
      retry_after_ = value;
    }
  }
  name_size_ = 0U;
  value_size_ = 0U;
  reading_value_ = false;
  header_truncated_ = false;
}

int ForecastHttpResponse::headers_complete(http_parser* const parser) noexcept {
  auto& self = *static_cast<ForecastHttpResponse*>(parser->data);
  self.finish_header();
  self.headers_received_ = true;
  if (parser->content_length != UINT64_MAX && parser->content_length > self.payload_.size()) {
    self.overflow_bytes_ =
        static_cast<std::uint32_t>(std::min<std::uint64_t>(parser->content_length, UINT32_MAX));
    return -1;
  }
  // The parser counts this down while processing the body.
  if (parser->content_length != UINT64_MAX) {
    self.content_length_ = static_cast<std::uint32_t>(parser->content_length);
  }
  // One final response only; no informational chains or protocol upgrade for this fixed GET
  // endpoint.
  return parser->status_code < 200U || parser->upgrade != 0U ? -1 : 0;
}

int ForecastHttpResponse::body(http_parser* const parser, const char* const data,
                               const std::size_t size) noexcept {
  auto& self = *static_cast<ForecastHttpResponse*>(parser->data);
  if (size > self.payload_.size() - self.size_) {
    constexpr std::size_t maximum_reported_bytes = UINT32_MAX;
    const auto copied = std::min(self.size_, maximum_reported_bytes);
    const auto remaining = maximum_reported_bytes - copied;
    self.overflow_bytes_ = static_cast<std::uint32_t>(copied + std::min(size, remaining));
    return 1;
  }
  std::memcpy(self.payload_.data() + self.size_, data, size);
  self.size_ += size;
  return 0;
}

int ForecastHttpResponse::message_complete(http_parser* const parser) noexcept {
  static_cast<ForecastHttpResponse*>(parser->data)->complete_ = true;
  return 0;
}

}  // namespace enenra::station
