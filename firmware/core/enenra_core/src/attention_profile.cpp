#include "enenra/core/attention_profile.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <limits>

namespace enenra::core {
namespace {

constexpr std::uint8_t kEncodedProfileVersion = 3U;
constexpr std::size_t kInvalidFactorIndex = kAttentionFactorCount;
constexpr float kMaximumFormaldehydeThresholdPpb = 2'000.0F;

class ProfileEncoder final {
 public:
  explicit ProfileEncoder(
      const std::span<std::uint8_t, kEncodedAttentionProfileSize> output) noexcept
      : output_(output) {}

  void u8(const std::uint8_t value) noexcept { output_[offset_++] = value; }

  void u16(const std::uint16_t value) noexcept {
    output_[offset_++] = static_cast<std::uint8_t>(value);
    output_[offset_++] = static_cast<std::uint8_t>(value >> 8U);
  }

  void u32(const std::uint32_t value) noexcept {
    for (unsigned shift = 0U; shift < 32U; shift += 8U) {
      output_[offset_++] = static_cast<std::uint8_t>(value >> shift);
    }
  }

  void float32(const float value) noexcept { u32(std::bit_cast<std::uint32_t>(value)); }

  [[nodiscard]] std::size_t size() const noexcept { return offset_; }

 private:
  std::span<std::uint8_t, kEncodedAttentionProfileSize> output_;
  std::size_t offset_{};
};

class ProfileDecoder final {
 public:
  explicit ProfileDecoder(const std::span<const std::uint8_t> input) noexcept : input_(input) {}

  [[nodiscard]] std::uint8_t u8() noexcept { return input_[offset_++]; }

  [[nodiscard]] std::uint16_t u16() noexcept {
    const std::uint16_t result = static_cast<std::uint16_t>(input_[offset_]) |
                                 (static_cast<std::uint16_t>(input_[offset_ + 1U]) << 8U);
    offset_ += 2U;
    return result;
  }

  [[nodiscard]] std::uint32_t u32() noexcept {
    std::uint32_t result{};
    for (unsigned shift = 0U; shift < 32U; shift += 8U) {
      result |= static_cast<std::uint32_t>(input_[offset_++]) << shift;
    }
    return result;
  }

  [[nodiscard]] float float32() noexcept { return std::bit_cast<float>(u32()); }

  [[nodiscard]] std::size_t size() const noexcept { return offset_; }

 private:
  std::span<const std::uint8_t> input_;
  std::size_t offset_{};
};

[[nodiscard]] bool finite_non_negative(const float value) noexcept {
  return std::isfinite(value) && value >= 0.0F;
}

[[nodiscard]] bool valid_increasing(const IncreasingAttentionBands& bands) noexcept {
  return finite_non_negative(bands.good_upper) && std::isfinite(bands.fair_upper) &&
         std::isfinite(bands.poor_upper) && bands.good_upper < bands.fair_upper &&
         bands.fair_upper < bands.poor_upper;
}

[[nodiscard]] bool valid_unsigned_increasing(
    const UnsignedIncreasingAttentionBands& bands) noexcept {
  return bands.good_upper < bands.fair_upper && bands.fair_upper < bands.poor_upper;
}

[[nodiscard]] bool valid_bidirectional(const BidirectionalAttentionBands& bands,
                                       const bool relative_humidity) noexcept {
  const std::array<float, 6> values{bands.low_very_poor_upper, bands.low_poor_upper,
                                    bands.low_fair_upper,      bands.good_upper,
                                    bands.high_fair_upper,     bands.high_poor_upper};
  if (!std::all_of(values.begin(), values.end(),
                   [](const float value) { return std::isfinite(value); })) {
    return false;
  }
  if (relative_humidity && (values.front() < 0.0F || values.back() > 100.0F)) {
    return false;
  }
  return std::adjacent_find(values.begin(), values.end(), [](const float left, const float right) {
           return left >= right;
         }) == values.end();
}

[[nodiscard]] bool valid_index_bands(const UnsignedIncreasingAttentionBands& bands) noexcept {
  return valid_unsigned_increasing(bands) && bands.good_upper >= 1U && bands.poor_upper < 500U;
}

[[nodiscard]] float minimum_increasing_gap(const IncreasingAttentionBands& bands) noexcept {
  return std::min(
      {bands.good_upper, bands.fair_upper - bands.good_upper, bands.poor_upper - bands.fair_upper});
}

[[nodiscard]] float minimum_unsigned_gap(const UnsignedIncreasingAttentionBands& bands) noexcept {
  return static_cast<float>(std::min({bands.good_upper, bands.fair_upper - bands.good_upper,
                                      bands.poor_upper - bands.fair_upper}));
}

[[nodiscard]] float minimum_bidirectional_gap(const BidirectionalAttentionBands& bands) noexcept {
  return std::min(
      {bands.low_poor_upper - bands.low_very_poor_upper,
       bands.low_fair_upper - bands.low_poor_upper, bands.good_upper - bands.low_fair_upper,
       bands.high_fair_upper - bands.good_upper, bands.high_poor_upper - bands.high_fair_upper});
}

[[nodiscard]] bool valid_margin(const float margin, const float maximum_exclusive) noexcept {
  return finite_non_negative(margin) && margin < maximum_exclusive;
}

[[nodiscard]] bool valid_window(const std::uint16_t seconds) noexcept {
  return seconds == 60U || seconds == 180U || seconds == 300U;
}

[[nodiscard]] bool valid_factor_order(
    const std::array<FactorId, kAttentionFactorCount>& order) noexcept {
  std::array<bool, kAttentionFactorCount> found{};
  for (const FactorId factor : order) {
    const std::size_t index = attention_factor_index(factor);
    if (index == kInvalidFactorIndex || found[index]) {
      return false;
    }
    found[index] = true;
  }
  return std::all_of(found.begin(), found.end(), [](const bool present) { return present; });
}

[[nodiscard]] bool valid_actions(const AttentionProfile& profile) noexcept {
  for (std::size_t index = 0U; index < profile.factor_order.size(); ++index) {
    const FactorId factor = static_cast<FactorId>(index + 1U);
    const ActionId action = profile.factor_actions[index];
    if (action != ActionId::none && action != factory_action_for_factor(factor)) {
      return false;
    }
  }
  return true;
}

void encode_increasing(ProfileEncoder& encoder, const IncreasingAttentionBands& bands) noexcept {
  encoder.float32(bands.good_upper);
  encoder.float32(bands.fair_upper);
  encoder.float32(bands.poor_upper);
}

void encode_unsigned_increasing(ProfileEncoder& encoder,
                                const UnsignedIncreasingAttentionBands& bands) noexcept {
  encoder.u32(bands.good_upper);
  encoder.u32(bands.fair_upper);
  encoder.u32(bands.poor_upper);
}

void encode_bidirectional(ProfileEncoder& encoder,
                          const BidirectionalAttentionBands& bands) noexcept {
  encoder.float32(bands.low_very_poor_upper);
  encoder.float32(bands.low_poor_upper);
  encoder.float32(bands.low_fair_upper);
  encoder.float32(bands.good_upper);
  encoder.float32(bands.high_fair_upper);
  encoder.float32(bands.high_poor_upper);
}

[[nodiscard]] IncreasingAttentionBands decode_increasing(ProfileDecoder& decoder) noexcept {
  return {.good_upper = decoder.float32(),
          .fair_upper = decoder.float32(),
          .poor_upper = decoder.float32()};
}

[[nodiscard]] UnsignedIncreasingAttentionBands decode_unsigned_increasing(
    ProfileDecoder& decoder) noexcept {
  return {.good_upper = decoder.u32(), .fair_upper = decoder.u32(), .poor_upper = decoder.u32()};
}

[[nodiscard]] BidirectionalAttentionBands decode_bidirectional(ProfileDecoder& decoder) noexcept {
  return {.low_very_poor_upper = decoder.float32(),
          .low_poor_upper = decoder.float32(),
          .low_fair_upper = decoder.float32(),
          .good_upper = decoder.float32(),
          .high_fair_upper = decoder.float32(),
          .high_poor_upper = decoder.float32()};
}

[[nodiscard]] bool validate_encoded_profile(const std::span<const std::uint8_t> value) noexcept {
  AttentionProfile profile{};
  return decode_attention_profile(value, profile) == AttentionProfileStatus::ok;
}

[[nodiscard]] const std::array<std::uint8_t, kEncodedAttentionProfileSize>&
factory_profile_encoding() noexcept {
  static const std::array<std::uint8_t, kEncodedAttentionProfileSize> encoded = [] {
    std::array<std::uint8_t, kEncodedAttentionProfileSize> result{};
    static_cast<void>(encode_attention_profile(kFactoryAttentionProfile, result));
    return result;
  }();
  return encoded;
}

}  // namespace

AttentionProfileStatus validate_attention_profile(const AttentionProfile& profile) noexcept {
  if (!valid_increasing(profile.carbon_dioxide) || !valid_unsigned_increasing(profile.tvoc) ||
      !valid_index_bands(profile.voc_index) || !valid_index_bands(profile.nox_index) ||
      !valid_increasing(profile.pm2_5) || !valid_increasing(profile.pm10) ||
      !valid_increasing(profile.formaldehyde) ||
      profile.formaldehyde.poor_upper > kMaximumFormaldehydeThresholdPpb ||
      !valid_bidirectional(profile.temperature, false) ||
      !valid_bidirectional(profile.relative_humidity, true)) {
    return AttentionProfileStatus::invalid_thresholds;
  }
  if (!valid_window(profile.particulate_window_seconds)) {
    return AttentionProfileStatus::invalid_window;
  }
  if (profile.worsening_dwell_seconds > kMaximumAttentionDwellSeconds ||
      profile.recovery_dwell_seconds > kMaximumAttentionDwellSeconds) {
    return AttentionProfileStatus::invalid_dwell;
  }
  const AttentionRecoveryMargins& margin = profile.recovery_margin;
  if (!valid_margin(margin.carbon_dioxide, minimum_increasing_gap(profile.carbon_dioxide)) ||
      !valid_margin(margin.pm2_5, minimum_increasing_gap(profile.pm2_5)) ||
      !valid_margin(margin.pm10, minimum_increasing_gap(profile.pm10)) ||
      !valid_margin(margin.formaldehyde, minimum_increasing_gap(profile.formaldehyde)) ||
      !valid_margin(margin.tvoc, minimum_unsigned_gap(profile.tvoc)) ||
      !valid_margin(margin.voc_index, minimum_unsigned_gap(profile.voc_index)) ||
      !valid_margin(margin.nox_index, minimum_unsigned_gap(profile.nox_index)) ||
      margin.voc_index > static_cast<float>(profile.voc_index.good_upper - 1U) ||
      margin.nox_index > static_cast<float>(profile.nox_index.good_upper - 1U) ||
      !valid_margin(margin.temperature, minimum_bidirectional_gap(profile.temperature)) ||
      !valid_margin(margin.relative_humidity,
                    minimum_bidirectional_gap(profile.relative_humidity))) {
    return AttentionProfileStatus::invalid_recovery_margin;
  }
  if (!valid_factor_order(profile.factor_order)) {
    return AttentionProfileStatus::invalid_factor_order;
  }
  return valid_actions(profile) ? AttentionProfileStatus::ok
                                : AttentionProfileStatus::invalid_action_mapping;
}

AttentionProfileStatus encode_attention_profile(
    const AttentionProfile& profile,
    const std::span<std::uint8_t, kEncodedAttentionProfileSize> output) noexcept {
  const AttentionProfileStatus validation = validate_attention_profile(profile);
  if (validation != AttentionProfileStatus::ok) {
    return validation;
  }
  ProfileEncoder encoder{output};
  encoder.u8(kEncodedProfileVersion);
  encode_increasing(encoder, profile.carbon_dioxide);
  encode_unsigned_increasing(encoder, profile.tvoc);
  encode_unsigned_increasing(encoder, profile.voc_index);
  encode_unsigned_increasing(encoder, profile.nox_index);
  encode_increasing(encoder, profile.pm2_5);
  encode_increasing(encoder, profile.pm10);
  encode_increasing(encoder, profile.formaldehyde);
  encode_bidirectional(encoder, profile.temperature);
  encode_bidirectional(encoder, profile.relative_humidity);
  encoder.float32(profile.recovery_margin.carbon_dioxide);
  encoder.float32(profile.recovery_margin.pm2_5);
  encoder.float32(profile.recovery_margin.pm10);
  encoder.float32(profile.recovery_margin.formaldehyde);
  encoder.float32(profile.recovery_margin.tvoc);
  encoder.float32(profile.recovery_margin.temperature);
  encoder.float32(profile.recovery_margin.relative_humidity);
  encoder.float32(profile.recovery_margin.voc_index);
  encoder.float32(profile.recovery_margin.nox_index);
  encoder.u16(profile.particulate_window_seconds);
  encoder.u16(profile.worsening_dwell_seconds);
  encoder.u16(profile.recovery_dwell_seconds);
  for (const FactorId factor : profile.factor_order) {
    encoder.u8(static_cast<std::uint8_t>(factor));
  }
  for (const ActionId action : profile.factor_actions) {
    encoder.u8(static_cast<std::uint8_t>(action));
  }
  return encoder.size() == output.size() ? AttentionProfileStatus::ok
                                         : AttentionProfileStatus::invalid_size;
}

AttentionProfileStatus decode_attention_profile(const std::span<const std::uint8_t> encoded,
                                                AttentionProfile& output) noexcept {
  if (encoded.size() != kEncodedAttentionProfileSize) {
    return AttentionProfileStatus::invalid_size;
  }
  ProfileDecoder decoder{encoded};
  if (decoder.u8() != kEncodedProfileVersion) {
    return AttentionProfileStatus::unsupported_version;
  }
  AttentionProfile candidate{};
  candidate.carbon_dioxide = decode_increasing(decoder);
  candidate.tvoc = decode_unsigned_increasing(decoder);
  candidate.voc_index = decode_unsigned_increasing(decoder);
  candidate.nox_index = decode_unsigned_increasing(decoder);
  candidate.pm2_5 = decode_increasing(decoder);
  candidate.pm10 = decode_increasing(decoder);
  candidate.formaldehyde = decode_increasing(decoder);
  candidate.temperature = decode_bidirectional(decoder);
  candidate.relative_humidity = decode_bidirectional(decoder);
  candidate.recovery_margin = {.carbon_dioxide = decoder.float32(),
                               .pm2_5 = decoder.float32(),
                               .pm10 = decoder.float32(),
                               .formaldehyde = decoder.float32(),
                               .tvoc = decoder.float32(),
                               .temperature = decoder.float32(),
                               .relative_humidity = decoder.float32(),
                               .voc_index = decoder.float32(),
                               .nox_index = decoder.float32()};
  candidate.particulate_window_seconds = decoder.u16();
  candidate.worsening_dwell_seconds = decoder.u16();
  candidate.recovery_dwell_seconds = decoder.u16();
  for (FactorId& factor : candidate.factor_order) {
    factor = static_cast<FactorId>(decoder.u8());
  }
  for (ActionId& action : candidate.factor_actions) {
    action = static_cast<ActionId>(decoder.u8());
  }
  if (decoder.size() != encoded.size()) {
    return AttentionProfileStatus::invalid_size;
  }
  const AttentionProfileStatus validation = validate_attention_profile(candidate);
  if (validation == AttentionProfileStatus::ok) {
    output = candidate;
  }
  return validation;
}

bool attention_profile_is_factory(const AttentionProfile& profile) noexcept {
  return profile == kFactoryAttentionProfile;
}

std::size_t attention_factor_index(const FactorId factor) noexcept {
  const std::size_t raw = static_cast<std::size_t>(factor);
  return raw >= static_cast<std::size_t>(FactorId::pm2_5) &&
                 raw <= static_cast<std::size_t>(FactorId::temperature_low)
             ? raw - 1U
             : kInvalidFactorIndex;
}

ActionId factory_action_for_factor(const FactorId factor) noexcept {
  const std::size_t index = attention_factor_index(factor);
  return index < kFactoryAttentionProfile.factor_actions.size()
             ? kFactoryAttentionProfile.factor_actions[index]
             : ActionId::none;
}

ConfigurationRegistryStatus register_attention_configuration(
    ConfigurationRegistry& registry) noexcept {
  const auto& encoded = factory_profile_encoding();
  return registry.register_setting({
      .id = SettingId::evaluator_attention_profile,
      .key = "evaluator.attention_profile",
      .type = SettingValueType::structured,
      .default_value = encoded,
      .minimum_size = static_cast<std::uint16_t>(encoded.size()),
      .maximum_size = static_cast<std::uint16_t>(encoded.size()),
      .allowed_values = {},
      .value_validator = validate_encoded_profile,
      .mutability = SettingMutability::live,
      .sensitivity = SettingSensitivity::non_secret,
      .disclosure = SettingDisclosure::expert,
  });
}

bool read_attention_profile(const ConfigurationSnapshot& snapshot,
                            AttentionProfile& output) noexcept {
  const ConfigurationEntry* const entry =
      find_configuration_entry(snapshot, SettingId::evaluator_attention_profile);
  return entry != nullptr && entry->type == SettingValueType::structured &&
         decode_attention_profile(snapshot.value(*entry), output) == AttentionProfileStatus::ok;
}

const char* to_string(const AttentionProfileStatus status) noexcept {
  switch (status) {
    case AttentionProfileStatus::ok:
      return "ok";
    case AttentionProfileStatus::invalid_size:
      return "invalid_size";
    case AttentionProfileStatus::unsupported_version:
      return "unsupported_version";
    case AttentionProfileStatus::invalid_thresholds:
      return "invalid_thresholds";
    case AttentionProfileStatus::invalid_window:
      return "invalid_window";
    case AttentionProfileStatus::invalid_dwell:
      return "invalid_dwell";
    case AttentionProfileStatus::invalid_recovery_margin:
      return "invalid_recovery_margin";
    case AttentionProfileStatus::invalid_factor_order:
      return "invalid_factor_order";
    case AttentionProfileStatus::invalid_action_mapping:
      return "invalid_action_mapping";
  }
  return "invalid_thresholds";
}

static_assert(kEncodedAttentionProfileSize ==
              1U + (33U * 4U) + (9U * 4U) + 6U + kAttentionFactorCount + kAttentionFactorCount);

}  // namespace enenra::core
