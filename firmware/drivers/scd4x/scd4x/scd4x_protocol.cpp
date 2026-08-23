#include "scd4x_protocol.h"

namespace enenra::sensors::scd4x {
Measurement convert_measurement(const RawMeasurement raw) noexcept {
  const auto temperature = ((21875 * static_cast<std::int32_t>(raw.temperature)) >> 13) - 45000;
  const auto humidity = (12500 * static_cast<std::int32_t>(raw.relative_humidity)) >> 13;
  return Measurement{
      .co2_ppm = raw.co2_ppm,
      .temperature_milli_celsius = temperature,
      .relative_humidity_milli_percent = humidity,
  };
}

}  // namespace enenra::sensors::scd4x
