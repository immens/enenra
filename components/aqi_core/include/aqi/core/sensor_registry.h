#pragma once

/// @file
/// @brief Fixed-capacity registry and serialized matching for sensor providers.

#include <cstddef>
#include <cstdint>
#include <span>

#include "aqi/core/metric.h"
#include "aqi/core/sensor_driver.h"

namespace aqi::core {

inline constexpr std::size_t kMaximumSensorDriverProviders = 8;

enum class ProviderRegistryStatus : std::uint8_t {
  ok,
  duplicate_provider,
  capacity_exceeded,
  sealed,
};

struct ProviderProbeResult {
  ProbeResult probe{};
  // Non-owning and non-null only after a positive match. The registered
  // provider must outlive the registry and the complete probe/create sequence.
  ISensorDriverProvider* matched_provider{};
  std::uint8_t attempted_provider_count{};
  std::uint8_t failed_provider_count{};
};

/// Stores statically owned providers and serializes one bounded match operation.
/// Registration order is deterministic and becomes immutable on the first probe.
class SensorProviderRegistry {
 public:
  /// Registration is available until the first probe. Duplicate objects,
  /// capacity exhaustion, and late registration return distinct statuses.
  [[nodiscard]] ProviderRegistryStatus register_provider(ISensorDriverProvider& provider) noexcept;
  /// The non-owning view storage remains valid for the registry lifetime.
  /// A previously returned view retains its original length if more providers
  /// are registered before the registry is sealed.
  [[nodiscard]] std::span<ISensorDriverProvider* const> providers() const noexcept;

  /// Starts one serialized match. Candidates are attempted in registration
  /// order only when they declare the exact endpoint. A failed candidate is
  /// counted and does not prevent later candidates from matching.
  [[nodiscard]] ProviderProbeResult begin_probe(ProbeEndpoint endpoint,
                                                MonotonicTimeMs now_ms) noexcept;
  /// Advances the active candidate once. Calling this without a pending probe
  /// returns invalid_state and does not create or select a provider.
  [[nodiscard]] ProviderProbeResult step_probe(II2cBus& bus, MonotonicTimeMs now_ms) noexcept;

  /// Delegates creation only to the provider selected by a positive match.
  /// The provider owns the returned driver and defines its lifetime.
  [[nodiscard]] ISensorDriver* create(II2cBus& bus) noexcept;

 private:
  [[nodiscard]] ProviderProbeResult begin_next_provider(MonotonicTimeMs now_ms) noexcept;
  [[nodiscard]] static bool supports_endpoint(const ISensorDriverProvider& provider,
                                              ProbeEndpoint endpoint) noexcept;
  void accept_provider_result(ISensorDriverProvider& provider, const ProbeResult& probe) noexcept;
  void record_failed_provider(OperationStatus status) noexcept;

  BoundedVector<ISensorDriverProvider*, kMaximumSensorDriverProviders> providers_{};
  ProbeEndpoint endpoint_{};
  std::size_t next_provider_index_{};
  ISensorDriverProvider* active_provider_{};
  ISensorDriverProvider* matched_provider_{};
  ProviderProbeResult result_{};
  OperationStatus last_failure_{OperationStatus::invalid_state};
  bool sealed_{};
};

}  // namespace aqi::core
