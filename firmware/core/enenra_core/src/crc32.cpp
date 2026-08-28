#include "enenra/core/crc32.h"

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

}  // namespace enenra::core
