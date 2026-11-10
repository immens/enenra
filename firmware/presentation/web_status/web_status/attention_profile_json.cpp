#include "attention_profile_json.h"

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <string_view>

namespace enenra::web {
namespace {

enum class ProfileField : std::uint8_t {
  carbon_dioxide,
  tvoc,
  voc_index,
  nox_index,
  pm2_5,
  pm10,
  formaldehyde,
  temperature,
  relative_humidity,
  recovery_margin,
  particulate_window_seconds,
  worsening_dwell_seconds,
  recovery_dwell_seconds,
  factor_order,
  factor_actions,
  count,
  invalid,
};

constexpr std::size_t kMaximumProfileFieldBytes = 32U;
constexpr std::size_t kMaximumTokenBytes = 72U;
constexpr std::uint16_t kAllFields =
    static_cast<std::uint16_t>((1U << static_cast<unsigned>(ProfileField::count)) - 1U);

[[nodiscard]] ProfileField classify_field(const std::string_view name) noexcept {
  if (name == "carbon_dioxide") {
    return ProfileField::carbon_dioxide;
  }
  if (name == "tvoc") {
    return ProfileField::tvoc;
  }
  if (name == "voc_index") {
    return ProfileField::voc_index;
  }
  if (name == "nox_index") {
    return ProfileField::nox_index;
  }
  if (name == "pm2_5") {
    return ProfileField::pm2_5;
  }
  if (name == "pm10") {
    return ProfileField::pm10;
  }
  if (name == "formaldehyde") {
    return ProfileField::formaldehyde;
  }
  if (name == "temperature") {
    return ProfileField::temperature;
  }
  if (name == "relative_humidity") {
    return ProfileField::relative_humidity;
  }
  if (name == "recovery_margin") {
    return ProfileField::recovery_margin;
  }
  if (name == "particulate_window_seconds") {
    return ProfileField::particulate_window_seconds;
  }
  if (name == "worsening_dwell_seconds") {
    return ProfileField::worsening_dwell_seconds;
  }
  if (name == "recovery_dwell_seconds") {
    return ProfileField::recovery_dwell_seconds;
  }
  if (name == "factor_order") {
    return ProfileField::factor_order;
  }
  if (name == "factor_actions") {
    return ProfileField::factor_actions;
  }
  return ProfileField::invalid;
}

[[nodiscard]] constexpr std::uint16_t field_bit(const ProfileField field) noexcept {
  return field == ProfileField::invalid || field == ProfileField::count
             ? 0U
             : static_cast<std::uint16_t>(1U << static_cast<unsigned>(field));
}

template <std::size_t Size, typename Reader>
[[nodiscard]] bool parse_exact_array(json::Reader& reader, std::array<Reader, Size>& output,
                                     Reader (*read)(json::Reader&, bool&) noexcept) noexcept {
  if (!reader.consume('[')) {
    return false;
  }
  for (std::size_t index = 0U; index < output.size(); ++index) {
    bool valid{};
    output[index] = read(reader, valid);
    if (!valid || (index + 1U < output.size() && !reader.consume(','))) {
      return false;
    }
  }
  return reader.consume(']');
}

[[nodiscard]] float read_float(json::Reader& reader, bool& valid) noexcept {
  double value{};
  valid = reader.number(value) && std::isfinite(value) &&
          value >= -static_cast<double>(std::numeric_limits<float>::max()) &&
          value <= static_cast<double>(std::numeric_limits<float>::max());
  return valid ? static_cast<float>(value) : 0.0F;
}

[[nodiscard]] std::uint32_t read_u32(json::Reader& reader, bool& valid) noexcept {
  std::uint64_t value{};
  valid = reader.unsigned_value(value) && value <= std::numeric_limits<std::uint32_t>::max();
  return valid ? static_cast<std::uint32_t>(value) : 0U;
}

[[nodiscard]] bool parse_float_bands(json::Reader& reader,
                                     core::IncreasingAttentionBands& output) noexcept {
  std::array<float, 3> values{};
  if (!parse_exact_array(reader, values, read_float)) {
    return false;
  }
  output = {.good_upper = values[0], .fair_upper = values[1], .poor_upper = values[2]};
  return true;
}

[[nodiscard]] bool parse_u32_bands(json::Reader& reader,
                                   core::UnsignedIncreasingAttentionBands& output) noexcept {
  std::array<std::uint32_t, 3> values{};
  if (!parse_exact_array(reader, values, read_u32)) {
    return false;
  }
  output = {.good_upper = values[0], .fair_upper = values[1], .poor_upper = values[2]};
  return true;
}

[[nodiscard]] bool parse_bidirectional(json::Reader& reader,
                                       core::BidirectionalAttentionBands& output) noexcept {
  std::array<float, 6> values{};
  if (!parse_exact_array(reader, values, read_float)) {
    return false;
  }
  output = {.low_very_poor_upper = values[0],
            .low_poor_upper = values[1],
            .low_fair_upper = values[2],
            .good_upper = values[3],
            .high_fair_upper = values[4],
            .high_poor_upper = values[5]};
  return true;
}

[[nodiscard]] bool parse_margins(json::Reader& reader,
                                 core::AttentionRecoveryMargins& output) noexcept {
  std::array<float, 9> values{};
  if (!parse_exact_array(reader, values, read_float)) {
    return false;
  }
  output = {.carbon_dioxide = values[0],
            .pm2_5 = values[1],
            .pm10 = values[2],
            .formaldehyde = values[3],
            .tvoc = values[4],
            .temperature = values[5],
            .relative_humidity = values[6],
            .voc_index = values[7],
            .nox_index = values[8]};
  return true;
}

[[nodiscard]] bool parse_u16(json::Reader& reader, std::uint16_t& output) noexcept {
  std::uint64_t value{};
  if (!reader.unsigned_value(value) || value > std::numeric_limits<std::uint16_t>::max()) {
    return false;
  }
  output = static_cast<std::uint16_t>(value);
  return true;
}

[[nodiscard]] bool parse_token(json::Reader& reader, std::span<std::uint8_t> storage,
                               std::string_view& output) noexcept {
  std::size_t size{};
  if (reader.string(storage, storage.size(), size) != json::ReadStatus::ok) {
    return false;
  }
  output = {reinterpret_cast<const char*>(storage.data()), size};
  return true;
}

[[nodiscard]] bool factor_from_token(const std::string_view token,
                                     core::FactorId& output) noexcept {
  for (std::size_t raw = static_cast<std::size_t>(core::FactorId::pm2_5);
       raw <= static_cast<std::size_t>(core::FactorId::temperature_low); ++raw) {
    const auto candidate = static_cast<core::FactorId>(raw);
    if (core::to_string(candidate) == token) {
      output = candidate;
      return true;
    }
  }
  return false;
}

[[nodiscard]] bool action_from_token(const std::string_view token,
                                     core::ActionId& output) noexcept {
  for (std::size_t raw = static_cast<std::size_t>(core::ActionId::none);
       raw <= static_cast<std::size_t>(
                  core::ActionId::reduce_formaldehyde_sources_and_ventilate_if_outdoor_air_allows);
       ++raw) {
    const auto candidate = static_cast<core::ActionId>(raw);
    if (core::to_string(candidate) == token) {
      output = candidate;
      return true;
    }
  }
  return false;
}

template <typename Value, typename Converter>
[[nodiscard]] bool parse_token_array(json::Reader& reader,
                                     std::array<Value, core::kAttentionFactorCount>& output,
                                     Converter convert) noexcept {
  if (!reader.consume('[')) {
    return false;
  }
  std::array<std::uint8_t, kMaximumTokenBytes> storage{};
  for (std::size_t index = 0U; index < output.size(); ++index) {
    std::string_view token;
    if (!parse_token(reader, storage, token) || !convert(token, output[index]) ||
        (index + 1U < output.size() && !reader.consume(','))) {
      return false;
    }
  }
  return reader.consume(']');
}

[[nodiscard]] bool parse_profile_field(json::Reader& reader, const ProfileField field,
                                       core::AttentionProfile& profile) noexcept {
  switch (field) {
    case ProfileField::carbon_dioxide:
      return parse_float_bands(reader, profile.carbon_dioxide);
    case ProfileField::tvoc:
      return parse_u32_bands(reader, profile.tvoc);
    case ProfileField::voc_index:
      return parse_u32_bands(reader, profile.voc_index);
    case ProfileField::nox_index:
      return parse_u32_bands(reader, profile.nox_index);
    case ProfileField::pm2_5:
      return parse_float_bands(reader, profile.pm2_5);
    case ProfileField::pm10:
      return parse_float_bands(reader, profile.pm10);
    case ProfileField::formaldehyde:
      return parse_float_bands(reader, profile.formaldehyde);
    case ProfileField::temperature:
      return parse_bidirectional(reader, profile.temperature);
    case ProfileField::relative_humidity:
      return parse_bidirectional(reader, profile.relative_humidity);
    case ProfileField::recovery_margin:
      return parse_margins(reader, profile.recovery_margin);
    case ProfileField::particulate_window_seconds:
      return parse_u16(reader, profile.particulate_window_seconds);
    case ProfileField::worsening_dwell_seconds:
      return parse_u16(reader, profile.worsening_dwell_seconds);
    case ProfileField::recovery_dwell_seconds:
      return parse_u16(reader, profile.recovery_dwell_seconds);
    case ProfileField::factor_order:
      return parse_token_array(reader, profile.factor_order, factor_from_token);
    case ProfileField::factor_actions:
      return parse_token_array(reader, profile.factor_actions, action_from_token);
    case ProfileField::count:
    case ProfileField::invalid:
      return false;
  }
  return false;
}

template <std::size_t Size>
[[nodiscard]] bool append_float_array(json::Writer& writer,
                                      const std::array<float, Size>& values) noexcept {
  if (!writer.append("[")) {
    return false;
  }
  for (std::size_t index = 0U; index < values.size(); ++index) {
    if ((index != 0U && !writer.append(",")) || !writer.float_value(values[index])) {
      return false;
    }
  }
  return writer.append("]");
}

[[nodiscard]] bool append_float_bands(json::Writer& writer,
                                      const core::IncreasingAttentionBands& bands) noexcept {
  return append_float_array(
      writer, std::array<float, 3>{bands.good_upper, bands.fair_upper, bands.poor_upper});
}

[[nodiscard]] bool append_u32_bands(json::Writer& writer,
                                    const core::UnsignedIncreasingAttentionBands& bands) noexcept {
  return writer.append("[") && writer.unsigned_value(bands.good_upper) && writer.append(",") &&
         writer.unsigned_value(bands.fair_upper) && writer.append(",") &&
         writer.unsigned_value(bands.poor_upper) && writer.append("]");
}

[[nodiscard]] bool append_bidirectional(json::Writer& writer,
                                        const core::BidirectionalAttentionBands& bands) noexcept {
  return append_float_array(
      writer,
      std::array<float, 6>{bands.low_very_poor_upper, bands.low_poor_upper, bands.low_fair_upper,
                           bands.good_upper, bands.high_fair_upper, bands.high_poor_upper});
}

template <typename Value>
[[nodiscard]] bool append_token_array(
    json::Writer& writer, const std::array<Value, core::kAttentionFactorCount>& values) noexcept {
  if (!writer.append("[")) {
    return false;
  }
  for (std::size_t index = 0U; index < values.size(); ++index) {
    if ((index != 0U && !writer.append(",")) || !writer.quoted(core::to_string(values[index]))) {
      return false;
    }
  }
  return writer.append("]");
}

}  // namespace

AttentionProfileJsonStatus parse_attention_profile_json(json::Reader& reader,
                                                        core::AttentionProfile& output) noexcept {
  if (!reader.consume('{') || reader.consume('}')) {
    return AttentionProfileJsonStatus::invalid_schema;
  }
  core::AttentionProfile candidate{};
  std::uint16_t seen{};
  std::array<std::uint8_t, kMaximumProfileFieldBytes> field_storage{};
  while (true) {
    std::size_t field_size{};
    const json::ReadStatus field_status =
        reader.string(field_storage, field_storage.size(), field_size);
    if (field_status != json::ReadStatus::ok || !reader.consume(':')) {
      return field_status == json::ReadStatus::capacity_exceeded
                 ? AttentionProfileJsonStatus::capacity_exceeded
                 : AttentionProfileJsonStatus::malformed;
    }
    const ProfileField field =
        classify_field({reinterpret_cast<const char*>(field_storage.data()), field_size});
    const std::uint16_t bit = field_bit(field);
    if (bit == 0U || (seen & bit) != 0U) {
      return AttentionProfileJsonStatus::invalid_schema;
    }
    seen = static_cast<std::uint16_t>(seen | bit);
    if (!parse_profile_field(reader, field, candidate)) {
      return AttentionProfileJsonStatus::invalid_value;
    }
    if (reader.consume('}')) {
      break;
    }
    if (!reader.consume(',')) {
      return AttentionProfileJsonStatus::malformed;
    }
  }
  if (seen != kAllFields) {
    return AttentionProfileJsonStatus::invalid_schema;
  }
  if (core::validate_attention_profile(candidate) != core::AttentionProfileStatus::ok) {
    return AttentionProfileJsonStatus::invalid_value;
  }
  output = candidate;
  return AttentionProfileJsonStatus::ok;
}

bool append_attention_profile_json(json::Writer& writer,
                                   const core::AttentionProfile& profile) noexcept {
  return writer.append("{\"carbon_dioxide\":") &&
         append_float_bands(writer, profile.carbon_dioxide) && writer.append(",\"tvoc\":") &&
         append_u32_bands(writer, profile.tvoc) && writer.append(",\"voc_index\":") &&
         append_u32_bands(writer, profile.voc_index) && writer.append(",\"nox_index\":") &&
         append_u32_bands(writer, profile.nox_index) && writer.append(",\"pm2_5\":") &&
         append_float_bands(writer, profile.pm2_5) && writer.append(",\"pm10\":") &&
         append_float_bands(writer, profile.pm10) && writer.append(",\"formaldehyde\":") &&
         append_float_bands(writer, profile.formaldehyde) && writer.append(",\"temperature\":") &&
         append_bidirectional(writer, profile.temperature) &&
         writer.append(",\"relative_humidity\":") &&
         append_bidirectional(writer, profile.relative_humidity) &&
         writer.append(",\"recovery_margin\":") &&
         append_float_array(
             writer,
             std::array<float, 9>{
                 profile.recovery_margin.carbon_dioxide, profile.recovery_margin.pm2_5,
                 profile.recovery_margin.pm10, profile.recovery_margin.formaldehyde,
                 profile.recovery_margin.tvoc, profile.recovery_margin.temperature,
                 profile.recovery_margin.relative_humidity, profile.recovery_margin.voc_index,
                 profile.recovery_margin.nox_index}) &&
         writer.append(",\"particulate_window_seconds\":") &&
         writer.unsigned_value(profile.particulate_window_seconds) &&
         writer.append(",\"worsening_dwell_seconds\":") &&
         writer.unsigned_value(profile.worsening_dwell_seconds) &&
         writer.append(",\"recovery_dwell_seconds\":") &&
         writer.unsigned_value(profile.recovery_dwell_seconds) &&
         writer.append(",\"factor_order\":") && append_token_array(writer, profile.factor_order) &&
         writer.append(",\"factor_actions\":") &&
         append_token_array(writer, profile.factor_actions) && writer.append("}");
}

}  // namespace enenra::web
