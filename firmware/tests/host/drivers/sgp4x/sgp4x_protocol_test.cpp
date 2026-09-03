#include "sgp4x_protocol.h"

#include <doctest/doctest.h>

#include <array>
#include <limits>

#include "enenra/sensors/sensirion_i2c.h"
#include "sgp4x_algorithm.h"

namespace {
using namespace enenra::sensors;
using enenra::core::OperationStatus;

std::array<std::uint8_t, 6> frame(const std::uint16_t voc, const std::uint16_t nox) {
  const auto a = sensirion::encode_word(voc);
  const auto b = sensirion::encode_word(nox);
  return {a[0], a[1], a[2], b[0], b[1], b[2]};
}

TEST_CASE("SGP4X-005 defaults reproduce the published command including CRC") {
  constexpr std::array<std::uint8_t, 8> expected{0x26, 0x19, 0x80, 0x00, 0xA2, 0x66, 0x66, 0x93};
  CHECK(sgp4x::measurement_command(sgp4x::kSgp41MeasurementCommand) == expected);
  sgp4x::Compensation words{};
  CHECK(sgp4x::encode_compensation(25.0F, 50.0F, words));
  CHECK(words == sgp4x::Compensation{});
  CHECK(sgp4x::encode_compensation(-45.0F, 0.0F, words));
  CHECK_EQ(words.temperature, 0U);
  CHECK_EQ(words.humidity, 0U);
  CHECK(sgp4x::encode_compensation(130.0F, 100.0F, words));
  CHECK_EQ(words.temperature, 65'535U);
  CHECK_EQ(words.humidity, 65'535U);
  const auto previous = words;
  CHECK_FALSE(sgp4x::encode_compensation(130.1F, 50.0F, words));
  CHECK_FALSE(sgp4x::encode_compensation(25.0F, -0.1F, words));
  CHECK_FALSE(sgp4x::encode_compensation(std::numeric_limits<float>::quiet_NaN(), 50.0F, words));
  CHECK_FALSE(sgp4x::encode_compensation(25.0F, std::numeric_limits<float>::infinity(), words));
  CHECK(words == previous);
}

TEST_CASE("SGP4X-001 serial requires all words and their CRC") {
  // Independent published Sensirion CRC vectors: BEEF -> 92, 8000 -> A2, 6666 -> 93.
  std::array<std::uint8_t, 9> bytes{0xBE, 0xEF, 0x92, 0x80, 0x00, 0xA2, 0x66, 0x66, 0x93};
  std::uint64_t serial{};
  CHECK_EQ(sgp4x::decode_serial(bytes, serial), OperationStatus::ok);
  CHECK_EQ(serial, 0xBEEF80006666ULL);
  CHECK_EQ(sgp4x::decode_serial(std::span(bytes).first(6), serial),
           OperationStatus::response_size_mismatch);
  bytes[8] ^= 1U;
  CHECK_EQ(sgp4x::decode_serial(bytes, serial), OperationStatus::checksum_mismatch);
  CHECK_EQ(serial, 0xBEEF80006666ULL);
  bytes = {0, 0, 0x81, 0, 0, 0x81, 0, 0, 0x81};
  CHECK_EQ(sgp4x::decode_serial(bytes, serial), OperationStatus::no_match);
}

TEST_CASE("SGP4X-001 model evidence validates framing and CRC, not algorithm input limits") {
  // Real first-conditioning response: a zero word with independently known Sensirion CRC.
  std::array<std::uint8_t, 3> response{0x00, 0x00, 0x81};
  CHECK_EQ(sgp4x::validate_model_response(response), OperationStatus::ok);
  CHECK_EQ(sgp4x::validate_model_response(std::span(response).first(2)),
           OperationStatus::response_size_mismatch);
  response.back() ^= 1U;
  CHECK_EQ(sgp4x::validate_model_response(response), OperationStatus::checksum_mismatch);
  for (const auto value : {1U, 64'999U, 65'000U, 65'535U}) {
    const auto encoded = sensirion::encode_word(static_cast<std::uint16_t>(value));
    CHECK_EQ(sgp4x::validate_model_response(encoded), OperationStatus::ok);
  }
  CHECK_EQ(sgp4x::validate_model_response(frame(25'000, 15'000)),
           OperationStatus::response_size_mismatch);
}

TEST_CASE("SGP4X-002 raw validation prevents vendor reuse of invalid samples") {
  auto bytes = frame(25'000, 15'000);
  sgp4x::RawSignals raw{};
  CHECK_EQ(sgp4x::decode_signals(bytes, sgp4x::Model::sgp41, raw), OperationStatus::ok);
  CHECK_EQ(raw.voc, 25'000U);
  CHECK_EQ(raw.nox, 15'000U);
  CHECK_EQ(sgp4x::decode_signals(bytes, sgp4x::Model::sgp40, raw),
           OperationStatus::response_size_mismatch);
  CHECK_EQ(sgp4x::decode_signals(std::span(bytes).first(3), sgp4x::Model::sgp40, raw),
           OperationStatus::ok);
  CHECK_EQ(raw.nox, 0U);
  bytes[5] ^= 1U;
  CHECK_EQ(sgp4x::decode_signals(bytes, sgp4x::Model::sgp41, raw),
           OperationStatus::checksum_mismatch);
  for (const auto invalid : {0U, 65'000U, 65'535U}) {
    bytes = frame(static_cast<std::uint16_t>(invalid), 15'000);
    CHECK_EQ(sgp4x::decode_signals(bytes, sgp4x::Model::sgp41, raw),
             OperationStatus::invalid_measurement);
    bytes = frame(25'000, static_cast<std::uint16_t>(invalid));
    CHECK_EQ(sgp4x::decode_signals(bytes, sgp4x::Model::sgp41, raw),
             OperationStatus::invalid_measurement);
  }
  bytes = frame(1, 64'999);
  CHECK_EQ(sgp4x::decode_signals(bytes, sgp4x::Model::sgp41, raw), OperationStatus::ok);
}

TEST_CASE("SGP4X-003 official algorithm blackout is not clean air") {
  for (const auto model : {sgp4x::Model::sgp40, sgp4x::Model::sgp41}) {
    sgp4x::GasIndexAlgorithm algorithm;
    sgp4x::Indices indices{123U, 123U};
    CHECK_FALSE(algorithm.process({25'000, 15'000}, indices));
    algorithm.reset(model);
    for (unsigned i = 0; i < 46; ++i) {
      CHECK(algorithm.process({25'000, 15'000}, indices));
      CHECK_EQ(indices.voc, 0U);
      CHECK_EQ(indices.nox, 0U);
    }
    CHECK(algorithm.process({25'000, 15'000}, indices));
    CHECK_GE(indices.voc, 1U);
    CHECK_LE(indices.voc, 500U);
    if (model == sgp4x::Model::sgp41) {
      CHECK_GE(indices.nox, 1U);
    } else {
      CHECK_EQ(indices.nox, 0U);
    }
    algorithm.reset(model);
    CHECK(algorithm.process({25'000, 15'000}, indices));
    CHECK_EQ(indices.voc, 0U);
    CHECK_EQ(indices.nox, 0U);
  }
}

TEST_CASE("SGP4X-002 rejected samples do not advance either estimator") {
  sgp4x::GasIndexAlgorithm normal;
  sgp4x::GasIndexAlgorithm interrupted;
  normal.reset(sgp4x::Model::sgp41);
  interrupted.reset(sgp4x::Model::sgp41);
  for (unsigned i = 0; i < 24'000U; ++i) {
    const auto signal = static_cast<std::uint16_t>(20'001U + i % 10'000U);
    const sgp4x::RawSignals raw{signal, static_cast<std::uint16_t>(signal - 10'000U)};
    sgp4x::Indices a{};
    sgp4x::Indices b{123U, 321U};
    CHECK(normal.process(raw, a));
    CHECK_FALSE(interrupted.process({0, 15'000}, b));
    CHECK_FALSE(interrupted.process({25'000, 65'000}, b));
    CHECK_EQ(b.voc, 123U);
    CHECK_EQ(b.nox, 321U);
    CHECK(interrupted.process(raw, b));
    CHECK_EQ(b.voc, a.voc);
    CHECK_EQ(b.nox, a.nox);
    CHECK_LE(a.voc, 500U);
    CHECK_LE(a.nox, 500U);
  }
}

}  // namespace
