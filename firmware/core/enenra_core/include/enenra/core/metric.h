#pragma once

/// @file
/// @brief Bounded metric, provenance, quality, and capability value types.

#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <string_view>

namespace enenra::core {

using MonotonicTimeMs = std::uint64_t;
using CapabilityMask = std::uint64_t;

/// Builds a future monotonic deadline without unsigned wrap.
///
/// A result at the representation maximum remains a valid far-future sentinel. This function owns
/// no storage and is safe in every task context.
[[nodiscard]] constexpr MonotonicTimeMs monotonic_deadline_after(
    const MonotonicTimeMs now_ms, const MonotonicTimeMs delay_ms) noexcept {
  constexpr MonotonicTimeMs maximum = std::numeric_limits<MonotonicTimeMs>::max();
  return delay_ms > maximum - now_ms ? maximum : now_ms + delay_ms;
}

/// Returns elapsed monotonic time, or the maximum value for a backward discontinuity.
[[nodiscard]] constexpr MonotonicTimeMs monotonic_elapsed(const MonotonicTimeMs now_ms,
                                                          const MonotonicTimeMs since_ms) noexcept {
  return now_ms >= since_ms ? now_ms - since_ms : std::numeric_limits<MonotonicTimeMs>::max();
}

enum class CapabilityId : std::uint8_t {
  carbon_dioxide,
  temperature,
  relative_humidity,
  atmospheric_pressure,
  pm_mass_concentration_1_0,
  pm_mass_concentration_2_5,
  pm_mass_concentration_4_0,
  pm_mass_concentration_10,
  pm_number_concentration_0_5,
  pm_number_concentration_1_0,
  pm_number_concentration_2_5,
  pm_number_concentration_4_0,
  pm_number_concentration_10,
  typical_particle_size,
  total_volatile_organic_compounds,
  equivalent_carbon_dioxide,
  absolute_humidity,
  co2_condition,
  particulate_condition,
  voc_condition,
  comfort_condition,
  overall_attention,
  dominant_factor,
  primary_action,
  voc_index,
  nox_index,
  nox_condition,
  formaldehyde,
  formaldehyde_condition,
  count,
};

enum class ValueType : std::uint8_t {
  float32,
  uint32,
  condition_level,
  factor_id,
  action_id,
};

enum class CanonicalUnit : std::uint8_t {
  none,
  parts_per_million,
  degrees_celsius,
  relative_humidity_percent,
  hectopascals,
  micrograms_per_cubic_metre,
  particles_per_cubic_centimetre,
  micrometres,
  parts_per_billion,
  grams_per_cubic_metre,
  index_points,
};

enum class MetricKind : std::uint8_t {
  raw,
  canonical,
  derived,
  diagnostic,
};

enum class MetricQuality : std::uint8_t {
  valid,
  degraded,
  stale,
  invalid,
  unavailable,
};

enum class QualityReason : std::uint8_t {
  none,
  warming_up,
  warming_window,
  partial_inputs,
  input_degraded,
  input_stale,
  input_invalid,
  input_unavailable,
  no_current_input,
  transport_error,
  crc_error,
  accuracy_not_guaranteed,
};

enum class ConditionLevel : std::uint8_t {
  good,
  fair,
  poor,
  very_poor,
};

enum class FactorId : std::uint8_t {
  none,
  pm2_5,
  pm10,
  formaldehyde,
  carbon_dioxide,
  nox_index,
  voc_index,
  tvoc,
  // Directional causes of comfort_condition, not additional sensor capabilities.
  humidity_high,
  humidity_low,
  temperature_high,
  temperature_low,
};

enum class ActionId : std::uint8_t {
  none,
  improve_ventilation_if_outdoor_air_allows,
  reduce_particle_sources,
  reduce_voc_sources_and_ventilate_if_outdoor_air_allows,
  warm_room,
  cool_room,
  increase_humidity_cautiously,
  reduce_humidity,
  reduce_combustion_sources_and_ventilate_if_outdoor_air_allows,
  reduce_formaldehyde_sources_and_ventilate_if_outdoor_air_allows,
};

enum class DriverState : std::uint8_t {
  detected,
  initializing,
  operational,
  degraded,
  failed,
  unavailable,
};

struct MetricValue {
  ValueType type{ValueType::float32};
  float float32_value{};
  std::uint32_t uint32_value{};
  ConditionLevel condition_value{ConditionLevel::good};
  FactorId factor_value{FactorId::none};
  ActionId action_value{ActionId::none};

  [[nodiscard]] static constexpr MetricValue from_float(const float value) noexcept {
    MetricValue result{};
    result.type = ValueType::float32;
    result.float32_value = value;
    return result;
  }

  [[nodiscard]] static constexpr MetricValue from_uint32(const std::uint32_t value) noexcept {
    MetricValue result{};
    result.type = ValueType::uint32;
    result.uint32_value = value;
    return result;
  }

  [[nodiscard]] static constexpr MetricValue from_condition(const ConditionLevel value) noexcept {
    MetricValue result{};
    result.type = ValueType::condition_level;
    result.condition_value = value;
    return result;
  }

  [[nodiscard]] static constexpr MetricValue from_factor(const FactorId value) noexcept {
    MetricValue result{};
    result.type = ValueType::factor_id;
    result.factor_value = value;
    return result;
  }

  [[nodiscard]] static constexpr MetricValue from_action(const ActionId value) noexcept {
    MetricValue result{};
    result.type = ValueType::action_id;
    result.action_value = value;
    return result;
  }
};

struct MetricProvenance {
  std::string_view producer_id;
  std::uint64_t source_instance_id{};
  CapabilityMask contributor_mask{};
  /// Additional unique source identities for a bounded multi-input derivation.
  /// The primary source remains in source_instance_id for raw/canonical compatibility.
  std::array<std::uint64_t, 3> additional_source_instance_ids{};
};

struct Metric {
  CapabilityId capability{CapabilityId::carbon_dioxide};
  MetricValue value{};
  MonotonicTimeMs timestamp_ms{};
  MetricQuality quality{MetricQuality::unavailable};
  QualityReason reason{QualityReason::input_unavailable};
  MetricKind kind{MetricKind::raw};
  MetricProvenance provenance{};
  bool has_value{};
};

struct CapabilityDescriptor {
  CapabilityId id;
  ValueType value_type;
  CanonicalUnit unit;
  std::string_view stable_id;
};

struct SourceCapabilityDescriptor {
  CapabilityId capability;
  std::string_view source_id;
  ValueType value_type;
  MonotonicTimeMs freshness_ms;
  std::string_view evidence_id;
};

enum class ManufacturerSerialFormat : std::uint8_t {
  none,
  numeric,
  text,
};

/// Complete allocation-free manufacturer serial evidence.
///
/// The 32-byte text capacity covers the longest representation in the current
/// supported sensor set. Text is length-delimited and need not consume storage
/// for a terminator; text_view() always refers to this object's own storage.
struct ManufacturerSerial {
  static constexpr std::size_t kMaximumTextLength = 32;

  [[nodiscard]] static constexpr ManufacturerSerial from_numeric(
      const std::uint64_t value) noexcept {
    ManufacturerSerial serial{};
    if (value != 0U) {
      serial.format = ManufacturerSerialFormat::numeric;
      serial.numeric_value = value;
    }
    return serial;
  }

  [[nodiscard]] static constexpr ManufacturerSerial from_text(
      const std::string_view value) noexcept {
    ManufacturerSerial serial{};
    if (value.empty() || value.size() > serial.text_value.size()) {
      return serial;
    }
    serial.format = ManufacturerSerialFormat::text;
    serial.text_length = static_cast<std::uint8_t>(value.size());
    for (std::size_t index = 0; index < value.size(); ++index) {
      serial.text_value[index] = value[index];
    }
    return serial;
  }

  [[nodiscard]] constexpr bool has_value() const noexcept {
    return format != ManufacturerSerialFormat::none;
  }

  [[nodiscard]] constexpr std::string_view text_view() const noexcept {
    return format == ManufacturerSerialFormat::text
               ? std::string_view{text_value.data(), text_length}
               : std::string_view{};
  }

  ManufacturerSerialFormat format{ManufacturerSerialFormat::none};
  std::uint8_t text_length{};
  std::uint64_t numeric_value{};
  std::array<char, kMaximumTextLength> text_value{};

  friend constexpr bool operator==(const ManufacturerSerial&,
                                   const ManufacturerSerial&) noexcept = default;
};

struct FirmwareVersion {
  std::uint8_t major{};
  std::uint8_t minor{};
  bool available{};

  friend constexpr bool operator==(const FirmwareVersion&,
                                   const FirmwareVersion&) noexcept = default;
};

struct DriverIdentity {
  /// Stable, statically stored, NUL-terminated driver-family identifier.
  const char* driver_type{"unknown"};
  std::string_view manufacturer;
  std::string_view model;
  ManufacturerSerial manufacturer_serial{};
  FirmwareVersion firmware_version{};
  std::uint8_t bus_id;
  std::uint8_t address;
  std::uint64_t instance_id;
};

[[nodiscard]] constexpr CapabilityMask capability_bit(const CapabilityId capability) noexcept {
  const auto index = static_cast<std::uint8_t>(capability);
  return index < 64U ? CapabilityMask{1} << index : CapabilityMask{};
}

/// Adds one unique non-zero source identity to fixed provenance storage.
/// Returns false only when the bounded four-source capacity is exhausted.
[[nodiscard]] bool append_provenance_source(MetricProvenance& provenance,
                                            std::uint64_t source_instance_id) noexcept;

/// Merges contributor identities and the capability mask without changing producer_id.
/// Returns false only when the bounded four-source capacity is exhausted.
[[nodiscard]] bool merge_provenance(MetricProvenance& destination,
                                    const MetricProvenance& source) noexcept;

[[nodiscard]] const CapabilityDescriptor& capability_descriptor(CapabilityId id) noexcept;
[[nodiscard]] bool is_known_capability(CapabilityId id) noexcept;
/// Applies only the versioned capability-wide semantic domain. Source-specific
/// protocol validation and initial quality classification remain producer-owned.
[[nodiscard]] bool metric_value_is_valid_for_capability(CapabilityId capability,
                                                        const MetricValue& value) noexcept;
[[nodiscard]] bool is_current(MetricQuality quality) noexcept;
[[nodiscard]] bool is_driver_eligible(DriverState state) noexcept;
[[nodiscard]] std::string_view to_string(CapabilityId value) noexcept;
[[nodiscard]] std::string_view to_string(CanonicalUnit value) noexcept;
[[nodiscard]] std::string_view to_string(MetricQuality value) noexcept;
[[nodiscard]] std::string_view to_string(QualityReason value) noexcept;
[[nodiscard]] std::string_view to_string(DriverState value) noexcept;
[[nodiscard]] std::string_view to_string(ConditionLevel value) noexcept;
[[nodiscard]] std::string_view to_string(FactorId value) noexcept;
[[nodiscard]] std::string_view to_string(ActionId value) noexcept;
[[nodiscard]] std::string_view action_text(ActionId value) noexcept;

template <typename Value, std::size_t Capacity>
class BoundedVector {
 public:
  [[nodiscard]] constexpr bool push_back(const Value& value) noexcept {
    if (size_ >= Capacity) {
      return false;
    }
    values_[size_] = value;
    ++size_;
    return true;
  }

  constexpr void clear() noexcept { size_ = 0; }

  [[nodiscard]] constexpr std::size_t size() const noexcept { return size_; }
  [[nodiscard]] static constexpr std::size_t capacity() noexcept { return Capacity; }
  [[nodiscard]] constexpr bool empty() const noexcept { return size_ == 0; }
  [[nodiscard]] constexpr std::span<const Value> values() const noexcept {
    return std::span<const Value>{values_.data(), size_};
  }
  [[nodiscard]] constexpr std::span<Value> values() noexcept {
    return std::span<Value>{values_.data(), size_};
  }
  [[nodiscard]] constexpr const Value& operator[](const std::size_t index) const noexcept {
    return values_[index];
  }
  [[nodiscard]] constexpr Value& operator[](const std::size_t index) noexcept {
    return values_[index];
  }

 private:
  std::array<Value, Capacity> values_{};
  std::size_t size_{};
};

}  // namespace enenra::core
