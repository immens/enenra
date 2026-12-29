#pragma once

#include <doctest/doctest.h>

#include <algorithm>
#include <bit>
#include <cstdint>
#include <initializer_list>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "enenra/core/sensor_driver.h"
#include "enenra/sensors/sensirion_i2c.h"

namespace contract {
using Bytes = std::vector<std::uint8_t>;

inline void append(Bytes& bytes, std::uint16_t value) {
  const auto word = enenra::sensors::sensirion::encode_word(value);
  bytes.insert(bytes.end(), word.begin(), word.end());
}

inline Bytes words(std::initializer_list<std::uint16_t> values) {
  Bytes bytes;
  for (auto value : values) {
    append(bytes, value);
  }
  return bytes;
}

inline Bytes floats(std::initializer_list<float> values) {
  Bytes bytes;
  for (auto value : values) {
    const auto bits = std::bit_cast<std::uint32_t>(value);
    append(bytes, static_cast<std::uint16_t>(bits >> 16));
    append(bytes, static_cast<std::uint16_t>(bits));
  }
  return bytes;
}

inline Bytes text(std::string_view value, std::size_t length) {
  Bytes bytes;
  for (std::size_t i = 0; i < length; i += 2) {
    const auto first = i < value.size() ? value[i] : 0;
    const auto second = i + 1 < value.size() ? value[i + 1] : 0;
    append(bytes, static_cast<std::uint16_t>((first << 8) | second));
  }
  return bytes;
}

struct Reply {
  std::uint16_t command;
  Bytes bytes;
};

struct Device {
  std::string_view model;
  std::uint8_t address;
  std::size_t outputs;
  std::size_t inputs;
  Reply sample;
  std::vector<Reply> registers;
};

struct Suite {
  std::set<std::string> sources;
  void verify(enenra::core::ISensorDriverProvider& provider, const Device& device);
};

// Repeatable reads let the production driver choose the order and timing.
// Protocol-specific tests separately check exact command bytes and sequences.
class SensorBus final : public enenra::core::II2cBus {
 public:
  enum class Fault { none, nack, timeout, malformed };

  explicit SensorBus(const Device& device) : device_(device) {}
  unsigned calls{};
  unsigned samples{};
  bool present{};
  Fault fault{};

  enenra::core::IoResult write(std::uint8_t address,
                               std::span<const std::uint8_t> bytes) noexcept override {
    using namespace enenra::core;
    ++calls;
    if (!present || address != device_.address || bytes.empty()) {
      return {IoStatus::nack, 0, IoOperation::write};
    }
    command_ = bytes.size() == 1 ? bytes[0] : (bytes[0] << 8) | bytes[1];
    // SGP40 lacks the SGP41 conditioning command used for model detection.
    if (device_.model == "SGP40" && command_ == 0x2612) {
      return {IoStatus::nack, 0, IoOperation::write};
    }
    return {};
  }

  enenra::core::IoResult read(std::uint8_t address, std::span<std::uint8_t> out) noexcept override {
    return reply(address, command_, out, enenra::core::IoOperation::read);
  }

  enenra::core::IoResult write_read(std::uint8_t address, std::span<const std::uint8_t> request,
                                    std::span<std::uint8_t> out) noexcept override {
    CHECK_EQ(request.size(), 1U);
    return reply(address, request.empty() ? 0 : request.front(), out,
                 enenra::core::IoOperation::write_read);
  }

 private:
  enenra::core::IoResult reply(std::uint8_t address, std::uint16_t command,
                               std::span<std::uint8_t> out, enenra::core::IoOperation op) {
    using namespace enenra::core;
    ++calls;
    if (!present || address != device_.address) {
      return {IoStatus::nack, 0, op};
    }
    const bool sample = command == device_.sample.command;
    const auto reg = std::ranges::find(device_.registers, command, &Reply::command);
    if (!sample && reg == device_.registers.end()) {
      FAIL_CHECK("Unscripted read for command ", command);
      return IoStatus::bus_error;
    }
    const auto& bytes = sample ? device_.sample.bytes : reg->bytes;
    CHECK_EQ(bytes.size(), out.size());
    if (bytes.size() != out.size()) {
      return IoStatus::bus_error;
    }
    std::ranges::copy(bytes, out.begin());
    // BMP58x reports reset-complete only on the first status read after reset.
    if (command == 0x27 && command_ == 0x7EB6) {
      out[0] = 0x10;
      command_ = 0;
    }
    if (sample) {
      ++samples;
      if (fault == Fault::nack || fault == Fault::timeout) {
        return {fault == Fault::nack ? IoStatus::nack : IoStatus::timeout, 0xBAD, op};
      }
      if (fault == Fault::malformed) {
        if (op == IoOperation::read) {
          out.back() ^= 1U;  // Corrupt the last Sensirion CRC.
        } else {
          std::ranges::fill(out, 0);  // Bosch forced frame outside the output domain.
        }
      }
    }
    return {};
  }

  const Device& device_;
  std::uint16_t command_{};
};
}  // namespace contract
