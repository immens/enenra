#include "enenra/core/crc32.h"

#include "enenra/binary/blob_cursor.h"

namespace enenra::core {

std::uint32_t crc32_ieee(const std::span<const std::uint8_t> bytes) noexcept {
  std::uint32_t crc = 0xFFFF'FFFFU;
  for (const std::uint8_t byte : bytes) {
    crc ^= byte;
    for (std::uint8_t bit = 0U; bit < 8U; ++bit) {
      const std::uint32_t mask = 0U - (crc & 1U);
      crc = (crc >> 1U) ^ (0xEDB8'8320U & mask);
    }
  }
  return ~crc;
}

bool has_valid_trailing_crc32(const std::span<const std::uint8_t> bytes) noexcept {
  std::uint32_t expected{};
  if (bytes.size() < sizeof(expected)) {
    return false;
  }
  binary::BlobReader trailer(bytes.last(sizeof(expected)));
  return trailer.read_u32(expected) &&
         expected == crc32_ieee(bytes.first(bytes.size() - sizeof(expected)));
}

}  // namespace enenra::core
