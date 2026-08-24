#pragma once

/// @file
/// @brief Private fixed-chunk JSON writer shared by Web API projections.

#include <array>
#include <cstddef>
#include <cstdint>
#include <string_view>

#include "enenra/web/status_api.h"

namespace enenra::web::detail {

class JsonWriter final {
 public:
  explicit JsonWriter(JsonChunkSink sink) noexcept;

  [[nodiscard]] bool append(std::string_view value) noexcept;
  [[nodiscard]] bool quoted(std::string_view value) noexcept;
  [[nodiscard]] bool unsigned_value(std::uint64_t value) noexcept;
  [[nodiscard]] bool float_value(float value) noexcept;
  [[nodiscard]] bool hex_identity(std::uint64_t value) noexcept;
  [[nodiscard]] bool finish() noexcept;

 private:
  [[nodiscard]] bool quoted_byte(unsigned char character) noexcept;
  [[nodiscard]] bool flush() noexcept;

  JsonChunkSink sink_{};
  std::array<char, kWebJsonChunkBytes> buffer_{};
  std::size_t size_{};
  bool valid_{};
};

}  // namespace enenra::web::detail
