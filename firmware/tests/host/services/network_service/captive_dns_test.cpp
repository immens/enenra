#include "enenra/network/captive_dns.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

namespace {

using enenra::network::build_captive_dns_response;
using enenra::network::CaptiveDnsResponseStatus;
using enenra::network::Ipv4Address;
using enenra::network::kMaximumCaptiveDnsResponseBytes;

struct Query final {
  std::array<std::uint8_t, 96U> bytes{};
  std::size_t size{};
};

constexpr void append_u16(Query& query, const std::uint16_t value) noexcept {
  query.bytes[query.size++] = static_cast<std::uint8_t>(value >> 8U);
  query.bytes[query.size++] = static_cast<std::uint8_t>(value & 0xFFU);
}

[[nodiscard]] Query make_query(const std::string_view name, const std::uint16_t type) noexcept {
  Query query{};
  append_u16(query, 0x1234U);
  append_u16(query, 0x0100U);
  append_u16(query, 1U);
  append_u16(query, 0U);
  append_u16(query, 0U);
  append_u16(query, 0U);

  std::size_t label_start = 0U;
  while (label_start < name.size()) {
    const std::size_t separator = name.find('.', label_start);
    const std::size_t label_end = separator == std::string_view::npos ? name.size() : separator;
    query.bytes[query.size++] = static_cast<std::uint8_t>(label_end - label_start);
    for (std::size_t index = label_start; index < label_end; ++index) {
      query.bytes[query.size++] = static_cast<std::uint8_t>(name[index]);
    }
    label_start = label_end + 1U;
  }
  query.bytes[query.size++] = 0U;
  append_u16(query, type);
  append_u16(query, 1U);
  return query;
}

[[nodiscard]] constexpr std::uint16_t read_u16(const std::span<const std::uint8_t> bytes,
                                               const std::size_t offset) noexcept {
  return static_cast<std::uint16_t>((static_cast<std::uint16_t>(bytes[offset]) << 8U) |
                                    bytes[offset + 1U]);
}

TEST_CASE("captive DNS answers an IPv4 query in bounded caller-owned storage") {
  Query query = make_query("connectivitycheck.gstatic.com", 1U);
  std::array<std::uint8_t, kMaximumCaptiveDnsResponseBytes> packet{};
  std::copy_n(query.bytes.begin(), query.size, packet.begin());
  std::size_t response_size = 0U;

  const auto status = build_captive_dns_response(
      std::span<const std::uint8_t>{packet.data(), query.size},
      Ipv4Address::from_octets(192U, 168U, 4U, 1U), packet, response_size);

  CHECK_EQ(status, CaptiveDnsResponseStatus::response_ready);
  CHECK_EQ(response_size, query.size + 16U);
  CHECK_EQ(read_u16(packet, 0U), 0x1234U);
  CHECK_EQ(read_u16(packet, 2U), 0x8500U);
  CHECK_EQ(read_u16(packet, 4U), 1U);
  CHECK_EQ(read_u16(packet, 6U), 1U);
  const std::size_t answer = query.size;
  CHECK_EQ(packet[answer], 0xC0U);
  CHECK_EQ(packet[answer + 1U], 12U);
  CHECK_EQ(read_u16(packet, answer + 2U), 1U);
  CHECK_EQ(read_u16(packet, answer + 4U), 1U);
  CHECK_EQ(read_u16(packet, answer + 10U), 4U);
  CHECK_EQ(packet[answer + 12U], 192U);
  CHECK_EQ(packet[answer + 13U], 168U);
  CHECK_EQ(packet[answer + 14U], 4U);
  CHECK_EQ(packet[answer + 15U], 1U);
}

TEST_CASE("captive DNS completes non-IPv4 questions without inventing an answer") {
  Query query = make_query("captive.apple.com", 28U);
  query.bytes[10U] = 0U;
  query.bytes[11U] = 1U;
  query.bytes[query.size++] = 0xAAU;
  query.bytes[query.size++] = 0xBBU;
  std::array<std::uint8_t, kMaximumCaptiveDnsResponseBytes> response{};
  std::size_t response_size = 0U;

  const auto status = build_captive_dns_response(
      std::span<const std::uint8_t>{query.bytes.data(), query.size},
      Ipv4Address::from_octets(192U, 168U, 4U, 1U), response, response_size);

  CHECK_EQ(status, CaptiveDnsResponseStatus::response_ready);
  CHECK_EQ(response_size, query.size - 2U);
  CHECK_EQ(read_u16(response, 6U), 0U);
  CHECK_EQ(read_u16(response, 10U), 0U);
}

TEST_CASE("captive DNS rejects malformed or unbounded queries") {
  Query compressed = make_query("example.com", 1U);
  compressed.bytes[12U] = 0xC0U;
  std::array<std::uint8_t, kMaximumCaptiveDnsResponseBytes> response{};
  std::size_t response_size = 7U;
  CHECK_EQ(build_captive_dns_response(
               std::span<const std::uint8_t>{compressed.bytes.data(), compressed.size},
               Ipv4Address::from_octets(192U, 168U, 4U, 1U), response, response_size),
           CaptiveDnsResponseStatus::invalid_query);
  CHECK_EQ(response_size, 0U);

  Query multiple = make_query("example.com", 1U);
  multiple.bytes[5U] = 2U;
  CHECK_EQ(build_captive_dns_response(
               std::span<const std::uint8_t>{multiple.bytes.data(), multiple.size},
               Ipv4Address::from_octets(192U, 168U, 4U, 1U), response, response_size),
           CaptiveDnsResponseStatus::invalid_query);

  Query valid = make_query("example.com", 1U);
  std::array<std::uint8_t, 16U> short_output{};
  CHECK_EQ(build_captive_dns_response(std::span<const std::uint8_t>{valid.bytes.data(), valid.size},
                                      Ipv4Address::from_octets(192U, 168U, 4U, 1U), short_output,
                                      response_size),
           CaptiveDnsResponseStatus::output_too_small);
  CHECK_EQ(response_size, 0U);
}

}  // namespace
