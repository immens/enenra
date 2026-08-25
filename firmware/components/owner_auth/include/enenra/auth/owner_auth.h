#pragma once

/// @file
/// @brief Fixed-capacity owner-credential lifecycle and volatile authorization throttle.

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

#include "enenra/core/metric.h"
#include "enenra/core/system_health.h"

namespace enenra::auth {

inline constexpr std::size_t kMinimumOwnerPasswordBytes = 8U;
inline constexpr std::size_t kMaximumOwnerPasswordBytes = 64U;
inline constexpr std::size_t kOwnerSaltBytes = 16U;
inline constexpr std::size_t kOwnerVerifierBytes = 32U;
inline constexpr std::size_t kOwnerCredentialRecordBytes = 64U;
inline constexpr std::uint32_t kOwnerPbkdf2Iterations = 3'200U;

using OwnerSalt = std::array<std::uint8_t, kOwnerSaltBytes>;
using OwnerVerifier = std::array<std::uint8_t, kOwnerVerifierBytes>;

enum class OwnerCredentialStorageStatus : std::uint8_t {
  ok,
  not_found,
  capacity_exceeded,
  io_error,
};

struct OwnerCredentialStorageReadResult {
  OwnerCredentialStorageStatus status{OwnerCredentialStorageStatus::io_error};
  std::size_t size{};
  std::uint32_t detail{};
};

struct OwnerCredentialStorageResult {
  OwnerCredentialStorageStatus status{OwnerCredentialStorageStatus::io_error};
  std::uint32_t detail{};
};

class IOwnerCredentialStorage {
 public:
  virtual ~IOwnerCredentialStorage() = default;
  [[nodiscard]] virtual OwnerCredentialStorageReadResult read(
      std::span<std::uint8_t> output) noexcept = 0;
  [[nodiscard]] virtual OwnerCredentialStorageResult write(
      std::span<const std::uint8_t> bytes) noexcept = 0;
  [[nodiscard]] virtual OwnerCredentialStorageResult erase() noexcept = 0;
};

enum class OwnerPasswordCryptoStatus : std::uint8_t {
  ok,
  entropy_unavailable,
  backend_error,
};

struct OwnerPasswordCryptoResult {
  OwnerPasswordCryptoStatus status{OwnerPasswordCryptoStatus::backend_error};
  std::uint32_t detail{};
};

class IOwnerPasswordCrypto {
 public:
  virtual ~IOwnerPasswordCrypto() = default;
  [[nodiscard]] virtual OwnerPasswordCryptoResult random_salt(OwnerSalt& output) noexcept = 0;
  [[nodiscard]] virtual OwnerPasswordCryptoResult derive(std::span<const std::uint8_t> password,
                                                         const OwnerSalt& salt,
                                                         std::uint32_t iterations,
                                                         OwnerVerifier& output) noexcept = 0;
  [[nodiscard]] virtual bool constant_time_equal(const OwnerVerifier& left,
                                                 const OwnerVerifier& right) noexcept = 0;
  virtual void secure_zero(std::span<std::uint8_t> bytes) noexcept = 0;
};

enum class OwnerCredentialState : std::uint8_t {
  not_initialized,
  unset,
  configured,
  failed_closed,
};

enum class OwnerCredentialLoadStatus : std::uint8_t {
  not_loaded,
  absent,
  valid,
  corrupt,
  incompatible,
  storage_error,
};

enum class OwnerCredentialOperationStatus : std::uint8_t {
  ok,
  authorized,
  not_initialized,
  already_configured,
  not_configured,
  invalid_new_password,
  authentication_failed,
  throttled,
  busy,
  failed_closed,
  storage_error,
  crypto_error,
};

struct OwnerCredentialOperationResult {
  OwnerCredentialOperationStatus status{OwnerCredentialOperationStatus::not_initialized};
  std::uint32_t retry_after_seconds{};
  std::uint32_t detail{};
};

struct OwnerCredentialSnapshot {
  OwnerCredentialState state{OwnerCredentialState::not_initialized};
  OwnerCredentialLoadStatus load{OwnerCredentialLoadStatus::not_loaded};
  std::uint32_t storage_detail{};
  std::uint32_t crypto_detail{};
  std::uint32_t retry_after_seconds{};
  std::uint8_t consecutive_failures{};
  bool verification_in_flight{};
};

struct OwnerPasswordReplacement {
  std::span<const std::uint8_t> current_password;
  std::span<const std::uint8_t> new_password;
};

/// Owns one verifier record and one global volatile failed-verification throttle.
///
/// Password bytes are borrowed only for the duration of the synchronous operation. The class stores
/// no plaintext password, creates no task, and performs no dynamic allocation. Callers shall invoke
/// random-salt operations only after platform cryptographic entropy is available.
class OwnerCredentialService final {
 public:
  OwnerCredentialService(IOwnerCredentialStorage& storage, IOwnerPasswordCrypto& crypto) noexcept;
  ~OwnerCredentialService();

  [[nodiscard]] OwnerCredentialOperationResult initialize() noexcept;
  [[nodiscard]] OwnerCredentialOperationResult create(
      std::span<const std::uint8_t> new_password) noexcept;
  [[nodiscard]] OwnerCredentialOperationResult authorize(std::span<const std::uint8_t> password,
                                                         core::MonotonicTimeMs now_ms) noexcept;
  [[nodiscard]] OwnerCredentialOperationResult replace(OwnerPasswordReplacement passwords,
                                                       core::MonotonicTimeMs now_ms) noexcept;
  [[nodiscard]] OwnerCredentialOperationResult remove(
      std::span<const std::uint8_t> current_password, core::MonotonicTimeMs now_ms) noexcept;
  [[nodiscard]] OwnerCredentialOperationResult erase_for_local_recovery() noexcept;

  /// Reliably clears caller-owned plaintext after one synchronous authorization transaction.
  ///
  /// This keeps target-specific zeroization behind the same crypto boundary as verifier material;
  /// the service never retains the supplied storage.
  void scrub_plaintext(std::span<std::uint8_t> bytes) noexcept;

  [[nodiscard]] OwnerCredentialSnapshot snapshot(core::MonotonicTimeMs now_ms) const noexcept;

  OwnerCredentialService(const OwnerCredentialService&) noexcept = delete;
  OwnerCredentialService& operator=(const OwnerCredentialService&) noexcept = delete;

 private:
  [[nodiscard]] OwnerCredentialOperationResult persist(
      std::span<const std::uint8_t> new_password) noexcept;
  void clear_record() noexcept;
  void reset_throttle() noexcept;
  void expire_quiet_throttle(core::MonotonicTimeMs now_ms) noexcept;
  [[nodiscard]] std::uint32_t retry_after_seconds(core::MonotonicTimeMs now_ms) const noexcept;
  [[nodiscard]] OwnerCredentialOperationResult record_failed_attempt(
      core::MonotonicTimeMs now_ms) noexcept;

  IOwnerCredentialStorage* storage_{};
  IOwnerPasswordCrypto* crypto_{};
  OwnerSalt salt_{};
  OwnerVerifier verifier_{};
  OwnerCredentialState state_{OwnerCredentialState::not_initialized};
  OwnerCredentialLoadStatus load_{OwnerCredentialLoadStatus::not_loaded};
  core::MonotonicTimeMs last_failure_ms_{};
  core::MonotonicTimeMs lockout_until_ms_{};
  std::uint32_t storage_detail_{};
  std::uint32_t crypto_detail_{};
  std::atomic_flag verification_in_flight_ = ATOMIC_FLAG_INIT;
  std::uint8_t consecutive_failures_{};
};

[[nodiscard]] std::string_view to_string(OwnerCredentialState state) noexcept;
[[nodiscard]] std::string_view to_string(OwnerCredentialLoadStatus status) noexcept;
[[nodiscard]] std::string_view to_string(OwnerCredentialOperationStatus status) noexcept;

/// Projects secret-free credential state into the shared system-health contract.
[[nodiscard]] core::AuthenticationHealth owner_credential_health(
    const OwnerCredentialSnapshot& snapshot) noexcept;

}  // namespace enenra::auth
