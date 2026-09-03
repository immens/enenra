#include "enenra/sensors/scd_calibration.h"

#include <array>

#include "enenra/sensors/sensirion_i2c.h"

namespace enenra::sensors {
namespace {
using core::MaintenanceOperation;
using core::MaintenanceState;
using core::OperationStatus;
constexpr core::MonotonicTimeMs kResumeTimeoutMs = 20'000;
constexpr core::MonotonicTimeMs kStopDelayMs = 506;
constexpr core::MonotonicTimeMs kFrcDelayMs = 406;
constexpr core::MonotonicTimeMs kPersistDelayMs = 806;
constexpr core::MonotonicTimeMs kResetDelayMs = 1'206;
constexpr core::MonotonicTimeMs kReinitDelayMs = 36;
constexpr std::uint16_t kReinitCommand = 0x3646;
}  // namespace

void ScdCalibration::reset() noexcept {
  diagnostic_ = {.state = MaintenanceState::idle, .last_result = {}};
  asc_ = {.last_read_error = core::operation_error(OperationStatus::not_ready,
                                                   core::OperationContext::configuration),
          .supported = true};
  parameters_ = {};
  next_ms_ = 0;
  phase_ = Phase::idle;
  read_only_ = false;
  stopped_ = false;
  verifying_ = false;
  needs_fresh_sample_ = false;
}

void ScdCalibration::seed_asc(const bool enabled, const core::MonotonicTimeMs checked_ms) noexcept {
  asc_ = {.checked_ms = checked_ms,
          .last_read_error = {},
          .supported = true,
          .available = true,
          .enabled = enabled};
}

void ScdCalibration::invalidate_asc() noexcept {
  asc_.available = false;
  asc_.last_read_error =
      core::operation_error(OperationStatus::not_ready, core::OperationContext::configuration);
}

void ScdCalibration::read_asc(const core::MonotonicTimeMs now_ms) noexcept {
  if (active()) {
    return;
  }
  read_only_ = true;
  verifying_ = false;
  phase_ = Phase::read_asc;
  next_ms_ = now_ms;
}

bool ScdCalibration::active() const noexcept { return phase_ != Phase::idle; }

bool ScdCalibration::blocks_acquisition() const noexcept {
  return active() && phase_ != Phase::prepare && phase_ != Phase::await_sample;
}

core::OperationStatus ScdCalibration::begin(const MaintenanceOperation operation,
                                            const core::MaintenanceParameters parameters,
                                            const core::MonotonicTimeMs now_ms) noexcept {
  if (operation != MaintenanceOperation::forced_recalibration &&
      operation != MaintenanceOperation::set_automatic_self_calibration &&
      (operation != MaintenanceOperation::factory_reset || profile_.reset == 0)) {
    return OperationStatus::unsupported;
  }
  if (active()) {
    return OperationStatus::busy;
  }
  if (needs_fresh_sample_) {
    return OperationStatus::not_ready;
  }
  if (!parameters.confirmed ||
      (operation == MaintenanceOperation::forced_recalibration &&
       (parameters.value < profile_.minimum_reference_ppm ||
        parameters.value > profile_.maximum_reference_ppm)) ||
      (operation == MaintenanceOperation::set_automatic_self_calibration && parameters.value > 1) ||
      (operation == MaintenanceOperation::factory_reset && parameters.value != 0)) {
    return OperationStatus::invalid_argument;
  }
  parameters_ = parameters;
  diagnostic_ = {.operation = operation,
                 .state = MaintenanceState::accepted,
                 .last_result = core::operation_error(OperationStatus::pending,
                                                      core::OperationContext::maintenance),
                 .requested_ms = now_ms};
  read_only_ = false;
  stopped_ = false;
  verifying_ = false;
  phase_ =
      operation == MaintenanceOperation::forced_recalibration ? Phase::prepare : Phase::dispatch;
  next_ms_ = core::monotonic_deadline_after(now_ms,
                                            phase_ == Phase::prepare ? profile_.preparation_ms : 0);
  diagnostic_.deadline_ms = core::monotonic_deadline_after(next_ms_, kResumeTimeoutMs);
  return OperationStatus::pending;
}

core::OperationError ScdCalibration::read_word(core::II2cBus& bus, const std::uint8_t address,
                                               std::uint16_t& value) noexcept {
  std::array<std::uint8_t, 3> bytes{};
  const auto result = bus.read(address, bytes);
  if (result.status != core::IoStatus::ok) {
    return core::map_io_error(result, core::OperationContext::maintenance);
  }
  std::array<std::uint16_t, 1> words{};
  const auto decoded = sensirion::decode_words(bytes, words);
  if (decoded != sensirion::DecodeStatus::ok) {
    return core::operation_error(decoded == sensirion::DecodeStatus::crc_mismatch
                                     ? OperationStatus::checksum_mismatch
                                     : OperationStatus::response_size_mismatch,
                                 core::OperationContext::maintenance);
  }
  value = words[0];
  return {};
}

void ScdCalibration::fail(const core::OperationError error,
                          const core::MonotonicTimeMs now_ms) noexcept {
  if (read_only_) {
    asc_.available = false;
    asc_.checked_ms = now_ms;
    asc_.last_read_error = error;
    asc_.last_read_error.context = core::OperationContext::configuration;
  } else {
    diagnostic_.state = MaintenanceState::failed;
    needs_fresh_sample_ = true;
    diagnostic_.last_result = error;
    diagnostic_.completed_ms = now_ms;
  }
  phase_ = Phase::idle;
}

void ScdCalibration::abort(const core::OperationError error,
                           const core::MonotonicTimeMs now_ms) noexcept {
  if (active()) {
    fail(error, now_ms);
  }
}

void ScdCalibration::sample_accepted(const core::MonotonicTimeMs now_ms) noexcept {
  needs_fresh_sample_ = false;
  if (phase_ == Phase::await_sample) {
    if (now_ms >= diagnostic_.deadline_ms) {
      fail(core::operation_error(OperationStatus::timeout, core::OperationContext::maintenance),
           now_ms);
      return;
    }
    diagnostic_.state = MaintenanceState::succeeded;
    diagnostic_.last_result = {};
    diagnostic_.completed_ms = now_ms;
    phase_ = Phase::idle;
  }
}

// The phases encode two manufacturer protocols, not a general command scripting framework.
// Endpoint then time matches the driver service convention; neither is interchangeable.
// NOLINTNEXTLINE(readability-function-cognitive-complexity,bugprone-easily-swappable-parameters)
bool ScdCalibration::service(core::II2cBus& bus, const std::uint8_t address,
                             const core::MonotonicTimeMs now_ms) noexcept {
  if (!active()) {
    return false;
  }
  if (!read_only_ && now_ms >= diagnostic_.deadline_ms) {
    fail(core::operation_error(OperationStatus::timeout, core::OperationContext::maintenance),
         now_ms);
    return true;
  }
  if (now_ms < next_ms_ || phase_ == Phase::await_sample) {
    return false;
  }
  auto command = [&](const std::uint16_t opcode) noexcept {
    return core::map_io_error(bus.write(address, sensirion::command_bytes(opcode)),
                              core::OperationContext::maintenance);
  };
  auto set_word = [&](const std::uint16_t opcode) noexcept {
    diagnostic_.outcome_uncertain = true;
    return core::map_io_error(
        bus.write(address, sensirion::command_with_word({opcode, parameters_.value})),
        core::OperationContext::maintenance);
  };
  core::OperationError error{};
  core::MonotonicTimeMs delay = profile_.command_delay_ms;
  if (phase_ == Phase::prepare) {
    phase_ = Phase::dispatch;
  }
  switch (phase_) {
    case Phase::dispatch:
      diagnostic_.state = MaintenanceState::running;
      diagnostic_.started_ms = now_ms;
      if (profile_.stop != 0) {
        error = command(profile_.stop);
        stopped_ = true;
        phase_ = Phase::stopped;
        delay = kStopDelayMs;
        break;
      }
      phase_ = Phase::stopped;
      [[fallthrough]];
    case Phase::stopped:
      phase_ = diagnostic_.operation == MaintenanceOperation::set_automatic_self_calibration
                   ? Phase::read_asc
                   : Phase::mutation;
      delay = 0;
      break;
    case Phase::read_asc:
      error = command(profile_.get_asc);
      phase_ = Phase::asc_response;
      break;
    case Phase::asc_response: {
      std::uint16_t value{};
      error = read_word(bus, address, value);
      if (error.status == OperationStatus::ok && value > 1) {
        error = core::operation_error(OperationStatus::malformed_response,
                                      core::OperationContext::configuration);
      }
      if (error.status != OperationStatus::ok) {
        asc_.available = false;
        asc_.checked_ms = now_ms;
        asc_.last_read_error = error;
        break;
      }
      seed_asc(value != 0, now_ms);
      if (read_only_) {
        phase_ = Phase::idle;
        return true;
      }
      if (verifying_) {
        if (diagnostic_.operation == MaintenanceOperation::set_automatic_self_calibration &&
            value != parameters_.value) {
          error = core::operation_error(OperationStatus::configuration_mismatch,
                                        core::OperationContext::maintenance);
          break;
        }
        diagnostic_.outcome_uncertain = false;
        phase_ = Phase::restart;
      } else {
        phase_ = value == parameters_.value ? Phase::restart : Phase::mutation;
      }
      break;
    }
    case Phase::mutation:
      if (diagnostic_.operation == MaintenanceOperation::factory_reset) {
        diagnostic_.outcome_uncertain = true;
        invalidate_asc();
        error = command(profile_.reset);
        phase_ = Phase::persist_wait;
        delay = kResetDelayMs;
      } else {
        const bool frc = diagnostic_.operation == MaintenanceOperation::forced_recalibration;
        error = set_word(frc ? profile_.frc : profile_.set_asc);
        if (!frc) {
          invalidate_asc();
        }
        phase_ = Phase::mutation_response;
        delay = frc && profile_.stop != 0 ? kFrcDelayMs : profile_.command_delay_ms;
      }
      break;
    case Phase::mutation_response:
      if (diagnostic_.operation == MaintenanceOperation::forced_recalibration) {
        if (profile_.stop == 0) {
          error = command(profile_.frc);
        }
        phase_ = Phase::frc_response;
      } else if (profile_.persist != 0) {
        error = command(profile_.persist);
        phase_ = Phase::persist_wait;
        delay = kPersistDelayMs;
      } else {
        verifying_ = true;
        phase_ = Phase::read_asc;
      }
      break;
    case Phase::frc_response: {
      std::uint16_t value{};
      error = read_word(bus, address, value);
      if (error.status == OperationStatus::ok) {
        if (profile_.stop == 0 && value != parameters_.value) {
          error = core::operation_error(OperationStatus::configuration_mismatch,
                                        core::OperationContext::maintenance, value);
        } else {
          diagnostic_.outcome_uncertain = false;
          if (profile_.stop != 0 && value == 0xffff) {
            error = core::operation_error(OperationStatus::calibration_rejected,
                                          core::OperationContext::maintenance, value);
          }
        }
      }
      phase_ = Phase::restart;
      break;
    }
    case Phase::persist_wait:
      error = command(kReinitCommand);
      phase_ = Phase::verify_asc;
      delay = kReinitDelayMs;
      break;
    case Phase::verify_asc:
      verifying_ = true;
      phase_ = Phase::read_asc;
      delay = 0;
      break;
    case Phase::restart:
      if (stopped_) {
        error = command(profile_.start);
      }
      phase_ = Phase::await_sample;
      if (error.status == OperationStatus::ok) {
        return true;
      }
      break;
    case Phase::idle:
    case Phase::prepare:
    case Phase::await_sample:
      return false;
  }
  if (error.status != OperationStatus::ok) {
    fail(error, now_ms);
    return true;
  }
  // Include bounded bus time: a slow successful write must not consume the post-command wait.
  next_ms_ = core::monotonic_deadline_after(now_ms, delay + profile_.transaction_budget_ms);
  return false;
}

}  // namespace enenra::sensors
