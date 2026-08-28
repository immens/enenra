#pragma once

/// @file
/// @brief Private fixed-layout owner-verifier persistence codec.

#include <array>
#include <cstdint>
#include <span>

#include "enenra/auth/owner_auth.h"

namespace enenra::auth::detail {

inline constexpr std::uint16_t kOwnerCredentialFormatVersion = 1U;
inline constexpr std::uint16_t kOwnerCredentialAlgorithmPbkdf2HmacSha256 = 1U;

struct OwnerCredentialMaterial {
  OwnerSalt salt{};
  OwnerVerifier verifier{};
};

enum class OwnerCredentialCodecStatus : std::uint8_t {
  ok,
  corrupt,
  incompatible,
};

using OwnerCredentialBytes = std::array<std::uint8_t, kOwnerCredentialRecordBytes>;

[[nodiscard]] OwnerCredentialCodecStatus encode_owner_credential(
    const OwnerCredentialMaterial& material, OwnerCredentialBytes& output) noexcept;
[[nodiscard]] OwnerCredentialCodecStatus decode_owner_credential(
    std::span<const std::uint8_t> bytes, OwnerCredentialMaterial& output) noexcept;

}  // namespace enenra::auth::detail
