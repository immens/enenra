#include "enenra/web/owner_password_api.h"

#include <algorithm>
#include <array>
#include <cctype>

#include "json_reader.h"

namespace enenra::web {
namespace {

constexpr std::string_view kCurrentPasswordField{"current_password"};
constexpr std::string_view kNewPasswordField{"new_password"};
constexpr std::size_t kMaximumFieldNameBytes = 32U;

[[nodiscard]] constexpr bool ascii_space(const char value) noexcept {
  return value == ' ' || value == '\t' || value == '\r' || value == '\n';
}

[[nodiscard]] std::string_view trim_ascii(std::string_view value) noexcept {
  while (!value.empty() && ascii_space(value.front())) {
    value.remove_prefix(1U);
  }
  while (!value.empty() && ascii_space(value.back())) {
    value.remove_suffix(1U);
  }
  return value;
}

[[nodiscard]] bool ascii_equal_insensitive(const std::string_view left,
                                           const std::string_view right) noexcept {
  if (left.size() != right.size()) {
    return false;
  }
  for (std::size_t index = 0U; index < left.size(); ++index) {
    const auto left_value = static_cast<unsigned char>(left[index]);
    const auto right_value = static_cast<unsigned char>(right[index]);
    if (std::tolower(left_value) != std::tolower(right_value)) {
      return false;
    }
  }
  return true;
}

[[nodiscard]] bool valid_json_content_type(const std::string_view raw) noexcept {
  const std::string_view value = trim_ascii(raw);
  const std::size_t separator = value.find(';');
  const std::string_view media = trim_ascii(value.substr(0U, separator));
  if (!ascii_equal_insensitive(media, "application/json")) {
    return false;
  }
  if (separator == std::string_view::npos) {
    return true;
  }
  const std::string_view parameter = trim_ascii(value.substr(separator + 1U));
  return parameter.find(';') == std::string_view::npos &&
         (ascii_equal_insensitive(parameter, "charset=utf-8") ||
          ascii_equal_insensitive(parameter, "charset=\"utf-8\""));
}

[[nodiscard]] bool valid_host(const std::string_view host) noexcept {
  return !host.empty() && std::ranges::all_of(host, [](const unsigned char value) {
    return std::isalnum(value) != 0 || value == '.' || value == '-' || value == ':' ||
           value == '[' || value == ']';
  });
}

struct OriginAuthority {
  std::string_view origin;
  std::string_view host;
};

[[nodiscard]] bool same_origin(const OriginAuthority& values) noexcept {
  constexpr std::string_view scheme{"http://"};
  if (values.origin.size() <= scheme.size() ||
      !ascii_equal_insensitive(values.origin.substr(0U, scheme.size()), scheme)) {
    return false;
  }
  const std::string_view authority = values.origin.substr(scheme.size());
  return authority.find('/') == std::string_view::npos && valid_host(authority) &&
         ascii_equal_insensitive(authority, values.host);
}

class JsonObjectParser final {
 public:
  explicit JsonObjectParser(const std::span<std::uint8_t> body) noexcept : reader_(body) {}

  [[nodiscard]] OwnerPasswordParseStatus parse(const OwnerPasswordTransaction transaction,
                                               ParsedOwnerPasswordRequest& output) noexcept {
    output = {};
    if (!reader_.consume('{')) {
      return OwnerPasswordParseStatus::malformed_json;
    }
    if (reader_.consume('}')) {
      return OwnerPasswordParseStatus::invalid_schema;
    }

    FieldPresence fields{};
    const OwnerPasswordParseStatus members_status = parse_members(fields, output);
    if (members_status != OwnerPasswordParseStatus::ok) {
      return members_status;
    }
    if (!reader_.complete()) {
      return OwnerPasswordParseStatus::malformed_json;
    }
    return valid_schema(transaction, fields) ? OwnerPasswordParseStatus::ok
                                             : OwnerPasswordParseStatus::invalid_schema;
  }

 private:
  enum class FieldKind : std::uint8_t {
    invalid,
    current_password,
    new_password,
  };

  struct FieldPresence {
    bool current_password{};
    bool new_password{};
  };

  [[nodiscard]] static bool valid_schema(const OwnerPasswordTransaction transaction,
                                         const FieldPresence fields) noexcept {
    switch (transaction) {
      case OwnerPasswordTransaction::create:
        return !fields.current_password && fields.new_password;
      case OwnerPasswordTransaction::replace:
        return fields.new_password;
    }
    return false;
  }

  [[nodiscard]] static FieldKind classify_field(const std::string_view name) noexcept {
    if (name == kCurrentPasswordField) {
      return FieldKind::current_password;
    }
    if (name == kNewPasswordField) {
      return FieldKind::new_password;
    }
    return FieldKind::invalid;
  }

  [[nodiscard]] OwnerPasswordParseStatus parse_members(
      FieldPresence& fields, ParsedOwnerPasswordRequest& output) noexcept {
    while (true) {
      const OwnerPasswordParseStatus status = parse_member(fields, output);
      if (status != OwnerPasswordParseStatus::ok) {
        return status;
      }
      if (reader_.consume('}')) {
        return OwnerPasswordParseStatus::ok;
      }
      if (!reader_.consume(',')) {
        return OwnerPasswordParseStatus::malformed_json;
      }
    }
  }

  [[nodiscard]] OwnerPasswordParseStatus parse_member(FieldPresence& fields,
                                                      ParsedOwnerPasswordRequest& output) noexcept {
    std::array<std::uint8_t, kMaximumFieldNameBytes> field_name{};
    std::size_t field_name_size = 0U;
    const detail::JsonReadStatus field_status =
        reader_.string(field_name, kMaximumFieldNameBytes, field_name_size);
    if (field_status != detail::JsonReadStatus::ok) {
      return field_status == detail::JsonReadStatus::capacity_exceeded
                 ? OwnerPasswordParseStatus::decoded_value_too_long
                 : OwnerPasswordParseStatus::malformed_json;
    }
    if (!reader_.consume(':')) {
      return OwnerPasswordParseStatus::malformed_json;
    }
    if (!reader_.next_is('"')) {
      return OwnerPasswordParseStatus::invalid_schema;
    }

    const std::string_view name{reinterpret_cast<const char*>(field_name.data()), field_name_size};
    const FieldKind kind = classify_field(name);
    if (kind == FieldKind::invalid || duplicate_field(kind, fields)) {
      return OwnerPasswordParseStatus::invalid_schema;
    }
    return parse_field_value(kind, fields, output);
  }

  [[nodiscard]] static bool duplicate_field(const FieldKind kind,
                                            const FieldPresence fields) noexcept {
    return (kind == FieldKind::current_password && fields.current_password) ||
           (kind == FieldKind::new_password && fields.new_password);
  }

  [[nodiscard]] OwnerPasswordParseStatus parse_field_value(
      const FieldKind kind, FieldPresence& fields, ParsedOwnerPasswordRequest& output) noexcept {
    std::span<const std::uint8_t> decoded;
    const detail::JsonReadStatus status =
        reader_.in_place_string(auth::kMaximumOwnerPasswordBytes, decoded);
    if (status != detail::JsonReadStatus::ok) {
      return status == detail::JsonReadStatus::capacity_exceeded
                 ? OwnerPasswordParseStatus::decoded_value_too_long
                 : OwnerPasswordParseStatus::malformed_json;
    }
    if (kind == FieldKind::current_password) {
      fields.current_password = true;
      output.current_password = decoded;
    } else {
      fields.new_password = true;
      output.new_password = decoded;
    }
    return OwnerPasswordParseStatus::ok;
  }

  detail::JsonReader reader_;
};

[[nodiscard]] OwnerPasswordHttpResult map_operation(
    const auth::OwnerCredentialOperationResult operation) noexcept {
  switch (operation.status) {
    case auth::OwnerCredentialOperationStatus::ok:
      return {.status = OwnerPasswordHttpStatus::ok};
    case auth::OwnerCredentialOperationStatus::invalid_new_password:
      return {.status = OwnerPasswordHttpStatus::bad_request};
    case auth::OwnerCredentialOperationStatus::authentication_failed:
      return {.status = OwnerPasswordHttpStatus::authentication_failed};
    case auth::OwnerCredentialOperationStatus::already_configured:
    case auth::OwnerCredentialOperationStatus::not_configured:
      return {.status = OwnerPasswordHttpStatus::state_conflict};
    case auth::OwnerCredentialOperationStatus::throttled:
    case auth::OwnerCredentialOperationStatus::busy:
      return {.status = OwnerPasswordHttpStatus::too_many_requests,
              .retry_after_seconds =
                  operation.retry_after_seconds == 0U ? 1U : operation.retry_after_seconds};
    case auth::OwnerCredentialOperationStatus::authorized:
    case auth::OwnerCredentialOperationStatus::not_initialized:
    case auth::OwnerCredentialOperationStatus::failed_closed:
    case auth::OwnerCredentialOperationStatus::storage_error:
    case auth::OwnerCredentialOperationStatus::crypto_error:
      return {.status = OwnerPasswordHttpStatus::temporarily_unavailable};
  }
  return {.status = OwnerPasswordHttpStatus::temporarily_unavailable};
}

}  // namespace

OwnerPasswordParseStatus parse_owner_password_request(const OwnerPasswordTransaction transaction,
                                                      const std::span<std::uint8_t> body,
                                                      ParsedOwnerPasswordRequest& output) noexcept {
  if (body.empty() || body.size() > kMaximumOwnerPasswordRequestBytes) {
    output = {};
    return body.empty() ? OwnerPasswordParseStatus::malformed_json
                        : OwnerPasswordParseStatus::decoded_value_too_long;
  }
  return JsonObjectParser{body}.parse(transaction, output);
}

WebMutationGuardStatus validate_web_mutation(const WebMutationMetadata& metadata) noexcept {
  if (!metadata.method_allowed) {
    return WebMutationGuardStatus::method_not_allowed;
  }
  if (!valid_json_content_type(metadata.content_type)) {
    return WebMutationGuardStatus::unsupported_media_type;
  }
  if (metadata.request_header != kMutationRequestHeaderValue) {
    return WebMutationGuardStatus::missing_request_header;
  }
  if (metadata.host.has_value() && !valid_host(*metadata.host)) {
    return WebMutationGuardStatus::invalid_host;
  }
  if (metadata.origin.has_value()) {
    if (!metadata.host.has_value() ||
        !same_origin({.origin = *metadata.origin, .host = *metadata.host})) {
      return WebMutationGuardStatus::cross_origin;
    }
  }
  return WebMutationGuardStatus::ok;
}

WebMutationAuthorizationResult authorize_web_mutation(
    auth::OwnerCredentialService& service, const std::span<const std::uint8_t> owner_password,
    const core::MonotonicTimeMs now_ms) noexcept {
  const auth::OwnerCredentialOperationResult result = service.authorize(owner_password, now_ms);
  switch (result.status) {
    case auth::OwnerCredentialOperationStatus::authorized:
      return {.status = WebMutationAuthorizationStatus::authorized};
    case auth::OwnerCredentialOperationStatus::authentication_failed:
      return {.status = WebMutationAuthorizationStatus::authentication_failed};
    case auth::OwnerCredentialOperationStatus::throttled:
    case auth::OwnerCredentialOperationStatus::busy:
      return {.status = WebMutationAuthorizationStatus::too_many_requests,
              .retry_after_seconds =
                  result.retry_after_seconds == 0U ? 1U : result.retry_after_seconds};
    case auth::OwnerCredentialOperationStatus::ok:
    case auth::OwnerCredentialOperationStatus::not_initialized:
    case auth::OwnerCredentialOperationStatus::already_configured:
    case auth::OwnerCredentialOperationStatus::not_configured:
    case auth::OwnerCredentialOperationStatus::invalid_new_password:
    case auth::OwnerCredentialOperationStatus::failed_closed:
    case auth::OwnerCredentialOperationStatus::storage_error:
    case auth::OwnerCredentialOperationStatus::crypto_error:
      return {.status = WebMutationAuthorizationStatus::temporarily_unavailable};
  }
  return {.status = WebMutationAuthorizationStatus::temporarily_unavailable};
}

OwnerPasswordHttpResult execute_owner_password_transaction(
    auth::OwnerCredentialService& service, const OwnerPasswordTransaction transaction,
    const ParsedOwnerPasswordRequest& request, const core::MonotonicTimeMs now_ms) noexcept {
  switch (transaction) {
    case OwnerPasswordTransaction::create:
      return map_operation(service.create(request.new_password));
    case OwnerPasswordTransaction::replace:
      return map_operation(service.replace(
          {.current_password = request.current_password, .new_password = request.new_password},
          now_ms));
  }
  return {.status = OwnerPasswordHttpStatus::temporarily_unavailable};
}

const char* to_string(const OwnerPasswordParseStatus status) noexcept {
  switch (status) {
    case OwnerPasswordParseStatus::ok:
      return "ok";
    case OwnerPasswordParseStatus::malformed_json:
      return "malformed_json";
    case OwnerPasswordParseStatus::invalid_schema:
      return "invalid_schema";
    case OwnerPasswordParseStatus::decoded_value_too_long:
      return "decoded_value_too_long";
  }
  return "invalid";
}

const char* to_string(const WebMutationGuardStatus status) noexcept {
  switch (status) {
    case WebMutationGuardStatus::ok:
      return "ok";
    case WebMutationGuardStatus::method_not_allowed:
      return "method_not_allowed";
    case WebMutationGuardStatus::unsupported_media_type:
      return "unsupported_media_type";
    case WebMutationGuardStatus::missing_request_header:
      return "missing_request_header";
    case WebMutationGuardStatus::invalid_host:
      return "invalid_host";
    case WebMutationGuardStatus::cross_origin:
      return "cross_origin";
  }
  return "invalid";
}

const char* to_string(const WebMutationAuthorizationStatus status) noexcept {
  switch (status) {
    case WebMutationAuthorizationStatus::authorized:
      return "authorized";
    case WebMutationAuthorizationStatus::authentication_failed:
      return "authentication_failed";
    case WebMutationAuthorizationStatus::too_many_requests:
      return "too_many_requests";
    case WebMutationAuthorizationStatus::temporarily_unavailable:
      return "temporarily_unavailable";
  }
  return "temporarily_unavailable";
}

const char* to_string(const OwnerPasswordHttpStatus status) noexcept {
  switch (status) {
    case OwnerPasswordHttpStatus::ok:
      return "ok";
    case OwnerPasswordHttpStatus::bad_request:
      return "invalid_new_password";
    case OwnerPasswordHttpStatus::authentication_failed:
      return "authentication_failed";
    case OwnerPasswordHttpStatus::state_conflict:
      return "state_conflict";
    case OwnerPasswordHttpStatus::too_many_requests:
      return "too_many_requests";
    case OwnerPasswordHttpStatus::temporarily_unavailable:
      return "temporarily_unavailable";
  }
  return "temporarily_unavailable";
}

}  // namespace enenra::web
