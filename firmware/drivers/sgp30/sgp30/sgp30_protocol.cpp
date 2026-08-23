#include "sgp30_protocol.h"

#include <array>
#include <cmath>
#include <limits>

namespace enenra::sensors::sgp30 {

sensirion::DecodeStatus decode_measurement(const std::span<const std::uint8_t> frame,
                                           Measurement& measurement) noexcept {
  std::array<std::uint16_t, 2> words{};
  const sensirion::DecodeStatus status = sensirion::decode_words(frame, words);
  if (status == sensirion::DecodeStatus::ok) {
    measurement.equivalent_co2_ppm = words[0];
    measurement.total_voc_ppb = words[1];
  }
  return status;
}

HumidityEncodingStatus encode_absolute_humidity(const float grams_per_cubic_metre,
                                                std::uint16_t& word) noexcept {
  constexpr float minimum = 1.0F / 256.0F;
  constexpr float maximum = static_cast<float>(std::numeric_limits<std::uint16_t>::max()) / 256.0F;
  if (!std::isfinite(grams_per_cubic_metre) || grams_per_cubic_metre < minimum ||
      grams_per_cubic_metre > maximum) {
    return HumidityEncodingStatus::out_of_range;
  }
  word = static_cast<std::uint16_t>(std::lround(grams_per_cubic_metre * 256.0F));
  return word == 0U ? HumidityEncodingStatus::out_of_range : HumidityEncodingStatus::ok;
}

}  // namespace enenra::sensors::sgp30
