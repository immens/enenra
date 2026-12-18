#include "enenra/peripherals/veml7700.h"

#include <array>
#include <limits>

namespace enenra::peripherals {
namespace {
constexpr std::uint16_t kExpectedId = 0xC481;     // 0x20 write-address option / device ID 0x81.
constexpr std::uint16_t kConfiguration = 0x1800;  // Gain 1/4, 100 ms, enabled, no interrupts.
constexpr float kLuxPerCount = 0.2688F;
constexpr core::MonotonicTimeMs kSampleIntervalMs = 1'000;
constexpr core::MonotonicTimeMs kRetryMs = 30'000;
// Conservative bench margin: two integration periods plus Vishay's 2.5 ms wake-up time.
constexpr core::MonotonicTimeMs kSettlingMs = 203;

[[nodiscard]] float lux(const std::uint16_t raw) noexcept {
  const float linear = static_cast<float>(raw) * kLuxPerCount;
  if (linear <= 1'000.0F) {
    return linear;
  }
  // Vishay application note 84323, low-gain high-light correction (Horner form).
  return (((6.0135e-13F * linear - 9.3924e-9F) * linear + 8.1488e-5F) * linear + 1.0023F) * linear;
}
}  // namespace

void Veml7700::start(const core::MonotonicTimeMs now_ms) noexcept {
  snapshot_ = {};
  snapshot_.state = core::AmbientLightState::initializing;
  phase_ = Phase::identify;
  next_action_ms_ = now_ms;
}

void Veml7700::start_conversion(core::II2cBus& bus,
                                core::MonotonicTimeMs (&now_ms)() noexcept) noexcept {
  start(now_ms());
  // Each successful setup transaction advances one phase. Never spin on a retry or wait.
  while (phase_ != Phase::sample) {
    const auto previous = phase_;
    const auto now = now_ms();
    service(bus, now);
    if (phase_ <= previous || next_action_ms_ > now) {
      return;
    }
  }
}

void Veml7700::fail(const core::OperationError error, const core::MonotonicTimeMs now_ms) noexcept {
  snapshot_.state = core::AmbientLightState::unavailable;
  snapshot_.last_error = error;
  snapshot_.last_failure = error;
  snapshot_.last_failure_ms = now_ms;
  if (snapshot_.error_count != std::numeric_limits<std::uint32_t>::max()) {
    ++snapshot_.error_count;
  }
  phase_ = Phase::identify;
  next_action_ms_ = core::monotonic_deadline_after(now_ms, kRetryMs);
}

Veml7700::Request Veml7700::request(const Phase phase) noexcept {
  switch (phase) {
    case Phase::identify:
      return {.reg = 0x07, .context = core::OperationContext::identity};
    case Phase::configure:
      return {.setting = kConfiguration | 1U, .writing = true};
    case Phase::power_saving:
      return {.reg = 0x03, .writing = true};
    case Phase::enable:
      return {.setting = kConfiguration, .writing = true};
    case Phase::verify:
      return {};
    case Phase::verify_power:
      return {.reg = 0x03};
    case Phase::sample:
      return {.reg = 0x04, .context = core::OperationContext::measurement};
  }
  return {};
}

void Veml7700::service(core::II2cBus& bus, const core::MonotonicTimeMs now_ms) noexcept {
  if (snapshot_.state == core::AmbientLightState::disabled || now_ms < next_action_ms_) {
    return;
  }
  const auto [reg, setting, context, writing] = request(phase_);
  const std::array<std::uint8_t, 3> command{reg, static_cast<std::uint8_t>(setting & 0xFFU),
                                            static_cast<std::uint8_t>(setting >> 8U)};
  std::array<std::uint8_t, 2> response{};
  const core::IoResult result =
      writing ? bus.write(kAddress, command)
              : bus.write_read(kAddress, std::span<const std::uint8_t>{command}.first(1), response);
  if (result.status != core::IoStatus::ok) {
    fail(core::operation_error(core::map_io_status(result.status), context, result.detail,
                               writing ? core::IoOperation::write : core::IoOperation::write_read),
         now_ms);
    return;
  }
  const auto value =
      static_cast<std::uint16_t>(response[0] | (static_cast<std::uint16_t>(response[1]) << 8U));
  next_action_ms_ = now_ms;
  switch (phase_) {
    case Phase::identify:
      snapshot_.device_id = value;
      snapshot_.identified = value == kExpectedId;
      if (!snapshot_.identified) {
        fail(core::operation_error(core::OperationStatus::no_match, context, value,
                                   core::IoOperation::write_read),
             now_ms);
        return;
      }
      snapshot_.state = core::AmbientLightState::initializing;
      phase_ = Phase::configure;
      break;
    case Phase::configure:
      phase_ = Phase::power_saving;
      break;
    case Phase::power_saving:
      phase_ = Phase::enable;
      break;
    case Phase::enable:
      phase_ = Phase::verify;
      break;
    case Phase::verify:
    case Phase::verify_power:
      if (value != (phase_ == Phase::verify ? kConfiguration : 0U)) {
        fail(core::operation_error(core::OperationStatus::configuration_mismatch, context, value,
                                   core::IoOperation::write_read),
             now_ms);
        return;
      }
      if (phase_ == Phase::verify) {
        phase_ = Phase::verify_power;
      } else {
        phase_ = Phase::sample;
        next_action_ms_ = core::monotonic_deadline_after(now_ms, kSettlingMs);
      }
      break;
    case Phase::sample:
      snapshot_.raw = value;
      snapshot_.illuminance_lux = lux(value);
      snapshot_.saturated = value == std::numeric_limits<std::uint16_t>::max();
      snapshot_.has_sample = true;
      snapshot_.sampled_ms = now_ms;
      snapshot_.state = core::AmbientLightState::operational;
      snapshot_.last_error = {};
      next_action_ms_ = core::monotonic_deadline_after(now_ms, kSampleIntervalMs);
      break;
  }
}
}  // namespace enenra::peripherals
