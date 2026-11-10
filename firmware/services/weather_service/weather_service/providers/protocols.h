#pragma once

/// @file
/// @brief Private access to the statically owned forecast protocols.

#include "enenra/weather/forecast_protocol.h"

namespace enenra::weather::providers {

[[nodiscard]] const IForecastProtocol& open_meteo_protocol() noexcept;
[[nodiscard]] const IForecastProtocol& weather_api_protocol() noexcept;
[[nodiscard]] const IForecastProtocol& yandex_protocol() noexcept;

}  // namespace enenra::weather::providers
