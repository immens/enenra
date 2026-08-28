#include "enenra/core/utf8.h"

#include <cstddef>

namespace enenra::core {

bool is_valid_utf8(const std::span<const std::uint8_t> value,
                   const Utf8NulPolicy nul_policy) noexcept {
  for (std::size_t index = 0U; index < value.size();) {
    const std::uint8_t first = value[index];
    if (first == 0U && nul_policy == Utf8NulPolicy::reject) {
      return false;
    }
    if (first <= 0x7FU) {
      ++index;
      continue;
    }

    std::size_t continuation_count{};
    std::uint32_t code_point{};
    std::uint32_t minimum{};
    if (first >= 0xC2U && first <= 0xDFU) {
      continuation_count = 1U;
      code_point = first & 0x1FU;
      minimum = 0x80U;
    } else if (first >= 0xE0U && first <= 0xEFU) {
      continuation_count = 2U;
      code_point = first & 0x0FU;
      minimum = 0x800U;
    } else if (first >= 0xF0U && first <= 0xF4U) {
      continuation_count = 3U;
      code_point = first & 0x07U;
      minimum = 0x1'0000U;
    } else {
      return false;
    }
    if (continuation_count > value.size() - index - 1U) {
      return false;
    }
    for (std::size_t offset = 1U; offset <= continuation_count; ++offset) {
      const std::uint8_t continuation = value[index + offset];
      if ((continuation & 0xC0U) != 0x80U) {
        return false;
      }
      code_point = (code_point << 6U) | (continuation & 0x3FU);
    }
    if (code_point < minimum || code_point > 0x10'FFFFU ||
        (code_point >= 0xD800U && code_point <= 0xDFFFU)) {
      return false;
    }
    index += continuation_count + 1U;
  }
  return true;
}

}  // namespace enenra::core
