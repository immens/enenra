#pragma once

/// @file
/// @brief Allocation-free complementary JSON lexical reader and chunked writer.

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

namespace enenra::json {

inline constexpr std::size_t kChunkBytes = 256U;

enum class ReadStatus : std::uint8_t {
  ok,
  malformed,
  capacity_exceeded,
};

/// Non-owning synchronous destination for one bounded encoded chunk.
struct ChunkSink {
  void* context{};
  bool (*write)(void* context, std::string_view chunk) noexcept {};
};

/// Lexical JSON reader over one caller-owned mutable buffer.
///
/// Endpoint/provider codecs retain schema ownership. This class owns only JSON syntax and decoded
/// primitive handling; it builds no DOM and performs no allocation.
class Reader final {
 public:
  explicit Reader(std::span<std::uint8_t> body) noexcept : body_(body) {}

  void skip_space() noexcept;
  [[nodiscard]] bool consume(std::uint8_t expected) noexcept;
  [[nodiscard]] bool next_is(std::uint8_t value) noexcept;
  [[nodiscard]] bool complete() noexcept;
  [[nodiscard]] ReadStatus string(std::span<std::uint8_t> output, std::size_t maximum_size,
                                  std::size_t& output_size) noexcept;
  [[nodiscard]] ReadStatus in_place_string(std::size_t maximum_size,
                                           std::span<const std::uint8_t>& output) noexcept;
  [[nodiscard]] bool boolean(bool& output) noexcept;
  [[nodiscard]] bool null_value() noexcept;
  [[nodiscard]] bool unsigned_value(std::uint64_t& output) noexcept;
  [[nodiscard]] bool signed_value(std::int64_t& output) noexcept;
  [[nodiscard]] bool number(double& output) noexcept;
  [[nodiscard]] bool skip_value() noexcept;

 private:
  [[nodiscard]] bool consume_raw(std::uint8_t expected) noexcept;
  [[nodiscard]] bool literal(std::string_view value) noexcept;
  [[nodiscard]] static bool append(std::uint8_t value, std::span<std::uint8_t> output,
                                   std::size_t maximum_size, std::size_t& output_size) noexcept;
  [[nodiscard]] bool hex_quad(std::uint32_t& output) noexcept;
  [[nodiscard]] static ReadStatus append_code_point(std::uint32_t code_point,
                                                    std::span<std::uint8_t> output,
                                                    std::size_t maximum_size,
                                                    std::size_t& output_size) noexcept;
  [[nodiscard]] ReadStatus unicode_escape(std::span<std::uint8_t> output, std::size_t maximum_size,
                                          std::size_t& output_size) noexcept;
  [[nodiscard]] ReadStatus escape(std::span<std::uint8_t> output, std::size_t maximum_size,
                                  std::size_t& output_size) noexcept;
  [[nodiscard]] bool skip_primitive() noexcept;
  [[nodiscard]] bool skip_string() noexcept;
  [[nodiscard]] bool scan_number(std::size_t& end) const noexcept;

  std::span<std::uint8_t> body_;
  std::size_t position_{};
};

/// Fixed-chunk JSON writer paired with Reader.
class Writer final {
 public:
  explicit Writer(ChunkSink sink) noexcept;

  [[nodiscard]] bool append(std::string_view value) noexcept;
  [[nodiscard]] bool quoted(std::string_view value) noexcept;
  [[nodiscard]] bool unsigned_value(std::uint64_t value) noexcept;
  [[nodiscard]] bool signed_value(std::int64_t value) noexcept;
  [[nodiscard]] bool float_value(float value) noexcept;
  [[nodiscard]] bool hex_identity(std::uint64_t value) noexcept;
  [[nodiscard]] bool finish() noexcept;

 private:
  [[nodiscard]] bool quoted_byte(unsigned char character) noexcept;
  [[nodiscard]] bool flush() noexcept;

  ChunkSink sink_{};
  std::array<char, kChunkBytes> buffer_{};
  std::size_t size_{};
  bool valid_{};
};

}  // namespace enenra::json
