#pragma once

/// @file
/// @brief Private allocation-free JSON reader paired with JsonWriter.

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

namespace enenra::web::detail {

enum class JsonReadStatus : std::uint8_t {
  ok,
  malformed,
  capacity_exceeded,
};

/// Lexical JSON reader over one caller-owned mutable buffer.
///
/// Schema ownership remains with endpoint codecs. This type only provides the inverse primitives
/// of JsonWriter: punctuation, decoded strings, booleans, null, and unsigned integers.
class JsonReader final {
 public:
  explicit JsonReader(std::span<std::uint8_t> body) noexcept : body_(body) {}

  void skip_space() noexcept;
  [[nodiscard]] bool consume(std::uint8_t expected) noexcept;
  [[nodiscard]] bool next_is(std::uint8_t value) noexcept;
  [[nodiscard]] bool complete() noexcept;
  [[nodiscard]] JsonReadStatus string(std::span<std::uint8_t> output, std::size_t maximum_size,
                                      std::size_t& output_size) noexcept;
  [[nodiscard]] JsonReadStatus in_place_string(std::size_t maximum_size,
                                               std::span<const std::uint8_t>& output) noexcept;
  [[nodiscard]] bool boolean(bool& output) noexcept;
  [[nodiscard]] bool null_value() noexcept;
  [[nodiscard]] bool unsigned_value(std::uint64_t& output) noexcept;

 private:
  [[nodiscard]] bool consume_raw(std::uint8_t expected) noexcept;
  [[nodiscard]] bool literal(std::string_view value) noexcept;
  [[nodiscard]] static bool append(std::uint8_t value, std::span<std::uint8_t> output,
                                   std::size_t maximum_size, std::size_t& output_size) noexcept;
  [[nodiscard]] bool hex_quad(std::uint32_t& output) noexcept;
  [[nodiscard]] static JsonReadStatus append_code_point(std::uint32_t code_point,
                                                        std::span<std::uint8_t> output,
                                                        std::size_t maximum_size,
                                                        std::size_t& output_size) noexcept;
  [[nodiscard]] JsonReadStatus unicode_escape(std::span<std::uint8_t> output,
                                              std::size_t maximum_size,
                                              std::size_t& output_size) noexcept;
  [[nodiscard]] JsonReadStatus escape(std::span<std::uint8_t> output, std::size_t maximum_size,
                                      std::size_t& output_size) noexcept;

  std::span<std::uint8_t> body_;
  std::size_t position_{};
};

}  // namespace enenra::web::detail
