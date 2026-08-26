#pragma once

/// @file
/// @brief Bounded owner-password Web transaction contract.

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>

#include "enenra/auth/owner_auth.h"
#include "enenra/core/metric.h"

namespace enenra::web {

inline constexpr std::size_t kMaximumOwnerPasswordRequestBytes = 896U;
inline constexpr char kMutationRequestHeaderName[] = "X-Enenra-Request";
inline constexpr std::string_view kMutationRequestHeaderValue{"1"};

enum class OwnerPasswordTransaction : std::uint8_t {
  create,
  replace,
};

enum class OwnerPasswordParseStatus : std::uint8_t {
  ok,
  malformed_json,
  invalid_schema,
  decoded_value_too_long,
};

/// Borrowed decoded password views into the mutable request-body buffer.
///
/// A missing current password is represented by an empty span so configured authority still runs
/// the ordinary constant-cost failed-verification path. The caller shall scrub the complete body
/// through `OwnerCredentialService::scrub_plaintext()` after every outcome.
struct ParsedOwnerPasswordRequest {
  std::span<const std::uint8_t> current_password;
  std::span<const std::uint8_t> new_password;
};

/// Strictly parses one of the two accepted JSON object schemas and decodes JSON strings in place.
///
/// Unknown or duplicate fields, trailing data, non-string values, invalid JSON escapes, and fields
/// that decode beyond the owner-password bound fail closed.
[[nodiscard]] OwnerPasswordParseStatus parse_owner_password_request(
    OwnerPasswordTransaction transaction, std::span<std::uint8_t> body,
    ParsedOwnerPasswordRequest& output) noexcept;

enum class WebMutationGuardStatus : std::uint8_t {
  ok,
  method_not_allowed,
  unsupported_media_type,
  missing_request_header,
  invalid_host,
  cross_origin,
};

struct WebMutationMetadata {
  bool method_allowed{};
  std::string_view content_type;
  std::string_view request_header;
  std::optional<std::string_view> host;
  std::optional<std::string_view> origin;
};

/// Applies the common non-simple JSON and same-origin guard before parsing or authorization.
[[nodiscard]] WebMutationGuardStatus validate_web_mutation(
    const WebMutationMetadata& metadata) noexcept;

enum class WebMutationAuthorizationStatus : std::uint8_t {
  authorized,
  authentication_failed,
  too_many_requests,
  temporarily_unavailable,
};

struct WebMutationAuthorizationResult {
  WebMutationAuthorizationStatus status{WebMutationAuthorizationStatus::temporarily_unavailable};
  std::uint32_t retry_after_seconds{};
};

/// Applies the common owner-password authority and volatile throttle contract.
[[nodiscard]] WebMutationAuthorizationResult authorize_web_mutation(
    auth::OwnerCredentialService& service, std::span<const std::uint8_t> owner_password,
    core::MonotonicTimeMs now_ms) noexcept;

enum class OwnerPasswordHttpStatus : std::uint8_t {
  ok,
  bad_request,
  authentication_failed,
  state_conflict,
  too_many_requests,
  temporarily_unavailable,
};

struct OwnerPasswordHttpResult {
  OwnerPasswordHttpStatus status{OwnerPasswordHttpStatus::temporarily_unavailable};
  std::uint32_t retry_after_seconds{};
};

/// Executes exactly one owner-password transaction and maps its result to the stable HTTP contract.
[[nodiscard]] OwnerPasswordHttpResult execute_owner_password_transaction(
    auth::OwnerCredentialService& service, OwnerPasswordTransaction transaction,
    const ParsedOwnerPasswordRequest& request, core::MonotonicTimeMs now_ms) noexcept;

[[nodiscard]] const char* to_string(OwnerPasswordParseStatus status) noexcept;
[[nodiscard]] const char* to_string(WebMutationGuardStatus status) noexcept;
[[nodiscard]] const char* to_string(WebMutationAuthorizationStatus status) noexcept;
[[nodiscard]] const char* to_string(OwnerPasswordHttpStatus status) noexcept;

}  // namespace enenra::web
