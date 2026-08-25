#include "platform/owner_password_crypto.h"

#include <cstddef>

extern "C" {
#include "mbedtls/constant_time.h"
#include "mbedtls/platform_util.h"
#include "psa/crypto.h"
}

namespace enenra::station {
namespace {

[[nodiscard]] constexpr std::uint32_t detail(const psa_status_t status) noexcept {
  return status == PSA_SUCCESS ? 0U : static_cast<std::uint32_t>(status);
}

[[nodiscard]] auth::OwnerPasswordCryptoResult result(const psa_status_t status) noexcept {
  if (status == PSA_SUCCESS) {
    return {.status = auth::OwnerPasswordCryptoStatus::ok};
  }
  return {.status = status == PSA_ERROR_INSUFFICIENT_ENTROPY
                        ? auth::OwnerPasswordCryptoStatus::entropy_unavailable
                        : auth::OwnerPasswordCryptoStatus::backend_error,
          .detail = detail(status)};
}

}  // namespace

bool PsaOwnerPasswordCrypto::initialize() noexcept {
  const psa_status_t status = psa_crypto_init();
  initialization_detail_ = detail(status);
  initialized_ = status == PSA_SUCCESS;
  return initialized_;
}

auth::OwnerPasswordCryptoResult PsaOwnerPasswordCrypto::random_salt(
    auth::OwnerSalt& output) noexcept {
  if (!initialized_) {
    return {.status = auth::OwnerPasswordCryptoStatus::backend_error,
            .detail = initialization_detail_};
  }
  return result(psa_generate_random(output.data(), output.size()));
}

auth::OwnerPasswordCryptoResult PsaOwnerPasswordCrypto::derive(
    const std::span<const std::uint8_t> password, const auth::OwnerSalt& salt,
    const std::uint32_t iterations, auth::OwnerVerifier& output) noexcept {
  if (!initialized_) {
    return {.status = auth::OwnerPasswordCryptoStatus::backend_error,
            .detail = initialization_detail_};
  }

  psa_key_derivation_operation_t operation = PSA_KEY_DERIVATION_OPERATION_INIT;
  psa_status_t status = psa_key_derivation_setup(&operation, PSA_ALG_PBKDF2_HMAC(PSA_ALG_SHA_256));
  if (status == PSA_SUCCESS) {
    status =
        psa_key_derivation_input_integer(&operation, PSA_KEY_DERIVATION_INPUT_COST, iterations);
  }
  if (status == PSA_SUCCESS) {
    status = psa_key_derivation_input_bytes(&operation, PSA_KEY_DERIVATION_INPUT_SALT, salt.data(),
                                            salt.size());
  }
  if (status == PSA_SUCCESS) {
    static constexpr std::uint8_t kEmptyPassword{};
    const std::uint8_t* const password_data = password.empty() ? &kEmptyPassword : password.data();
    status = psa_key_derivation_input_bytes(&operation, PSA_KEY_DERIVATION_INPUT_PASSWORD,
                                            password_data, password.size());
  }
  if (status == PSA_SUCCESS) {
    status = psa_key_derivation_output_bytes(&operation, output.data(), output.size());
  }
  const psa_status_t abort_status = psa_key_derivation_abort(&operation);
  if (status == PSA_SUCCESS) {
    status = abort_status;
  }
  return result(status);
}

bool PsaOwnerPasswordCrypto::constant_time_equal(const auth::OwnerVerifier& left,
                                                 const auth::OwnerVerifier& right) noexcept {
  return mbedtls_ct_memcmp(left.data(), right.data(), left.size()) == 0;
}

void PsaOwnerPasswordCrypto::secure_zero(const std::span<std::uint8_t> bytes) noexcept {
  if (!bytes.empty()) {
    mbedtls_platform_zeroize(bytes.data(), bytes.size());
  }
}

}  // namespace enenra::station
