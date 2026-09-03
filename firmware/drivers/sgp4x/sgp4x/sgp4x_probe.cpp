#include "sgp4x_probe.h"

#include <array>
#include <limits>

#include "enenra/sensors/sensirion_i2c.h"

namespace enenra::sensors::sgp4x {
namespace {

// Model evidence and immediate heater-off share one service call. Its timestamp precedes both
// transfers, including a possible NACK/timeout. Cover two selected-endpoint 100 ms budgets plus
// heater-off completion before returning another command or a usable instance.
constexpr core::MonotonicTimeMs kShutdownSettleMs = 205;

[[nodiscard]] core::IoResult stop(core::II2cBus& bus) noexcept {
  return bus.write(kAddress, sensirion::command_bytes(kHeaterOffCommand));
}

}  // namespace

void Probe::begin(const core::ProbeEndpoint endpoint, const core::MonotonicTimeMs now_ms) noexcept {
  result_ = {.state = core::ProbeState::pending,
             .status = core::OperationStatus::pending,
             .next_action_ms = now_ms};
  result_.identity = {.driver_type = "sgp4x",
                      .manufacturer = "Sensirion",
                      .model = {},
                      .bus_id = endpoint.bus_id,
                      .address = endpoint.address,
                      .instance_id = 0};
  model_ = Model::sgp41;
  error_ = {};
  model_command_ms_ = 0;
  phase_ = Phase::off;
  if (endpoint.address != kAddress) {
    static_cast<void>(finish(core::OperationStatus::no_match));
  }
}

core::ProbeResult Probe::step(core::II2cBus& bus, const core::MonotonicTimeMs now_ms) noexcept {
  if (phase_ == Phase::done || now_ms < result_.next_action_ms) {
    return result_;
  }
  if (phase_ == Phase::off) {
    const auto io = stop(bus);
    if (io.status != core::IoStatus::ok) {
      return finish(core::map_io_status(io.status), io);
    }
    phase_ = Phase::serial_command;
    result_.next_action_ms = core::monotonic_deadline_after(now_ms, kShortCommandDelayMs);
  } else if (phase_ == Phase::serial_command) {
    const auto io = bus.write(kAddress, sensirion::command_bytes(kSerialCommand));
    if (io.status != core::IoStatus::ok) {
      return finish(core::map_io_status(io.status), io);
    }
    phase_ = Phase::serial_read;
    result_.next_action_ms = core::monotonic_deadline_after(now_ms, kShortCommandDelayMs);
  } else if (phase_ == Phase::serial_read) {
    std::array<std::uint8_t, 9> frame{};
    const auto io = bus.read(kAddress, frame);
    std::uint64_t serial{};
    const auto status = io.status == core::IoStatus::ok ? decode_serial(frame, serial)
                                                        : core::map_io_status(io.status);
    if (status != core::OperationStatus::ok) {
      return finish(status, io);
    }
    result_.identity.manufacturer_serial = core::ManufacturerSerial::from_numeric(serial);
    result_.identity.instance_id = serial;
    phase_ = Phase::model_command;
    result_.next_action_ms = now_ms;
  } else if (phase_ == Phase::model_command) {
    return model_command(bus, now_ms);
  } else if (phase_ == Phase::model_read) {
    return model_read(bus, now_ms);
  } else if (phase_ == Phase::settle) {
    return finish(core::OperationStatus::ok);
  }
  return result_;
}

core::ProbeResult Probe::model_command(core::II2cBus& bus,
                                       const core::MonotonicTimeMs now_ms) noexcept {
  const auto command = model_ == Model::sgp41 ? kConditioningCommand : kSgp40MeasurementCommand;
  const auto io = bus.write(kAddress, measurement_command(command));
  if (io.status != core::IoStatus::ok) {
    // A failed write can still have reached the device. Never wait for a retry with conditioning
    // active.
    const auto off = stop(bus);
    if (off.status != core::IoStatus::ok) {
      return finish(core::map_io_status(off.status), off);
    }
    if (io.status == core::IoStatus::nack && model_ == Model::sgp41) {
      model_ = Model::sgp40;
      result_.next_action_ms = core::monotonic_deadline_after(now_ms, kShutdownSettleMs);
      return result_;
    }
    return finish(core::map_io_status(io.status), io);
  }
  model_command_ms_ = now_ms;
  phase_ = Phase::model_read;
  result_.next_action_ms = core::monotonic_deadline_after(
      now_ms, model_ == Model::sgp41 ? kSgp41ResponseDelayMs : kSgp40ResponseDelayMs);
  return result_;
}

core::ProbeResult Probe::model_read(core::II2cBus& bus,
                                    const core::MonotonicTimeMs now_ms) noexcept {
  // Discovery only needs one response, not a full conditioning interval. Shut down in the same
  // call.
  if (model_ == Model::sgp41 && core::monotonic_elapsed(now_ms, model_command_ms_) >= 9'000U) {
    const auto off = stop(bus);
    return finish(off.status == core::IoStatus::ok ? core::OperationStatus::timeout
                                                   : core::map_io_status(off.status),
                  off);
  }
  std::array<std::uint8_t, 3> frame{};
  const auto io = bus.read(kAddress, frame);
  const auto off = stop(bus);
  if (off.status != core::IoStatus::ok) {
    return finish(core::map_io_status(off.status), off);
  }
  if (io.status == core::IoStatus::nack && model_ == Model::sgp41) {
    model_ = Model::sgp40;
    phase_ = Phase::model_command;
    result_.next_action_ms = core::monotonic_deadline_after(now_ms, kShutdownSettleMs);
    return result_;
  }
  // A CRC-valid reply proves command support even before its raw value is algorithm-usable.
  // In particular, initial SGP41 conditioning may return 0x0000 with valid CRC 0x81.
  const auto status = io.status == core::IoStatus::ok ? validate_model_response(frame)
                                                      : core::map_io_status(io.status);
  if (status == core::OperationStatus::ok) {
    result_.identity.model = model_ == Model::sgp41 ? "SGP41" : "SGP40";
    phase_ = Phase::settle;
    result_.next_action_ms = core::monotonic_deadline_after(now_ms, kShutdownSettleMs);
    return result_;
  }
  return finish(status, io);
}

core::ProbeResult Probe::finish(const core::OperationStatus status,
                                const core::IoResult io) noexcept {
  error_ = core::operation_error(status, core::OperationContext::identity, io.detail, io.operation);
  phase_ = Phase::done;
  result_.status = status;
  result_.state = core::ProbeState::failed;
  if (status == core::OperationStatus::ok) {
    result_.state = core::ProbeState::matched;
  } else if (status == core::OperationStatus::no_match) {
    result_.state = core::ProbeState::no_match;
  }
  result_.next_action_ms = std::numeric_limits<core::MonotonicTimeMs>::max();
  return result_;
}

Model Probe::model() const noexcept { return model_; }
const core::ProbeResult& Probe::result() const noexcept { return result_; }
core::OperationError Probe::error() const noexcept { return error_; }

}  // namespace enenra::sensors::sgp4x
