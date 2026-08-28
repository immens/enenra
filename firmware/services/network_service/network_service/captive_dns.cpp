#include "enenra/network/captive_dns.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>

namespace enenra::network {
namespace {

constexpr std::size_t kHeaderBytes = 12U;
constexpr std::size_t kAnswerBytes = 16U;
constexpr std::size_t kQuestionStart = kHeaderBytes;
constexpr std::uint16_t kResponseFlags = 0x8400U;
constexpr std::uint16_t kRecursionDesired = 0x0100U;
constexpr std::uint16_t kQueryResponse = 0x8000U;
constexpr std::uint16_t kOpcodeMask = 0x7800U;
constexpr std::uint16_t kTypeA = 1U;
constexpr std::uint16_t kClassInternet = 1U;
constexpr std::uint32_t kAnswerTtlSeconds = 60U;

[[nodiscard]] constexpr std::uint16_t read_u16(const std::span<const std::uint8_t> bytes,
                                               const std::size_t offset) noexcept {
  return static_cast<std::uint16_t>((static_cast<std::uint16_t>(bytes[offset]) << 8U) |
                                    static_cast<std::uint16_t>(bytes[offset + 1U]));
}

constexpr void write_u16(const std::span<std::uint8_t> bytes, const std::size_t offset,
                         const std::uint16_t value) noexcept {
  bytes[offset] = static_cast<std::uint8_t>(value >> 8U);
  bytes[offset + 1U] = static_cast<std::uint8_t>(value & 0xFFU);
}

constexpr void write_u32(const std::span<std::uint8_t> bytes, const std::size_t offset,
                         const std::uint32_t value) noexcept {
  bytes[offset] = static_cast<std::uint8_t>(value >> 24U);
  bytes[offset + 1U] = static_cast<std::uint8_t>((value >> 16U) & 0xFFU);
  bytes[offset + 2U] = static_cast<std::uint8_t>((value >> 8U) & 0xFFU);
  bytes[offset + 3U] = static_cast<std::uint8_t>(value & 0xFFU);
}

[[nodiscard]] bool find_question_end(const std::span<const std::uint8_t> query,
                                     std::size_t& question_end) noexcept {
  std::size_t cursor = kQuestionStart;
  std::size_t encoded_name_bytes = 0U;
  while (cursor < query.size()) {
    const std::uint8_t label_bytes = query[cursor++];
    ++encoded_name_bytes;
    if (label_bytes == 0U) {
      if (cursor + 4U > query.size()) {
        return false;
      }
      question_end = cursor + 4U;
      return true;
    }
    if ((label_bytes & 0xC0U) != 0U || label_bytes > 63U || cursor + label_bytes > query.size()) {
      return false;
    }
    encoded_name_bytes += label_bytes;
    if (encoded_name_bytes > 255U) {
      return false;
    }
    cursor += label_bytes;
  }
  return false;
}

}  // namespace

CaptiveDnsResponseStatus build_captive_dns_response(const std::span<const std::uint8_t> query,
                                                    const Ipv4Address& captive_address,
                                                    const std::span<std::uint8_t> output,
                                                    std::size_t& response_size) noexcept {
  response_size = 0U;
  if (query.size() < kHeaderBytes || query.size() > kMaximumCaptiveDnsQueryBytes) {
    return CaptiveDnsResponseStatus::invalid_query;
  }

  const std::uint16_t query_flags = read_u16(query, 2U);
  if ((query_flags & (kQueryResponse | kOpcodeMask)) != 0U || read_u16(query, 4U) != 1U) {
    return CaptiveDnsResponseStatus::invalid_query;
  }

  std::size_t question_end = 0U;
  if (!find_question_end(query, question_end)) {
    return CaptiveDnsResponseStatus::invalid_query;
  }
  const std::uint16_t query_type = read_u16(query, question_end - 4U);
  const std::uint16_t query_class = read_u16(query, question_end - 2U);
  const bool answer_ipv4 = query_type == kTypeA && query_class == kClassInternet;
  const std::size_t required_bytes = question_end + (answer_ipv4 ? kAnswerBytes : 0U);
  if (required_bytes > output.size()) {
    return CaptiveDnsResponseStatus::output_too_small;
  }

  if (query.data() != output.data()) {
    std::copy_n(query.begin(), question_end, output.begin());
  }
  write_u16(output, 2U,
            static_cast<std::uint16_t>(kResponseFlags | (query_flags & kRecursionDesired)));
  write_u16(output, 4U, 1U);
  write_u16(output, 6U, answer_ipv4 ? 1U : 0U);
  write_u16(output, 8U, 0U);
  write_u16(output, 10U, 0U);

  if (answer_ipv4) {
    std::size_t cursor = question_end;
    output[cursor++] = 0xC0U;
    output[cursor++] = static_cast<std::uint8_t>(kQuestionStart);
    write_u16(output, cursor, kTypeA);
    cursor += 2U;
    write_u16(output, cursor, kClassInternet);
    cursor += 2U;
    write_u32(output, cursor, kAnswerTtlSeconds);
    cursor += 4U;
    write_u16(output, cursor, 4U);
    cursor += 2U;
    std::copy(captive_address.octets.begin(), captive_address.octets.end(),
              output.begin() + static_cast<std::ptrdiff_t>(cursor));
  }

  response_size = required_bytes;
  return CaptiveDnsResponseStatus::response_ready;
}

}  // namespace enenra::network
