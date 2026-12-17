#include "enenra/auth/owner_auth.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

#include "enenra/core/crc32.h"
#include "owner_credential_codec.h"

namespace {

namespace auth = enenra::auth;
namespace core = enenra::core;

[[nodiscard]] std::span<const std::uint8_t> bytes(const std::string_view text) noexcept {
  return {reinterpret_cast<const std::uint8_t*>(text.data()), text.size()};
}

class FakeStorage final : public auth::IOwnerCredentialStorage {
 public:
  [[nodiscard]] auth::OwnerCredentialStorageReadResult read(
      const std::span<std::uint8_t> output) noexcept override {
    if (read_status != auth::OwnerCredentialStorageStatus::ok) {
      return {.status = read_status, .size = reported_size, .detail = detail};
    }
    if (!present) {
      return {.status = auth::OwnerCredentialStorageStatus::not_found};
    }
    if (reported_size > output.size()) {
      return {.status = auth::OwnerCredentialStorageStatus::capacity_exceeded,
              .size = reported_size,
              .detail = detail};
    }
    std::copy_n(record.begin(), reported_size, output.begin());
    return {
        .status = auth::OwnerCredentialStorageStatus::ok, .size = reported_size, .detail = detail};
  }

  [[nodiscard]] auth::OwnerCredentialStorageResult write(
      const std::span<const std::uint8_t> value) noexcept override {
    ++write_count;
    if (write_status != auth::OwnerCredentialStorageStatus::ok &&
        write_status != auth::OwnerCredentialStorageStatus::write_uncertain) {
      return {.status = write_status, .detail = detail};
    }
    if (value.size() != record.size()) {
      return {.status = auth::OwnerCredentialStorageStatus::capacity_exceeded};
    }
    std::copy(value.begin(), value.end(), record.begin());
    reported_size = value.size();
    present = true;
    return {.status = write_status, .detail = detail};
  }

  [[nodiscard]] auth::OwnerCredentialStorageResult erase() noexcept override {
    ++erase_count;
    if (erase_status != auth::OwnerCredentialStorageStatus::ok) {
      return {.status = erase_status, .detail = detail};
    }
    record.fill(0U);
    present = false;
    reported_size = record.size();
    return {.status = auth::OwnerCredentialStorageStatus::ok};
  }

  std::array<std::uint8_t, auth::kOwnerCredentialRecordBytes> record{};
  auth::OwnerCredentialStorageStatus read_status{auth::OwnerCredentialStorageStatus::ok};
  auth::OwnerCredentialStorageStatus write_status{auth::OwnerCredentialStorageStatus::ok};
  auth::OwnerCredentialStorageStatus erase_status{auth::OwnerCredentialStorageStatus::ok};
  std::size_t reported_size{record.size()};
  std::uint32_t detail{};
  std::size_t write_count{};
  std::size_t erase_count{};
  bool present{};
};

class FakeCrypto final : public auth::IOwnerPasswordCrypto {
 public:
  [[nodiscard]] auth::OwnerPasswordCryptoResult random_salt(
      auth::OwnerSalt& output) noexcept override {
    if (random_status != auth::OwnerPasswordCryptoStatus::ok) {
      return {.status = random_status, .detail = detail};
    }
    for (std::size_t index = 0U; index < output.size(); ++index) {
      output[index] = static_cast<std::uint8_t>(index + 1U + salt_generation);
    }
    ++salt_generation;
    return {.status = auth::OwnerPasswordCryptoStatus::ok};
  }

  [[nodiscard]] auth::OwnerPasswordCryptoResult derive(
      const std::span<const std::uint8_t> password, const auth::OwnerSalt& salt,
      const std::uint32_t iterations, auth::OwnerVerifier& output) noexcept override {
    ++derive_count;
    if (reentrant_service != nullptr && trigger_reentrant_authorization) {
      trigger_reentrant_authorization = false;
      reentrant_result = reentrant_service->authorize({}, reentrant_time_ms);
    }
    if (derive_status != auth::OwnerPasswordCryptoStatus::ok) {
      return {.status = derive_status, .detail = detail};
    }
    for (std::size_t index = 0U; index < output.size(); ++index) {
      const std::uint8_t password_byte = password.empty() ? 0U : password[index % password.size()];
      output[index] = static_cast<std::uint8_t>(salt[index % salt.size()] ^ password_byte ^
                                                static_cast<std::uint8_t>(iterations));
    }
    return {.status = auth::OwnerPasswordCryptoStatus::ok};
  }

  [[nodiscard]] bool constant_time_equal(const auth::OwnerVerifier& left,
                                         const auth::OwnerVerifier& right) noexcept override {
    std::uint8_t difference{};
    for (std::size_t index = 0U; index < left.size(); ++index) {
      difference |= left[index] ^ right[index];
    }
    return difference == 0U;
  }

  void secure_zero(const std::span<std::uint8_t> value) noexcept override {
    ++zero_count;
    std::fill(value.begin(), value.end(), 0U);
  }

  auth::OwnerCredentialService* reentrant_service{};
  auth::OwnerCredentialOperationResult reentrant_result{};
  auth::OwnerPasswordCryptoStatus random_status{auth::OwnerPasswordCryptoStatus::ok};
  auth::OwnerPasswordCryptoStatus derive_status{auth::OwnerPasswordCryptoStatus::ok};
  std::uint64_t reentrant_time_ms{};
  std::uint32_t detail{};
  std::size_t salt_generation{};
  std::size_t derive_count{};
  std::size_t zero_count{};
  bool trigger_reentrant_authorization{};
};

void make_incompatible(FakeStorage& storage) noexcept {
  storage.record[4] = 2U;
  const std::uint32_t crc = core::crc32_ieee(
      {storage.record.data(), auth::kOwnerCredentialRecordBytes - sizeof(std::uint32_t)});
  const std::size_t offset = auth::kOwnerCredentialRecordBytes - sizeof(crc);
  for (std::size_t index = 0U; index < sizeof(crc); ++index) {
    storage.record[offset + index] = static_cast<std::uint8_t>(crc >> (8U * index));
  }
}

}  // namespace

TEST_CASE("owner credential codec has one exact versioned 64-byte representation") {
  auth::detail::OwnerCredentialMaterial material{};
  for (std::size_t index = 0U; index < material.salt.size(); ++index) {
    material.salt[index] = static_cast<std::uint8_t>(index + 1U);
  }
  material.verifier.fill(0xA5U);
  auth::detail::OwnerCredentialBytes encoded{};
  CHECK_EQ(auth::detail::encode_owner_credential(material, encoded),
           auth::detail::OwnerCredentialCodecStatus::ok);
  CHECK_EQ(encoded.size(), 64U);
  CHECK_EQ(std::string_view{reinterpret_cast<const char*>(encoded.data()), 4U}, "ENAU");
  CHECK_EQ(encoded[4], 1U);
  CHECK_EQ(encoded[6], 1U);
  CHECK_EQ(encoded[8], 0x80U);
  CHECK_EQ(encoded[9], 0x0CU);
  CHECK_EQ(encoded[60], 0xCAU);
  CHECK_EQ(encoded[61], 0x21U);
  CHECK_EQ(encoded[62], 0x06U);
  CHECK_EQ(encoded[63], 0x3EU);

  auth::detail::OwnerCredentialMaterial decoded{};
  CHECK_EQ(auth::detail::decode_owner_credential(encoded, decoded),
           auth::detail::OwnerCredentialCodecStatus::ok);
  CHECK_EQ(decoded.salt, material.salt);
  CHECK_EQ(decoded.verifier, material.verifier);

  encoded[20] ^= 0x01U;
  CHECK_EQ(auth::detail::decode_owner_credential(encoded, decoded),
           auth::detail::OwnerCredentialCodecStatus::corrupt);
}

TEST_CASE("initial creation validates exact UTF-8 bytes and persists no plaintext") {
  FakeStorage storage;
  FakeCrypto crypto;
  auth::OwnerCredentialService service{storage, crypto};
  CHECK_EQ(service.initialize().status, auth::OwnerCredentialOperationStatus::ok);
  CHECK_EQ(service.snapshot(0U).state, auth::OwnerCredentialState::unset);
  CHECK_EQ(service.create(bytes("short7")).status,
           auth::OwnerCredentialOperationStatus::invalid_new_password);
  const std::array<std::uint8_t, 8> invalid_utf8{'p', 'a', 's', 's', 'w', 'o', 'r', 0xFFU};
  CHECK_EQ(service.create(invalid_utf8).status,
           auth::OwnerCredentialOperationStatus::invalid_new_password);

  const std::array<std::uint8_t, 8> password_with_nul{'a', 'b', 0U, 'd', 'e', 'f', 'g', 'h'};
  CHECK_EQ(service.create(password_with_nul).status, auth::OwnerCredentialOperationStatus::ok);
  CHECK(storage.present);
  CHECK_EQ(storage.write_count, 1U);
  CHECK(std::search(storage.record.begin(), storage.record.end(), password_with_nul.begin(),
                    password_with_nul.end()) == storage.record.end());
  CHECK_EQ(service.authorize(password_with_nul, 10U).status,
           auth::OwnerCredentialOperationStatus::authorized);
  CHECK_GT(crypto.zero_count, 0U);

  FakeStorage maximum_storage;
  FakeCrypto maximum_crypto;
  auth::OwnerCredentialService maximum_service{maximum_storage, maximum_crypto};
  CHECK_EQ(maximum_service.initialize().status, auth::OwnerCredentialOperationStatus::ok);
  std::array<std::uint8_t, auth::kMaximumOwnerPasswordBytes> maximum_password{};
  maximum_password.fill('x');
  CHECK_EQ(maximum_service.create(maximum_password).status,
           auth::OwnerCredentialOperationStatus::ok);

  FakeStorage excessive_storage;
  FakeCrypto excessive_crypto;
  auth::OwnerCredentialService excessive_service{excessive_storage, excessive_crypto};
  CHECK_EQ(excessive_service.initialize().status, auth::OwnerCredentialOperationStatus::ok);
  std::array<std::uint8_t, auth::kMaximumOwnerPasswordBytes + 1U> excessive_password{};
  excessive_password.fill('x');
  CHECK_EQ(excessive_service.create(excessive_password).status,
           auth::OwnerCredentialOperationStatus::invalid_new_password);
}

TEST_CASE("local recovery opens authority only after a successful verifier erase") {
  FakeStorage storage;
  FakeCrypto crypto;
  auth::OwnerCredentialService service{storage, crypto};
  CHECK_EQ(service.erase_for_local_recovery().status,
           auth::OwnerCredentialOperationStatus::not_initialized);
  CHECK_EQ(service.initialize().status, auth::OwnerCredentialOperationStatus::ok);
  CHECK_EQ(service.create(bytes("abcdefgh")).status, auth::OwnerCredentialOperationStatus::ok);
  storage.erase_status = auth::OwnerCredentialStorageStatus::io_error;
  CHECK_EQ(service.erase_for_local_recovery().status,
           auth::OwnerCredentialOperationStatus::storage_error);
  CHECK(storage.present);
  CHECK_EQ(service.authorize({}, 1U).status,
           auth::OwnerCredentialOperationStatus::authentication_failed);
  storage.erase_status = auth::OwnerCredentialStorageStatus::write_uncertain;
  CHECK_EQ(service.erase_for_local_recovery().status,
           auth::OwnerCredentialOperationStatus::storage_error);
  CHECK_EQ(service.authorize(bytes("abcdefgh"), 2U).status,
           auth::OwnerCredentialOperationStatus::failed_closed);
  storage.erase_status = auth::OwnerCredentialStorageStatus::ok;
  CHECK_EQ(service.erase_for_local_recovery().status, auth::OwnerCredentialOperationStatus::ok);
  CHECK_FALSE(storage.present);
  const auto snapshot = service.snapshot(2U);
  CHECK_EQ(snapshot.consecutive_failures, 0U);
  CHECK_EQ(auth::owner_credential_health(snapshot).authority,
           core::AuthenticationAuthorityState::open);
  CHECK_EQ(service.authorize({}, 2U).status, auth::OwnerCredentialOperationStatus::authorized);
  CHECK_EQ(service.erase_for_local_recovery().status, auth::OwnerCredentialOperationStatus::ok);
  CHECK_EQ(storage.erase_count, 3U);
}

TEST_CASE("persisted verifier reloads and malformed state fails closed") {
  FakeStorage storage;
  FakeCrypto crypto;
  {
    auth::OwnerCredentialService writer{storage, crypto};
    CHECK_EQ(writer.initialize().status, auth::OwnerCredentialOperationStatus::ok);
    CHECK_EQ(writer.create(bytes("correct horse")).status,
             auth::OwnerCredentialOperationStatus::ok);
  }
  auth::OwnerCredentialService reader{storage, crypto};
  CHECK_EQ(reader.initialize().status, auth::OwnerCredentialOperationStatus::ok);
  CHECK_EQ(reader.snapshot(0U).load, auth::OwnerCredentialLoadStatus::valid);
  CHECK_EQ(reader.authorize(bytes("correct horse"), 1U).status,
           auth::OwnerCredentialOperationStatus::authorized);
  CHECK_EQ(reader.authorize({}, 2U).status,
           auth::OwnerCredentialOperationStatus::authentication_failed);
  CHECK_EQ(reader.authorize(bytes("wrong"), 3U).status,
           auth::OwnerCredentialOperationStatus::authentication_failed);

  storage.record[30] ^= 0x80U;
  auth::OwnerCredentialService corrupt{storage, crypto};
  CHECK_EQ(corrupt.initialize().status, auth::OwnerCredentialOperationStatus::failed_closed);
  CHECK_EQ(corrupt.snapshot(0U).load, auth::OwnerCredentialLoadStatus::corrupt);
  CHECK_EQ(corrupt.authorize(bytes("correct horse"), 2U).status,
           auth::OwnerCredentialOperationStatus::failed_closed);
  CHECK_EQ(corrupt.erase_for_local_recovery().status, auth::OwnerCredentialOperationStatus::ok);
  CHECK_EQ(corrupt.snapshot(0U).state, auth::OwnerCredentialState::unset);
}

TEST_CASE("compatible integrity with unsupported format is distinguished from corruption") {
  FakeStorage storage;
  FakeCrypto crypto;
  auth::OwnerCredentialService writer{storage, crypto};
  CHECK_EQ(writer.initialize().status, auth::OwnerCredentialOperationStatus::ok);
  CHECK_EQ(writer.create(bytes("abcdefgh")).status, auth::OwnerCredentialOperationStatus::ok);
  make_incompatible(storage);

  auth::OwnerCredentialService reader{storage, crypto};
  CHECK_EQ(reader.initialize().status, auth::OwnerCredentialOperationStatus::failed_closed);
  CHECK_EQ(reader.snapshot(0U).state, auth::OwnerCredentialState::failed_closed);
  CHECK_EQ(reader.snapshot(0U).load, auth::OwnerCredentialLoadStatus::incompatible);
}

TEST_CASE("replacement preserves the previous authority on storage failure") {
  FakeStorage storage;
  FakeCrypto crypto;
  auth::OwnerCredentialService service{storage, crypto};
  CHECK_EQ(service.initialize().status, auth::OwnerCredentialOperationStatus::ok);
  CHECK_EQ(service.create(bytes("password-one")).status, auth::OwnerCredentialOperationStatus::ok);

  storage.write_status = auth::OwnerCredentialStorageStatus::io_error;
  storage.detail = 0x108U;
  CHECK_EQ(service
               .replace({.current_password = bytes("password-one"),
                         .new_password = bytes("password-two")},
                        1U)
               .status,
           auth::OwnerCredentialOperationStatus::storage_error);
  storage.write_status = auth::OwnerCredentialStorageStatus::ok;
  CHECK_EQ(service.authorize(bytes("password-one"), 2U).status,
           auth::OwnerCredentialOperationStatus::authorized);
}

TEST_CASE("uncertain replacement denies both passwords until storage is reloaded") {
  FakeStorage storage;
  FakeCrypto crypto;
  auth::OwnerCredentialService service{storage, crypto};
  CHECK_EQ(service.initialize().status, auth::OwnerCredentialOperationStatus::ok);
  CHECK_EQ(service.create(bytes("password-one")).status, auth::OwnerCredentialOperationStatus::ok);

  storage.write_status = auth::OwnerCredentialStorageStatus::write_uncertain;
  CHECK_EQ(service
               .replace({.current_password = bytes("password-one"),
                         .new_password = bytes("password-two")},
                        1U)
               .status,
           auth::OwnerCredentialOperationStatus::storage_error);
  CHECK_EQ(service.authorize(bytes("password-one"), 2U).status,
           auth::OwnerCredentialOperationStatus::failed_closed);
  CHECK_EQ(service.authorize(bytes("password-two"), 3U).status,
           auth::OwnerCredentialOperationStatus::failed_closed);

  auth::OwnerCredentialService reloaded{storage, crypto};
  CHECK_EQ(reloaded.initialize().status, auth::OwnerCredentialOperationStatus::ok);
  CHECK_EQ(reloaded.authorize(bytes("password-two"), 4U).status,
           auth::OwnerCredentialOperationStatus::authorized);
}

TEST_CASE("volatile global throttle follows the accepted delays and quiet reset") {
  FakeStorage storage;
  FakeCrypto crypto;
  auth::OwnerCredentialService service{storage, crypto};
  CHECK_EQ(service.initialize().status, auth::OwnerCredentialOperationStatus::ok);
  CHECK_EQ(service.create(bytes("abcdefgh")).status, auth::OwnerCredentialOperationStatus::ok);

  std::uint64_t now_ms = 100U;
  constexpr std::array<std::uint32_t, 8> delays{0U, 0U, 1U, 2U, 4U, 8U, 16U, 30U};
  for (const std::uint32_t expected_delay : delays) {
    const auth::OwnerCredentialOperationResult failed = service.authorize(bytes("wrong"), now_ms);
    CHECK_EQ(failed.status, auth::OwnerCredentialOperationStatus::authentication_failed);
    CHECK_EQ(failed.retry_after_seconds, expected_delay);
    if (expected_delay != 0U) {
      CHECK_EQ(service.authorize(bytes("abcdefgh"), now_ms).status,
               auth::OwnerCredentialOperationStatus::throttled);
      now_ms += expected_delay * 1'000U;
    } else {
      ++now_ms;
    }
  }
  CHECK_EQ(service.snapshot(now_ms).consecutive_failures, 8U);
  now_ms += 5U * 60U * 1'000U;
  CHECK_EQ(service.snapshot(now_ms).consecutive_failures, 0U);
  CHECK_EQ(service.authorize(bytes("wrong"), now_ms).retry_after_seconds, 0U);
  CHECK_EQ(service.snapshot(now_ms).consecutive_failures, 1U);
  CHECK_EQ(service.authorize(bytes("abcdefgh"), now_ms + 1U).status,
           auth::OwnerCredentialOperationStatus::authorized);
  CHECK_EQ(service.snapshot(now_ms + 1U).consecutive_failures, 0U);
}

TEST_CASE("a reentrant verification is rejected before a second KDF") {
  FakeStorage storage;
  FakeCrypto crypto;
  auth::OwnerCredentialService service{storage, crypto};
  CHECK_EQ(service.initialize().status, auth::OwnerCredentialOperationStatus::ok);
  CHECK_EQ(service.create(bytes("abcdefgh")).status, auth::OwnerCredentialOperationStatus::ok);
  const std::size_t before = crypto.derive_count;
  crypto.reentrant_service = &service;
  crypto.reentrant_time_ms = 100U;
  crypto.trigger_reentrant_authorization = true;
  CHECK_EQ(service.authorize(bytes("abcdefgh"), 100U).status,
           auth::OwnerCredentialOperationStatus::authorized);
  CHECK_EQ(crypto.reentrant_result.status, auth::OwnerCredentialOperationStatus::busy);
  CHECK_EQ(crypto.reentrant_result.retry_after_seconds, 1U);
  CHECK_EQ(crypto.derive_count, before + 1U);
}

TEST_CASE("backend and storage errors stay explicit without reopening authority") {
  FakeStorage storage;
  FakeCrypto crypto;
  storage.read_status = auth::OwnerCredentialStorageStatus::io_error;
  storage.detail = 0x42U;
  auth::OwnerCredentialService unreadable{storage, crypto};
  CHECK_EQ(unreadable.initialize().status, auth::OwnerCredentialOperationStatus::storage_error);
  CHECK_EQ(unreadable.snapshot(0U).state, auth::OwnerCredentialState::failed_closed);
  CHECK_EQ(unreadable.snapshot(0U).storage_detail, 0x42U);

  FakeStorage empty;
  auth::OwnerCredentialService unavailable_crypto{empty, crypto};
  CHECK_EQ(unavailable_crypto.initialize().status, auth::OwnerCredentialOperationStatus::ok);
  crypto.random_status = auth::OwnerPasswordCryptoStatus::entropy_unavailable;
  crypto.detail = 0x99U;
  CHECK_EQ(unavailable_crypto.create(bytes("abcdefgh")).status,
           auth::OwnerCredentialOperationStatus::crypto_error);
  CHECK_EQ(unavailable_crypto.snapshot(0U).state, auth::OwnerCredentialState::unset);
  CHECK_EQ(unavailable_crypto.snapshot(0U).crypto_detail, 0x99U);
}
