#pragma once

/// @file
/// @brief Fixed-capacity canonical source selection.

#include <array>
#include <cstddef>
#include <cstdint>

#include "enenra/core/metric.h"
#include "enenra/core/profile_capacity.h"

namespace enenra::core {

enum class AggregatorStatus : std::uint8_t {
  ok,
  full,
  invalid_descriptor,
  invalid_source_id,
  duplicate_preference_rank,
  duplicate_source,
  unknown_source,
  type_mismatch,
  invalid_value,
  invalid_quality,
  out_of_order,
};

/// Compact station-composition ordinal. Lower values are preferred.
using SourcePreferenceRank = std::uint16_t;

struct CanonicalResult {
  Metric metric{};
  bool source_changed{};
  std::uint64_t previous_source_instance_id{};
  std::uint64_t selected_source_instance_id{};
  std::uint64_t preferred_source_instance_id{};
  bool using_fallback{};
};

class Aggregator {
 public:
  [[nodiscard]] AggregatorStatus add_source(const SourceCapabilityDescriptor& descriptor,
                                            std::uint64_t source_instance_id,
                                            SourcePreferenceRank preference_rank) noexcept;
  [[nodiscard]] AggregatorStatus ingest(const Metric& raw_metric) noexcept;
  void set_driver_state(std::uint64_t source_instance_id, DriverState state) noexcept;
  [[nodiscard]] CanonicalResult canonical(CapabilityId capability, MonotonicTimeMs now_ms) noexcept;
  [[nodiscard]] std::size_t source_count() const noexcept { return source_count_; }

 private:
  struct SourceSlot {
    SourceCapabilityDescriptor descriptor{};
    std::uint64_t source_instance_id{};
    SourcePreferenceRank preference_rank{};
    DriverState driver_state{DriverState::detected};
    Metric last_metric{};
    bool has_metric{};
  };

  [[nodiscard]] SourceSlot* find_source(CapabilityId capability,
                                        std::uint64_t source_instance_id) noexcept;
  [[nodiscard]] const SourceSlot* find_source(CapabilityId capability,
                                              std::uint64_t source_instance_id) const noexcept;
  [[nodiscard]] const SourceSlot* select(CapabilityId capability,
                                         MonotonicTimeMs now_ms) const noexcept;
  [[nodiscard]] const SourceSlot* preferred(CapabilityId capability) const noexcept;

  std::array<SourceSlot, kSensorSourceCapacity> sources_{};
  std::array<std::uint64_t, static_cast<std::size_t>(CapabilityId::count)> selected_sources_{};
  std::array<std::uint64_t, static_cast<std::size_t>(CapabilityId::count)> last_selected_sources_{};
  std::size_t source_count_{};
};

}  // namespace enenra::core
