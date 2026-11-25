#include "enenra/core/sensor_registry.h"

#include <algorithm>

namespace enenra::core {

ProviderRegistryStatus SensorProviderRegistry::register_provider(
    ISensorDriverProvider& provider) noexcept {
  if (sealed_) {
    return ProviderRegistryStatus::sealed;
  }
  for (ISensorDriverProvider* const registered : providers_.values()) {
    if (registered == &provider) {
      return ProviderRegistryStatus::duplicate_provider;
    }
  }
  if (!providers_.push_back(&provider)) {
    return ProviderRegistryStatus::capacity_exceeded;
  }
  return ProviderRegistryStatus::ok;
}

std::span<ISensorDriverProvider* const> SensorProviderRegistry::providers() const noexcept {
  return providers_.values();
}

ProviderProbeResult SensorProviderRegistry::begin_probe(const ProbeEndpoint endpoint,
                                                        const MonotonicTimeMs now_ms) noexcept {
  if (active_provider_ != nullptr && result_.probe.state == ProbeState::pending) {
    ProviderProbeResult invalid = result_;
    invalid.probe.state = ProbeState::failed;
    invalid.probe.status = OperationStatus::invalid_state;
    invalid.matched_provider = nullptr;
    return invalid;
  }

  sealed_ = true;
  endpoint_ = endpoint;
  next_provider_index_ = 0;
  active_provider_ = nullptr;
  matched_provider_ = nullptr;
  result_ = {};
  last_failure_ = OperationStatus::invalid_state;
  return begin_next_provider(now_ms);
}

ProviderProbeResult SensorProviderRegistry::step_probe(II2cBus& bus,
                                                       const MonotonicTimeMs now_ms) noexcept {
  if (active_provider_ == nullptr || result_.probe.state != ProbeState::pending) {
    ProviderProbeResult invalid = result_;
    invalid.probe.state = ProbeState::failed;
    invalid.probe.status = OperationStatus::invalid_state;
    invalid.matched_provider = nullptr;
    return invalid;
  }

  ISensorDriverProvider* const provider = active_provider_;
  const ProbeResult probe = provider->step_probe(bus, now_ms);
  accept_provider_result(*provider, probe);
  if (probe.state == ProbeState::pending || probe.state == ProbeState::matched) {
    return result_;
  }
  return begin_next_provider(now_ms);
}

ISensorDriver* SensorProviderRegistry::create(II2cBus& bus) noexcept {
  if (matched_provider_ == nullptr || result_.probe.state != ProbeState::matched) {
    return nullptr;
  }
  bool& claimed = claimed_[next_provider_index_ - 1U];
  if (claimed) {
    return nullptr;
  }
  ISensorDriver* const driver = matched_provider_->create(bus);
  claimed = driver != nullptr;
  return driver;
}

ProviderProbeResult SensorProviderRegistry::begin_next_provider(
    const MonotonicTimeMs now_ms) noexcept {
  while (next_provider_index_ < providers_.size()) {
    const std::size_t index = next_provider_index_++;
    ISensorDriverProvider* const provider = providers_[index];
    if (claimed_[index] || !supports_endpoint(*provider, endpoint_)) {
      continue;
    }

    ++result_.attempted_provider_count;
    active_provider_ = provider;
    const ProbeResult probe = provider->begin_probe(endpoint_, now_ms);
    accept_provider_result(*provider, probe);
    if (probe.state == ProbeState::pending || probe.state == ProbeState::matched) {
      return result_;
    }
  }

  active_provider_ = nullptr;
  matched_provider_ = nullptr;
  result_.matched_provider = nullptr;
  result_.probe = {};
  if (result_.failed_provider_count == 0) {
    result_.probe.state = ProbeState::no_match;
    result_.probe.status = OperationStatus::no_match;
  } else {
    result_.probe.state = ProbeState::failed;
    result_.probe.status = last_failure_;
  }
  return result_;
}

bool SensorProviderRegistry::supports_endpoint(const ISensorDriverProvider& provider,
                                               const ProbeEndpoint endpoint) noexcept {
  return std::ranges::any_of(provider.endpoints(), [endpoint](const ProbeEndpoint supported) {
    return supported.bus_id == endpoint.bus_id && supported.address == endpoint.address;
  });
}

void SensorProviderRegistry::accept_provider_result(ISensorDriverProvider& provider,
                                                    const ProbeResult& probe) noexcept {
  result_.probe = probe;
  result_.matched_provider = nullptr;
  switch (probe.state) {
    case ProbeState::pending:
      return;
    case ProbeState::matched:
      active_provider_ = nullptr;
      matched_provider_ = &provider;
      result_.matched_provider = &provider;
      return;
    case ProbeState::failed:
      active_provider_ = nullptr;
      record_failed_provider(probe.status);
      return;
    case ProbeState::idle:
      active_provider_ = nullptr;
      record_failed_provider(OperationStatus::invalid_state);
      return;
    case ProbeState::no_match:
      active_provider_ = nullptr;
      return;
  }
}

void SensorProviderRegistry::record_failed_provider(const OperationStatus status) noexcept {
  ++result_.failed_provider_count;
  last_failure_ = status;
}

}  // namespace enenra::core
