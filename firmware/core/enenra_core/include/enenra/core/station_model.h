#pragma once

/// @file
/// @brief Fixed-capacity presentation-neutral current station view.

#include <cstddef>
#include <cstdint>

#include "enenra/core/attention.h"
#include "enenra/core/profile_capacity.h"
#include "enenra/core/sensor_driver.h"

namespace enenra::core {

inline constexpr std::size_t kMaximumStationCanonicalMetrics =
    static_cast<std::size_t>(CapabilityId::count);

enum class StationModelStatus : std::uint8_t {
  ok,
  invalid_state,
  invalid_expected_capabilities,
  invalid_device,
  duplicate_device,
  device_capacity_exceeded,
  invalid_metric,
  duplicate_metric,
  metric_capacity_exceeded,
  incomplete_snapshot,
};

/// One live positively identified device and its current driver health.
///
/// Manufacturer/model string views remain owned by the statically composed driver and must outlive
/// the StationModel. The manufacturer serial is copied into DriverIdentity's own bounded storage.
struct StationDeviceSnapshot {
  DriverIdentity identity{};
  DriverDiagnosticSnapshot health{};
};

/// One complete current generation consumed by presentation adapters.
///
/// Storage is owned by StationModel and remains valid until the next begin(), invalidate(), or
/// model destruction. Canonical metrics preserve their original timestamp, quality, reason, and
/// provenance; units remain resolved through capability_descriptor(). Raw competing metrics are
/// intentionally absent.
struct StationSnapshot {
  std::uint64_t generation{};
  MonotonicTimeMs created_at_ms{};
  CapabilityMask expected_capabilities{};
  BoundedVector<StationDeviceSnapshot, kAcceptedInventoryCapacity> devices{};
  BoundedVector<Metric, kMaximumStationCanonicalMetrics> canonical_metrics{};
  AttentionSnapshot attention{};

  [[nodiscard]] const StationDeviceSnapshot* find_device(std::uint64_t instance_id) const noexcept;
  [[nodiscard]] const Metric* find_canonical(CapabilityId capability) const noexcept;
};

/// Named generation inputs prevent swapping the two underlying uint64_t values at call sites.
struct StationGenerationContext {
  std::uint64_t generation{};
  MonotonicTimeMs created_at_ms{};
  CapabilityMask expected_capabilities{};
};

/// Transactional fixed-storage assembler for the current station view.
///
/// begin() immediately withdraws the previous generation. Any rejected input invalidates the
/// generation; current() remains null until finish() succeeds. Calls are serialized by common
/// orchestration and do not allocate, block, or retain caller-owned metric/device objects beyond
/// copying their bounded values.
class StationModel final {
 public:
  [[nodiscard]] StationModelStatus begin(const StationGenerationContext& generation,
                                         const AttentionSnapshot& attention) noexcept;
  [[nodiscard]] StationModelStatus add_device(const DriverIdentity& identity,
                                              const DriverDiagnosticSnapshot& health) noexcept;
  [[nodiscard]] StationModelStatus add_canonical(const Metric& metric) noexcept;
  [[nodiscard]] StationModelStatus finish(std::size_t expected_device_count,
                                          std::size_t expected_metric_count) noexcept;
  void invalidate() noexcept;

  /// Returns the complete current generation, or null while assembly is incomplete/invalid.
  [[nodiscard]] const StationSnapshot* current() const noexcept;

 private:
  [[nodiscard]] StationModelStatus fail(StationModelStatus status) noexcept;

  StationSnapshot snapshot_{};
  bool building_{};
  bool current_{};
};

}  // namespace enenra::core
