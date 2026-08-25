#include "enenra/web/owner_password_api.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <limits>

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

[[nodiscard]] constexpr int hex_value(const std::uint8_t value) noexcept {
  if (value >= '0' && value <= '9') {
    return value - '0';
  }
  if (value >= 'a' && value <= 'f') {
    return value - 'a' + 10;
  }
  if (value >= 'A' && value <= 'F') {
    return value - 'A' + 10;
  }
  return -1;
}

class JsonObjectParser final {
 public:
  explicit JsonObjectParser(const std::span<std::uint8_t> body) noexcept : body_(body) {}

  [[nodiscard]] OwnerPasswordParseStatus parse(const OwnerPasswordTransaction transaction,
                                               ParsedOwnerPasswordRequest& output) noexcept {
    output = {};
    skip_space();
    if (!consume('{')) {
      return OwnerPasswordParseStatus::malformed_json;
    }
    skip_space();
    if (consume('}')) {
      return finish_empty_object(transaction);
    }

    FieldPresence fields{};
    const OwnerPasswordParseStatus members_status = parse_members(fields, output);
    if (members_status != OwnerPasswordParseStatus::ok) {
      return members_status;
    }
    skip_space();
    if (position_ != body_.size()) {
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

  [[nodiscard]] OwnerPasswordParseStatus finish_empty_object(
      const OwnerPasswordTransaction transaction) noexcept {
    skip_space();
    return position_ == body_.size() && transaction == OwnerPasswordTransaction::remove
               ? OwnerPasswordParseStatus::ok
               : OwnerPasswordParseStatus::invalid_schema;
  }

  [[nodiscard]] static bool valid_schema(const OwnerPasswordTransaction transaction,
                                         const FieldPresence fields) noexcept {
    switch (transaction) {
      case OwnerPasswordTransaction::create:
        return !fields.current_password && fields.new_password;
      case OwnerPasswordTransaction::replace:
        return fields.new_password;
      case OwnerPasswordTransaction::remove:
        return !fields.new_password;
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
      skip_space();
      if (consume('}')) {
        return OwnerPasswordParseStatus::ok;
      }
      if (!consume(',')) {
        return OwnerPasswordParseStatus::malformed_json;
      }
      skip_space();
    }
  }

  [[nodiscard]] OwnerPasswordParseStatus parse_member(FieldPresence& fields,
                                                      ParsedOwnerPasswordRequest& output) noexcept {
    std::array<std::uint8_t, kMaximumFieldNameBytes> field_name{};
    std::size_t field_name_size = 0U;
    OwnerPasswordParseStatus status =
        decode_string(field_name, field_name_size, kMaximumFieldNameBytes);
    if (status != OwnerPasswordParseStatus::ok) {
      return status;
    }
    skip_space();
    if (!consume(':')) {
      return OwnerPasswordParseStatus::malformed_json;
    }
    skip_space();
    if (position_ >= body_.size() || body_[position_] != '"') {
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
    const std::size_t decoded_start = position_ + 1U;
    std::size_t decoded_size = 0U;
    const OwnerPasswordParseStatus status =
        decode_string(body_.subspan(decoded_start), decoded_size, auth::kMaximumOwnerPasswordBytes);
    if (status != OwnerPasswordParseStatus::ok) {
      return status;
    }
    const std::span<const std::uint8_t> decoded{body_.data() + decoded_start, decoded_size};
    if (kind == FieldKind::current_password) {
      fields.current_password = true;
      output.current_password = decoded;
    } else {
      fields.new_password = true;
      output.new_password = decoded;
    }
    return OwnerPasswordParseStatus::ok;
  }

  void skip_space() noexcept {
    while (position_ < body_.size() && ascii_space(static_cast<char>(body_[position_]))) {
      ++position_;
    }
  }

  [[nodiscard]] bool consume(const std::uint8_t expected) noexcept {
    if (position_ >= body_.size() || body_[position_] != expected) {
      return false;
    }
    ++position_;
    return true;
  }

  [[nodiscard]] bool read_hex_quad(std::uint32_t& output) noexcept {
    if (body_.size() - position_ < 4U) {
      return false;
    }
    output = 0U;
    for (std::size_t index = 0U; index < 4U; ++index) {
      const int nibble = hex_value(body_[position_++]);
      if (nibble < 0) {
        return false;
      }
      output = (output << 4U) | static_cast<std::uint32_t>(nibble);
    }
    return true;
  }

  [[nodiscard]] static bool append_bytes(const std::span<const std::uint8_t> values,
                                         const std::span<std::uint8_t> output, std::size_t& size,
                                         const std::size_t maximum_size) noexcept {
    if (size > maximum_size || size > output.size() || values.size() > maximum_size - size ||
        values.size() > output.size() - size) {
      return false;
    }
    for (const std::uint8_t value : values) {
      output[size++] = value;
    }
    return true;
  }

  [[nodiscard]] static bool append_byte(const std::uint8_t value,
                                        const std::span<std::uint8_t> output, std::size_t& size,
                                        const std::size_t maximum_size) noexcept {
    const std::array values{value};
    return append_bytes(values, output, size, maximum_size);
  }

  [[nodiscard]] static bool append_utf8(const std::uint32_t code_point,
                                        const std::span<std::uint8_t> output, std::size_t& size,
                                        const std::size_t maximum_size) noexcept {
    std::array<std::uint8_t, 4> encoded{};
    std::size_t encoded_size = 0U;
    if (code_point <= 0x7FU) {
      encoded[0] = static_cast<std::uint8_t>(code_point);
      encoded_size = 1U;
    } else if (code_point <= 0x7FFU) {
      encoded[0] = static_cast<std::uint8_t>(0xC0U | (code_point >> 6U));
      encoded[1] = static_cast<std::uint8_t>(0x80U | (code_point & 0x3FU));
      encoded_size = 2U;
    } else if (code_point <= 0xFFFFU) {
      encoded[0] = static_cast<std::uint8_t>(0xE0U | (code_point >> 12U));
      encoded[1] = static_cast<std::uint8_t>(0x80U | ((code_point >> 6U) & 0x3FU));
      encoded[2] = static_cast<std::uint8_t>(0x80U | (code_point & 0x3FU));
      encoded_size = 3U;
    } else if (code_point <= 0x10FFFFU) {
      encoded[0] = static_cast<std::uint8_t>(0xF0U | (code_point >> 18U));
      encoded[1] = static_cast<std::uint8_t>(0x80U | ((code_point >> 12U) & 0x3FU));
      encoded[2] = static_cast<std::uint8_t>(0x80U | ((code_point >> 6U) & 0x3FU));
      encoded[3] = static_cast<std::uint8_t>(0x80U | (code_point & 0x3FU));
      encoded_size = 4U;
    } else {
      return false;
    }
    return append_bytes(std::span{encoded}.first(encoded_size), output, size, maximum_size);
  }

  [[nodiscard]] OwnerPasswordParseStatus decode_unicode_escape(
      const std::span<std::uint8_t> output, std::size_t& output_size,
      const std::size_t maximum_size) noexcept {
    std::uint32_t code_point = 0U;
    if (!read_hex_quad(code_point)) {
      return OwnerPasswordParseStatus::malformed_json;
    }
    if (code_point >= 0xD800U && code_point <= 0xDBFFU) {
      const OwnerPasswordParseStatus surrogate_status = combine_surrogate_pair(code_point);
      if (surrogate_status != OwnerPasswordParseStatus::ok) {
        return surrogate_status;
      }
    } else if (code_point >= 0xDC00U && code_point <= 0xDFFFU) {
      return OwnerPasswordParseStatus::malformed_json;
    }
    return append_utf8(code_point, output, output_size, maximum_size)
               ? OwnerPasswordParseStatus::ok
               : OwnerPasswordParseStatus::decoded_value_too_long;
  }

  [[nodiscard]] OwnerPasswordParseStatus combine_surrogate_pair(
      std::uint32_t& code_point) noexcept {
    if (body_.size() - position_ < 6U || body_[position_] != '\\' || body_[position_ + 1U] != 'u') {
      return OwnerPasswordParseStatus::malformed_json;
    }
    position_ += 2U;
    std::uint32_t low = 0U;
    if (!read_hex_quad(low) || low < 0xDC00U || low > 0xDFFFU) {
      return OwnerPasswordParseStatus::malformed_json;
    }
    code_point = 0x10000U + ((code_point - 0xD800U) << 10U) + (low - 0xDC00U);
    return OwnerPasswordParseStatus::ok;
  }

  [[nodiscard]] OwnerPasswordParseStatus decode_escape(const std::span<std::uint8_t> output,
                                                       std::size_t& output_size,
                                                       const std::size_t maximum_size) noexcept {
    if (position_ >= body_.size()) {
      return OwnerPasswordParseStatus::malformed_json;
    }
    const std::uint8_t escape = body_[position_++];
    if (escape == 'u') {
      return decode_unicode_escape(output, output_size, maximum_size);
    }

    std::uint8_t decoded = 0U;
    switch (escape) {
      case '"':
      case '\\':
      case '/':
        decoded = escape;
        break;
      case 'b':
        decoded = '\b';
        break;
      case 'f':
        decoded = '\f';
        break;
      case 'n':
        decoded = '\n';
        break;
      case 'r':
        decoded = '\r';
        break;
      case 't':
        decoded = '\t';
        break;
      default:
        return OwnerPasswordParseStatus::malformed_json;
    }
    return append_byte(decoded, output, output_size, maximum_size)
               ? OwnerPasswordParseStatus::ok
               : OwnerPasswordParseStatus::decoded_value_too_long;
  }

  [[nodiscard]] OwnerPasswordParseStatus decode_string(const std::span<std::uint8_t> output,
                                                       std::size_t& output_size,
                                                       const std::size_t maximum_size) noexcept {
    output_size = 0U;
    if (!consume('"')) {
      return OwnerPasswordParseStatus::malformed_json;
    }
    while (position_ < body_.size()) {
      const std::uint8_t value = body_[position_++];
      if (value == '"') {
        return OwnerPasswordParseStatus::ok;
      }
      if (value < 0x20U) {
        return OwnerPasswordParseStatus::malformed_json;
      }
      if (value != '\\') {
        if (!append_byte(value, output, output_size, maximum_size)) {
          return OwnerPasswordParseStatus::decoded_value_too_long;
        }
        continue;
      }
      const OwnerPasswordParseStatus escape_status =
          decode_escape(output, output_size, maximum_size);
      if (escape_status != OwnerPasswordParseStatus::ok) {
        return escape_status;
      }
    }
    return OwnerPasswordParseStatus::malformed_json;
  }

  std::span<std::uint8_t> body_;
  std::size_t position_{};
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
  if (!metadata.post_method) {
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
    case OwnerPasswordTransaction::remove:
      return map_operation(service.remove(request.current_password, now_ms));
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
