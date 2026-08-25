#pragma once

/// @file
/// @brief PSA/Mbed TLS owner-password cryptography adapter for ESP-IDF.

#include <cstdint>
#include <span>

#include "enenra/auth/owner_auth.h"

namespace enenra::station {

class PsaOwnerPasswordCrypto final : public auth::IOwnerPasswordCrypto {
 public:
  [[nodiscard]] bool initialize() noexcept;
  [[nodiscard]] std::uint32_t initialization_detail() const noexcept {
    return initialization_detail_;
  }

  [[nodiscard]] auth::OwnerPasswordCryptoResult random_salt(
      auth::OwnerSalt& output) noexcept override;
  [[nodiscard]] auth::OwnerPasswordCryptoResult derive(
      std::span<const std::uint8_t> password, const auth::OwnerSalt& salt, std::uint32_t iterations,
      auth::OwnerVerifier& output) noexcept override;
  [[nodiscard]] bool constant_time_equal(const auth::OwnerVerifier& left,
                                         const auth::OwnerVerifier& right) noexcept override;
  void secure_zero(std::span<std::uint8_t> bytes) noexcept override;

 private:
  std::uint32_t initialization_detail_{};
  bool initialized_{};
};

}  // namespace enenra::station
