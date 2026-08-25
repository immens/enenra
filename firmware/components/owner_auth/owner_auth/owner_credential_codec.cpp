#include "owner_credential_codec.h"

#include <algorithm>
#include <array>
#include <cstddef>

#include "enenra/core/crc32.h"

namespace enenra::auth::detail {
namespace {

constexpr std::array<std::uint8_t, 4> kMagic{'E', 'N', 'A', 'U'};
constexpr std::size_t kFormatOffset = 4U;
constexpr std::size_t kAlgorithmOffset = 6U;
constexpr std::size_t kIterationsOffset = 8U;
constexpr std::size_t kSaltOffset = 12U;
constexpr std::size_t kVerifierOffset = kSaltOffset + kOwnerSaltBytes;
constexpr std::size_t kCrcOffset = kVerifierOffset + kOwnerVerifierBytes;
static_assert(kCrcOffset + sizeof(std::uint32_t) == kOwnerCredentialRecordBytes);

void write_u16(OwnerCredentialBytes& output, const std::size_t offset,
               const std::uint16_t value) noexcept {
  output[offset] = static_cast<std::uint8_t>(value & 0xFFU);
  output[offset + 1U] = static_cast<std::uint8_t>(value >> 8U);
}

void write_u32(OwnerCredentialBytes& output, const std::size_t offset,
               const std::uint32_t value) noexcept {
  for (std::size_t index = 0U; index < sizeof(value); ++index) {
    output[offset + index] = static_cast<std::uint8_t>(value >> (8U * index));
  }
}

[[nodiscard]] std::uint16_t read_u16(const std::span<const std::uint8_t> bytes,
                                     const std::size_t offset) noexcept {
  return static_cast<std::uint16_t>(bytes[offset]) |
         (static_cast<std::uint16_t>(bytes[offset + 1U]) << 8U);
}

[[nodiscard]] std::uint32_t read_u32(const std::span<const std::uint8_t> bytes,
                                     const std::size_t offset) noexcept {
  std::uint32_t result{};
  for (std::size_t index = 0U; index < sizeof(result); ++index) {
    result |= static_cast<std::uint32_t>(bytes[offset + index]) << (8U * index);
  }
  return result;
}

}  // namespace

OwnerCredentialCodecStatus encode_owner_credential(const OwnerCredentialMaterial& material,
                                                   OwnerCredentialBytes& output) noexcept {
  output.fill(0U);
  std::copy(kMagic.begin(), kMagic.end(), output.begin());
  write_u16(output, kFormatOffset, kOwnerCredentialFormatVersion);
  write_u16(output, kAlgorithmOffset, kOwnerCredentialAlgorithmPbkdf2HmacSha256);
  write_u32(output, kIterationsOffset, kOwnerPbkdf2Iterations);
  std::copy(material.salt.begin(), material.salt.end(), output.begin() + kSaltOffset);
  std::copy(material.verifier.begin(), material.verifier.end(), output.begin() + kVerifierOffset);
  write_u32(output, kCrcOffset, core::crc32_ieee({output.data(), kCrcOffset}));
  return OwnerCredentialCodecStatus::ok;
}

OwnerCredentialCodecStatus decode_owner_credential(const std::span<const std::uint8_t> bytes,
                                                   OwnerCredentialMaterial& output) noexcept {
  if (bytes.size() != kOwnerCredentialRecordBytes ||
      read_u32(bytes, kCrcOffset) != core::crc32_ieee(bytes.first(kCrcOffset)) ||
      !std::equal(kMagic.begin(), kMagic.end(), bytes.begin())) {
    return OwnerCredentialCodecStatus::corrupt;
  }
  if (read_u16(bytes, kFormatOffset) != kOwnerCredentialFormatVersion ||
      read_u16(bytes, kAlgorithmOffset) != kOwnerCredentialAlgorithmPbkdf2HmacSha256 ||
      read_u32(bytes, kIterationsOffset) != kOwnerPbkdf2Iterations) {
    return OwnerCredentialCodecStatus::incompatible;
  }
  std::copy_n(bytes.begin() + kSaltOffset, output.salt.size(), output.salt.begin());
  std::copy_n(bytes.begin() + kVerifierOffset, output.verifier.size(), output.verifier.begin());
  return OwnerCredentialCodecStatus::ok;
}

}  // namespace enenra::auth::detail
