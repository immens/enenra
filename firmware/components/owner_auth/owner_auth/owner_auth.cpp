#include "enenra/auth/owner_auth.h"

#include <algorithm>
#include <limits>

#include "enenra/core/utf8.h"
#include "owner_credential_codec.h"

namespace enenra::auth {
namespace {

constexpr core::MonotonicTimeMs kQuietResetMs = 5ULL * 60U * 1'000U;

class SensitiveRecordScratch final {
 public:
  explicit SensitiveRecordScratch(IOwnerPasswordCrypto& crypto) noexcept : crypto_(&crypto) {}
  ~SensitiveRecordScratch() {
    crypto_->secure_zero(material.salt);
    crypto_->secure_zero(material.verifier);
    crypto_->secure_zero(bytes);
  }

  SensitiveRecordScratch(const SensitiveRecordScratch&) noexcept = delete;
  SensitiveRecordScratch& operator=(const SensitiveRecordScratch&) noexcept = delete;

  detail::OwnerCredentialMaterial material{};
  detail::OwnerCredentialBytes bytes{};

 private:
  IOwnerPasswordCrypto* crypto_{};
};

[[nodiscard]] bool valid_new_password(const std::span<const std::uint8_t> password) noexcept {
  return password.size() >= kMinimumOwnerPasswordBytes &&
         password.size() <= kMaximumOwnerPasswordBytes && core::is_valid_utf8(password);
}

[[nodiscard]] constexpr std::uint32_t lockout_seconds_for_failures(
    const std::uint8_t failures) noexcept {
  if (failures <= 2U) {
    return 0U;
  }
  if (failures <= 7U) {
    return 1U << (failures - 3U);
  }
  return 30U;
}

}  // namespace

OwnerCredentialService::OwnerCredentialService(IOwnerCredentialStorage& storage,
                                               IOwnerPasswordCrypto& crypto) noexcept
    : storage_(&storage), crypto_(&crypto) {}

OwnerCredentialService::~OwnerCredentialService() { clear_record(); }

OwnerCredentialOperationResult OwnerCredentialService::initialize() noexcept {
  clear_record();
  reset_throttle();
  state_ = OwnerCredentialState::not_initialized;
  load_ = OwnerCredentialLoadStatus::not_loaded;
  storage_detail_ = 0U;
  crypto_detail_ = 0U;

  SensitiveRecordScratch scratch{*crypto_};
  const OwnerCredentialStorageReadResult read = storage_->read(scratch.bytes);
  storage_detail_ = read.detail;
  if (read.status == OwnerCredentialStorageStatus::not_found) {
    state_ = OwnerCredentialState::unset;
    load_ = OwnerCredentialLoadStatus::absent;
    return {.status = OwnerCredentialOperationStatus::ok};
  }
  if (read.status != OwnerCredentialStorageStatus::ok) {
    state_ = OwnerCredentialState::failed_closed;
    load_ = read.status == OwnerCredentialStorageStatus::capacity_exceeded
                ? OwnerCredentialLoadStatus::corrupt
                : OwnerCredentialLoadStatus::storage_error;
    return {.status = read.status == OwnerCredentialStorageStatus::capacity_exceeded
                          ? OwnerCredentialOperationStatus::failed_closed
                          : OwnerCredentialOperationStatus::storage_error,
            .detail = read.detail};
  }

  const detail::OwnerCredentialCodecStatus decoded =
      detail::decode_owner_credential({scratch.bytes.data(), read.size}, scratch.material);
  if (decoded != detail::OwnerCredentialCodecStatus::ok) {
    state_ = OwnerCredentialState::failed_closed;
    load_ = decoded == detail::OwnerCredentialCodecStatus::incompatible
                ? OwnerCredentialLoadStatus::incompatible
                : OwnerCredentialLoadStatus::corrupt;
    return {.status = OwnerCredentialOperationStatus::failed_closed};
  }

  salt_ = scratch.material.salt;
  verifier_ = scratch.material.verifier;
  state_ = OwnerCredentialState::configured;
  load_ = OwnerCredentialLoadStatus::valid;
  return {.status = OwnerCredentialOperationStatus::ok};
}

OwnerCredentialOperationResult OwnerCredentialService::create(
    const std::span<const std::uint8_t> new_password) noexcept {
  if (state_ == OwnerCredentialState::not_initialized) {
    return {.status = OwnerCredentialOperationStatus::not_initialized};
  }
  if (state_ == OwnerCredentialState::failed_closed) {
    return {.status = OwnerCredentialOperationStatus::failed_closed};
  }
  if (state_ == OwnerCredentialState::configured) {
    return {.status = OwnerCredentialOperationStatus::already_configured};
  }
  if (!valid_new_password(new_password)) {
    return {.status = OwnerCredentialOperationStatus::invalid_new_password};
  }
  return persist(new_password);
}

OwnerCredentialOperationResult OwnerCredentialService::authorize(
    const std::span<const std::uint8_t> password, const core::MonotonicTimeMs now_ms) noexcept {
  if (state_ == OwnerCredentialState::not_initialized) {
    return {.status = OwnerCredentialOperationStatus::not_initialized};
  }
  if (state_ == OwnerCredentialState::failed_closed) {
    return {.status = OwnerCredentialOperationStatus::failed_closed};
  }
  if (state_ == OwnerCredentialState::unset) {
    reset_throttle();
    return {.status = OwnerCredentialOperationStatus::authorized};
  }

  expire_quiet_throttle(now_ms);
  const std::uint32_t retry_after = retry_after_seconds(now_ms);
  if (retry_after != 0U) {
    return {.status = OwnerCredentialOperationStatus::throttled,
            .retry_after_seconds = retry_after};
  }
  if (verification_in_flight_.test_and_set(std::memory_order_acquire)) {
    return {.status = OwnerCredentialOperationStatus::busy, .retry_after_seconds = 1U};
  }

  OwnerVerifier candidate{};
  OwnerPasswordCryptoResult derived{.status = OwnerPasswordCryptoStatus::ok};
  bool matches = false;
  if (password.size() <= kMaximumOwnerPasswordBytes) {
    derived = crypto_->derive(password, salt_, kOwnerPbkdf2Iterations, candidate);
    if (derived.status == OwnerPasswordCryptoStatus::ok) {
      matches = crypto_->constant_time_equal(candidate, verifier_);
    }
  }
  crypto_->secure_zero(candidate);
  verification_in_flight_.clear(std::memory_order_release);

  if (derived.status != OwnerPasswordCryptoStatus::ok) {
    crypto_detail_ = derived.detail;
    return {.status = OwnerCredentialOperationStatus::crypto_error, .detail = derived.detail};
  }
  if (!matches) {
    return record_failed_attempt(now_ms);
  }
  reset_throttle();
  crypto_detail_ = 0U;
  return {.status = OwnerCredentialOperationStatus::authorized};
}

OwnerCredentialOperationResult OwnerCredentialService::replace(
    const OwnerPasswordReplacement passwords, const core::MonotonicTimeMs now_ms) noexcept {
  if (state_ == OwnerCredentialState::unset) {
    return {.status = OwnerCredentialOperationStatus::not_configured};
  }
  const OwnerCredentialOperationResult authorization =
      authorize(passwords.current_password, now_ms);
  if (authorization.status != OwnerCredentialOperationStatus::authorized) {
    return authorization;
  }
  if (!valid_new_password(passwords.new_password)) {
    return {.status = OwnerCredentialOperationStatus::invalid_new_password};
  }
  return persist(passwords.new_password);
}

OwnerCredentialOperationResult OwnerCredentialService::remove(
    const std::span<const std::uint8_t> current_password,
    const core::MonotonicTimeMs now_ms) noexcept {
  if (state_ == OwnerCredentialState::unset) {
    return {.status = OwnerCredentialOperationStatus::not_configured};
  }
  const OwnerCredentialOperationResult authorization = authorize(current_password, now_ms);
  if (authorization.status != OwnerCredentialOperationStatus::authorized) {
    return authorization;
  }
  const OwnerCredentialStorageResult erased = storage_->erase();
  storage_detail_ = erased.detail;
  if (erased.status != OwnerCredentialStorageStatus::ok) {
    return {.status = OwnerCredentialOperationStatus::storage_error, .detail = erased.detail};
  }
  clear_record();
  state_ = OwnerCredentialState::unset;
  load_ = OwnerCredentialLoadStatus::absent;
  return {.status = OwnerCredentialOperationStatus::ok};
}

OwnerCredentialOperationResult OwnerCredentialService::erase_for_local_recovery() noexcept {
  if (state_ == OwnerCredentialState::not_initialized) {
    return {.status = OwnerCredentialOperationStatus::not_initialized};
  }
  if (state_ == OwnerCredentialState::unset) {
    return {.status = OwnerCredentialOperationStatus::ok};
  }
  const OwnerCredentialStorageResult erased = storage_->erase();
  storage_detail_ = erased.detail;
  if (erased.status != OwnerCredentialStorageStatus::ok) {
    return {.status = OwnerCredentialOperationStatus::storage_error, .detail = erased.detail};
  }
  clear_record();
  reset_throttle();
  state_ = OwnerCredentialState::unset;
  load_ = OwnerCredentialLoadStatus::absent;
  return {.status = OwnerCredentialOperationStatus::ok};
}

void OwnerCredentialService::scrub_plaintext(const std::span<std::uint8_t> bytes) noexcept {
  crypto_->secure_zero(bytes);
}

OwnerCredentialSnapshot OwnerCredentialService::snapshot(
    const core::MonotonicTimeMs now_ms) const noexcept {
  const bool quiet_reset = consecutive_failures_ != 0U &&
                           core::monotonic_elapsed(now_ms, last_failure_ms_) >= kQuietResetMs;
  return {
      .state = state_,
      .load = load_,
      .storage_detail = storage_detail_,
      .crypto_detail = crypto_detail_,
      .retry_after_seconds = quiet_reset ? 0U : retry_after_seconds(now_ms),
      .consecutive_failures = static_cast<std::uint8_t>(quiet_reset ? 0U : consecutive_failures_),
      .verification_in_flight = verification_in_flight_.test(std::memory_order_relaxed),
  };
}

OwnerCredentialOperationResult OwnerCredentialService::persist(
    const std::span<const std::uint8_t> new_password) noexcept {
  SensitiveRecordScratch scratch{*crypto_};
  const OwnerPasswordCryptoResult random = crypto_->random_salt(scratch.material.salt);
  if (random.status != OwnerPasswordCryptoStatus::ok) {
    crypto_detail_ = random.detail;
    return {.status = OwnerCredentialOperationStatus::crypto_error, .detail = random.detail};
  }
  const OwnerPasswordCryptoResult derived = crypto_->derive(
      new_password, scratch.material.salt, kOwnerPbkdf2Iterations, scratch.material.verifier);
  if (derived.status != OwnerPasswordCryptoStatus::ok) {
    crypto_detail_ = derived.detail;
    return {.status = OwnerCredentialOperationStatus::crypto_error, .detail = derived.detail};
  }
  static_cast<void>(detail::encode_owner_credential(scratch.material, scratch.bytes));
  const OwnerCredentialStorageResult written = storage_->write(scratch.bytes);
  storage_detail_ = written.detail;
  if (written.status != OwnerCredentialStorageStatus::ok) {
    return {.status = OwnerCredentialOperationStatus::storage_error, .detail = written.detail};
  }

  clear_record();
  salt_ = scratch.material.salt;
  verifier_ = scratch.material.verifier;
  state_ = OwnerCredentialState::configured;
  load_ = OwnerCredentialLoadStatus::valid;
  crypto_detail_ = 0U;
  reset_throttle();
  return {.status = OwnerCredentialOperationStatus::ok};
}

void OwnerCredentialService::clear_record() noexcept {
  if (crypto_ != nullptr) {
    crypto_->secure_zero(salt_);
    crypto_->secure_zero(verifier_);
  }
}

void OwnerCredentialService::reset_throttle() noexcept {
  consecutive_failures_ = 0U;
  last_failure_ms_ = 0U;
  lockout_until_ms_ = 0U;
}

void OwnerCredentialService::expire_quiet_throttle(const core::MonotonicTimeMs now_ms) noexcept {
  if (consecutive_failures_ != 0U &&
      core::monotonic_elapsed(now_ms, last_failure_ms_) >= kQuietResetMs) {
    reset_throttle();
  }
}

std::uint32_t OwnerCredentialService::retry_after_seconds(
    const core::MonotonicTimeMs now_ms) const noexcept {
  if (now_ms >= lockout_until_ms_) {
    return 0U;
  }
  const core::MonotonicTimeMs remaining_ms = lockout_until_ms_ - now_ms;
  const core::MonotonicTimeMs rounded_seconds = (remaining_ms + 999U) / 1'000U;
  return static_cast<std::uint32_t>(
      std::min<core::MonotonicTimeMs>(rounded_seconds, std::numeric_limits<std::uint32_t>::max()));
}

OwnerCredentialOperationResult OwnerCredentialService::record_failed_attempt(
    const core::MonotonicTimeMs now_ms) noexcept {
  if (consecutive_failures_ != std::numeric_limits<std::uint8_t>::max()) {
    ++consecutive_failures_;
  }
  last_failure_ms_ = now_ms;
  const std::uint32_t delay_seconds = lockout_seconds_for_failures(consecutive_failures_);
  const core::MonotonicTimeMs delay_ms = static_cast<core::MonotonicTimeMs>(delay_seconds) * 1'000U;
  lockout_until_ms_ = core::monotonic_deadline_after(now_ms, delay_ms);
  return {.status = OwnerCredentialOperationStatus::authentication_failed,
          .retry_after_seconds = delay_seconds};
}

std::string_view to_string(const OwnerCredentialState state) noexcept {
  switch (state) {
    case OwnerCredentialState::not_initialized:
      return "not_initialized";
    case OwnerCredentialState::unset:
      return "unset";
    case OwnerCredentialState::configured:
      return "configured";
    case OwnerCredentialState::failed_closed:
      return "failed_closed";
  }
  return "unknown";
}

std::string_view to_string(const OwnerCredentialLoadStatus status) noexcept {
  switch (status) {
    case OwnerCredentialLoadStatus::not_loaded:
      return "not_loaded";
    case OwnerCredentialLoadStatus::absent:
      return "absent";
    case OwnerCredentialLoadStatus::valid:
      return "valid";
    case OwnerCredentialLoadStatus::corrupt:
      return "corrupt";
    case OwnerCredentialLoadStatus::incompatible:
      return "incompatible";
    case OwnerCredentialLoadStatus::storage_error:
      return "storage_error";
  }
  return "unknown";
}

std::string_view to_string(const OwnerCredentialOperationStatus status) noexcept {
  switch (status) {
    case OwnerCredentialOperationStatus::ok:
      return "ok";
    case OwnerCredentialOperationStatus::authorized:
      return "authorized";
    case OwnerCredentialOperationStatus::not_initialized:
      return "not_initialized";
    case OwnerCredentialOperationStatus::already_configured:
      return "already_configured";
    case OwnerCredentialOperationStatus::not_configured:
      return "not_configured";
    case OwnerCredentialOperationStatus::invalid_new_password:
      return "invalid_new_password";
    case OwnerCredentialOperationStatus::authentication_failed:
      return "authentication_failed";
    case OwnerCredentialOperationStatus::throttled:
      return "throttled";
    case OwnerCredentialOperationStatus::busy:
      return "busy";
    case OwnerCredentialOperationStatus::failed_closed:
      return "failed_closed";
    case OwnerCredentialOperationStatus::storage_error:
      return "storage_error";
    case OwnerCredentialOperationStatus::crypto_error:
      return "crypto_error";
  }
  return "unknown";
}

core::AuthenticationHealth owner_credential_health(
    const OwnerCredentialSnapshot& snapshot) noexcept {
  core::AuthenticationHealth result{
      .storage_detail = snapshot.storage_detail,
      .crypto_detail = snapshot.crypto_detail,
  };
  switch (snapshot.state) {
    case OwnerCredentialState::unset:
      result.status = core::SystemSubsystemStatus::healthy;
      result.authority = core::AuthenticationAuthorityState::open;
      break;
    case OwnerCredentialState::configured:
      result.status = core::SystemSubsystemStatus::healthy;
      result.authority = core::AuthenticationAuthorityState::configured;
      break;
    case OwnerCredentialState::not_initialized:
    case OwnerCredentialState::failed_closed:
      result.status = core::SystemSubsystemStatus::failed;
      result.authority = core::AuthenticationAuthorityState::failed_closed;
      break;
  }
  return result;
}

}  // namespace enenra::auth
