#include "enenra/sensors/scd_calibration.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <vector>

#include "enenra/sensors/sensirion_i2c.h"

namespace {
using namespace enenra::core;
using enenra::sensors::ScdCalibration;
using enenra::sensors::ScdCalibrationProfile;
namespace wire = enenra::sensors::sensirion;
constexpr ScdCalibrationProfile kScd30{0x5306, 0x5306, 0x5204, 0, 0, 0, 0, 16, 400, 2'000, 120'000};
constexpr ScdCalibrationProfile kScd4x{0x2313, 0x2416, 0x362f, 0x3f86, 0x21b1, 0x3615,
                                       0x3632, 6,      1,      40'000, 180'000};

// A sensor fake, not a sequence-blind always-success transport: getters and setters differ by
// wire length; persist/reinit simulate EEPROM, including loss of volatile settings.
class CalibrationBus final : public II2cBus {
 public:
  std::vector<std::vector<std::uint8_t>> writes;
  std::vector<MonotonicTimeMs> times;
  std::uint16_t command{};
  std::uint16_t asc{1};
  std::uint16_t saved_asc{1};
  std::uint16_t reference{400};
  std::uint16_t correction{0x7fce};
  MonotonicTimeMs now{};
  MonotonicTimeMs transaction_duration_ms{};
  MonotonicTimeMs ready_ms{};
  int fail_write{-1};
  int fail_read{-1};
  int reads{};
  bool corrupt{};
  bool invalid_asc{};
  bool lose_persist{};
  IoResult write(std::uint8_t, std::span<const std::uint8_t> bytes) noexcept override {
    CHECK_GE(now, ready_ms);
    CHECK((bytes.size() == 2 || bytes.size() == 5));
    writes.emplace_back(bytes.begin(), bytes.end());
    times.push_back(now);
    command = static_cast<std::uint16_t>((bytes[0] << 8U) | bytes[1]);
    if (bytes.size() == 5) {
      CHECK_EQ(wire::crc8(bytes.subspan(2, 2)), bytes[4]);
      const auto value = static_cast<std::uint16_t>((bytes[2] << 8U) | bytes[3]);
      if (command == 0x5306 || command == 0x2416) {
        asc = value;
      }
      if (command == 0x5306) {
        saved_asc = asc;
      }
      if (command == 0x5204) {
        reference = value;
      }
    }
    if (command == 0x3615 && !lose_persist) {
      saved_asc = asc;
    }
    if (command == 0x3632) {
      saved_asc = 1;
    }
    if (command == 0x3646) {
      asc = saved_asc;
    }
    now += transaction_duration_ms;
    const MonotonicTimeMs device_delay = command == 0x3f86                        ? 500
                                         : command == 0x362f                      ? 400
                                         : command == 0x3615                      ? 800
                                         : command == 0x3632                      ? 1200
                                         : command == 0x3646                      ? 30
                                         : command == 0x5306 || command == 0x5204 ? 10
                                                                                  : 1;
    ready_ms = now + device_delay;
    // The command may have executed even if its acknowledgement was lost.
    return {static_cast<int>(writes.size()) - 1 == fail_write ? IoStatus::nack : IoStatus::ok, 0,
            IoOperation::write};
  }
  IoResult read(std::uint8_t, std::span<std::uint8_t> bytes) noexcept override {
    CHECK_GE(now, ready_ms);
    now += transaction_duration_ms;
    CHECK_EQ(bytes.size(), 3);
    const std::uint16_t value = command == 0x5204   ? reference
                                : command == 0x362f ? correction
                                : invalid_asc       ? 2
                                                    : asc;
    auto encoded = wire::encode_word(value);
    if (corrupt) {
      encoded[2] ^= 1;
    }
    std::copy(encoded.begin(), encoded.end(), bytes.begin());
    return {reads++ == fail_read ? IoStatus::timeout : IoStatus::ok, 0, IoOperation::read};
  }
  IoResult write_read(std::uint8_t, std::span<const std::uint8_t>,
                      std::span<std::uint8_t>) noexcept override {
    FAIL_CHECK("Calibration must use delayed standalone reads");
    return IoStatus::bus_error;
  }
  std::size_t count(std::uint16_t opcode, std::size_t size = 0) const {
    return std::count_if(writes.begin(), writes.end(), [=](const auto& bytes) {
      return static_cast<std::uint16_t>((bytes[0] << 8U) | bytes[1]) == opcode &&
             (size == 0 || bytes.size() == size);
    });
  }
};

void finish_commands(ScdCalibration& calibration, CalibrationBus& bus) {
  for (unsigned step = 0; step < 32 && calibration.active(); ++step) {
    bus.now = std::max(bus.now, calibration.next_action_ms());
    if (calibration.service(bus, 0x61, bus.now)) {
      return;
    }
  }
  FAIL_CHECK("Sequence did not release acquisition within the bounded command count");
}

TEST_CASE("MAINT-012 ASC getter is read-only and errors remain outside acquisition") {
  for (const auto* profile : {&kScd30, &kScd4x}) {
    for (int failure = 0; failure < 5; ++failure) {
      ScdCalibration calibration{*profile};
      calibration.reset();
      CalibrationBus bus;
      bus.fail_write = failure == 1 ? 0 : -1;
      bus.fail_read = failure == 2 ? 0 : -1;
      bus.corrupt = failure == 3;
      bus.invalid_asc = failure == 4;
      calibration.read_asc(0);
      finish_commands(calibration, bus);
      CHECK_EQ(bus.writes.size(), 1);
      CHECK_EQ(bus.writes[0].size(), 2);
      CHECK_EQ(calibration.asc().available, failure == 0);
      CHECK(calibration.asc().supported);
      CHECK_EQ(calibration.diagnostic().state, MaintenanceState::idle);
    }
  }
}

TEST_CASE("MAINT-012 ASC changes persist once and unchanged values never write NVM") {
  for (const auto* profile : {&kScd30, &kScd4x}) {
    for (std::uint16_t requested : {0, 1}) {
      ScdCalibration calibration{*profile};
      calibration.reset();
      CalibrationBus bus;
      CHECK_EQ(calibration.begin(MaintenanceOperation::set_automatic_self_calibration,
                                 {requested, true}, 0),
               OperationStatus::pending);
      finish_commands(calibration, bus);
      CHECK_EQ(calibration.diagnostic().state, MaintenanceState::running);
      CHECK_FALSE(calibration.diagnostic().outcome_uncertain);
      CHECK_EQ(calibration.asc().enabled, requested != 0);
      CHECK_EQ(bus.saved_asc, requested);
      CHECK_EQ(bus.count(profile->set_asc, 5), requested == 0 ? 1 : 0);
      CHECK_EQ(bus.count(0x3615), profile->persist != 0 && requested == 0 ? 1 : 0);
      calibration.sample_accepted(bus.now + 5'000);
      CHECK_EQ(calibration.diagnostic().state, MaintenanceState::succeeded);
    }
  }
}

TEST_CASE("MAINT-012 accepts only references within each sensor profile") {
  for (const auto* profile : {&kScd30, &kScd4x}) {
    for (const auto limit : {profile->minimum_reference_ppm, profile->maximum_reference_ppm}) {
      ScdCalibration calibration{*profile};
      calibration.reset();
      const auto operation = MaintenanceOperation::forced_recalibration;
      const auto below = static_cast<std::uint16_t>(profile->minimum_reference_ppm - 1);
      const auto above = static_cast<std::uint16_t>(profile->maximum_reference_ppm + 1);
      CHECK_EQ(calibration.begin(operation, {below, true}, 10), OperationStatus::invalid_argument);
      CHECK_EQ(calibration.begin(operation, {above, true}, 10), OperationStatus::invalid_argument);
      CHECK_EQ(calibration.begin(operation, {limit, true}, 10), OperationStatus::pending);
    }
  }
}

TEST_CASE("MAINT-012 FRC requires acknowledgement and complete reference preparation") {
  for (const auto* profile : {&kScd30, &kScd4x}) {
    ScdCalibration calibration{*profile};
    calibration.reset();
    CalibrationBus bus;
    CHECK_EQ(calibration.begin(MaintenanceOperation::forced_recalibration, {480, false}, 10),
             OperationStatus::invalid_argument);
    CHECK_EQ(calibration.begin(MaintenanceOperation::forced_recalibration, {0, true}, 10),
             OperationStatus::invalid_argument);
    CHECK_EQ(calibration.begin(MaintenanceOperation::forced_recalibration, {480, true}, 10),
             OperationStatus::pending);
    CHECK_FALSE(calibration.blocks_acquisition());
    CHECK_FALSE(calibration.service(bus, 0x61, profile->preparation_ms));
    CHECK(bus.writes.empty());
    CHECK_EQ(calibration.begin(MaintenanceOperation::forced_recalibration, {480, true}, 10),
             OperationStatus::busy);
    finish_commands(calibration, bus);
    CHECK_EQ(bus.count(profile->frc, 5), 1);
    CHECK_EQ(bus.count(0x3615), 0);
    CHECK_EQ(bus.count(0x3632), 0);
    CHECK_FALSE(calibration.diagnostic().outcome_uncertain);
    CHECK_EQ(calibration.diagnostic().state, MaintenanceState::running);
    calibration.sample_accepted(bus.now + 5'000);
    CHECK_EQ(calibration.diagnostic().state, MaintenanceState::succeeded);
  }
}

TEST_CASE("MAINT-012 calibration failure and interrupted preparation are not replayed") {
  ScdCalibration calibration{kScd4x};
  calibration.reset();
  CalibrationBus bus;
  CHECK_EQ(calibration.begin(MaintenanceOperation::forced_recalibration, {480, true}, 0),
           OperationStatus::pending);
  calibration.abort(operation_error(OperationStatus::nack, OperationContext::measurement), 100);
  CHECK_EQ(calibration.diagnostic().state, MaintenanceState::failed);
  CHECK_FALSE(calibration.service(bus, 0x62, 200'000));
  CHECK(bus.writes.empty());
  CHECK_EQ(calibration.begin(MaintenanceOperation::forced_recalibration, {480, true}, 200'000),
           OperationStatus::not_ready);
  calibration.sample_accepted(200'000);
  CHECK_EQ(calibration.begin(MaintenanceOperation::forced_recalibration, {480, true}, 200'000),
           OperationStatus::pending);
  bus.correction = 0xffff;
  finish_commands(calibration, bus);
  CHECK_EQ(calibration.diagnostic().state, MaintenanceState::failed);
  CHECK_EQ(calibration.diagnostic().last_result.status, OperationStatus::calibration_rejected);
  CHECK_FALSE(calibration.diagnostic().outcome_uncertain);
  CHECK_EQ(bus.count(0x362f), 1);
}

TEST_CASE("MAINT-012 every failed transaction terminates without blind mutation replay") {
  for (const auto* profile : {&kScd30, &kScd4x}) {
    for (const auto operation : {MaintenanceOperation::forced_recalibration,
                                 MaintenanceOperation::set_automatic_self_calibration}) {
      CalibrationBus good;
      ScdCalibration sequence{*profile};
      sequence.reset();
      const MaintenanceParameters params{
          static_cast<std::uint16_t>(operation == MaintenanceOperation::forced_recalibration ? 480
                                                                                             : 0),
          true};
      CHECK_EQ(sequence.begin(operation, params, 0), OperationStatus::pending);
      finish_commands(sequence, good);
      for (int failed = 0; failed < static_cast<int>(good.writes.size() + good.reads); ++failed) {
        CAPTURE(operation);
        CAPTURE(failed);
        CalibrationBus bus;
        ScdCalibration calibration{*profile};
        calibration.reset();
        if (failed < static_cast<int>(good.writes.size())) {
          bus.fail_write = failed;
        } else {
          bus.fail_read = failed - static_cast<int>(good.writes.size());
        }
        CHECK_EQ(calibration.begin(operation, params, 0), OperationStatus::pending);
        finish_commands(calibration, bus);
        CHECK_EQ(calibration.diagnostic().state, MaintenanceState::failed);
        const auto writes = bus.writes.size();
        for (unsigned retry = 0; retry < 5; ++retry) {
          CHECK_FALSE(calibration.service(bus, 0x62, bus.now + 1'000'000));
        }
        CHECK_EQ(bus.writes.size(), writes);
        CHECK_LE(bus.count(profile->frc, 5), 1);
        CHECK_LE(bus.count(profile->set_asc, 5), 1);
      }
    }
  }
}

TEST_CASE("MAINT-012 SCD4x full reset and persistence verification never apply to SCD30") {
  ScdCalibration other{kScd30};
  other.reset();
  CHECK_EQ(other.begin(MaintenanceOperation::factory_reset, {0, true}, 0),
           OperationStatus::unsupported);
  ScdCalibration calibration{kScd4x};
  calibration.reset();
  CalibrationBus bus;
  bus.asc = 0;
  bus.saved_asc = 0;
  CHECK_EQ(calibration.begin(MaintenanceOperation::factory_reset, {0, true}, 0),
           OperationStatus::pending);
  finish_commands(calibration, bus);
  CHECK_EQ(bus.count(0x3632), 1);
  CHECK_EQ(bus.count(0x3615), 0);
  CHECK(calibration.asc().enabled);
  CHECK_FALSE(calibration.diagnostic().outcome_uncertain);
  calibration.sample_accepted(bus.now + 5'000);
  CHECK_EQ(calibration.diagnostic().state, MaintenanceState::succeeded);
  ScdCalibration failed{kScd4x};
  failed.reset();
  CalibrationBus broken;
  broken.lose_persist = true;
  CHECK_EQ(failed.begin(MaintenanceOperation::set_automatic_self_calibration, {0, true}, 0),
           OperationStatus::pending);
  finish_commands(failed, broken);
  CHECK_EQ(failed.diagnostic().state, MaintenanceState::failed);
  CHECK(failed.diagnostic().outcome_uncertain);
}

TEST_CASE("MAINT-012 post-command waits survive the complete bounded bus duration") {
  for (const auto* source : {&kScd30, &kScd4x}) {
    auto profile = *source;
    profile.transaction_budget_ms = 250;
    ScdCalibration calibration{profile};
    calibration.reset();
    CalibrationBus bus;
    bus.transaction_duration_ms = 250;
    CHECK_EQ(calibration.begin(MaintenanceOperation::set_automatic_self_calibration, {0, true}, 0),
             OperationStatus::pending);
    finish_commands(calibration, bus);
    CHECK_EQ(calibration.diagnostic().state, MaintenanceState::running);
    calibration.sample_accepted(bus.now + 5'000);
    CHECK_EQ(calibration.diagnostic().state, MaintenanceState::succeeded);
  }
}

TEST_CASE("MAINT-012 late dispatch and missing post-operation sample have bounded outcomes") {
  ScdCalibration calibration{kScd30};
  calibration.reset();
  CalibrationBus bus;
  CHECK_EQ(calibration.begin(MaintenanceOperation::forced_recalibration, {480, true}, 0),
           OperationStatus::pending);
  CHECK(calibration.service(bus, 0x61, 140'000));
  CHECK(bus.writes.empty());
  CHECK_EQ(calibration.diagnostic().last_result.status, OperationStatus::timeout);
  calibration.sample_accepted(140'000);
  CHECK_EQ(calibration.begin(MaintenanceOperation::forced_recalibration, {480, true}, 140'000),
           OperationStatus::pending);
  finish_commands(calibration, bus);
  calibration.sample_accepted(calibration.diagnostic().deadline_ms);
  CHECK_EQ(calibration.diagnostic().state, MaintenanceState::failed);
  CHECK_FALSE(calibration.ready_for_request());
}
}  // namespace
