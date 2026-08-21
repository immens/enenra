#include <string_view>

#include "aqi/core/build_identity.h"
#include "esp_app_desc.h"
#include "esp_idf_version.h"
#include "esp_log.h"
#include "sdkconfig.h"

#if defined(AQI_SYSTEM_DIAGNOSTICS_ENABLED)
#include "diagnostics/system_diagnostics.h"
#endif

#if CONFIG_AQI_SENSOR_STATION
#include "station/sensor_station.h"
#endif

namespace {

constexpr char kLogTag[] = "boot";

}  // namespace

extern "C" void app_main() {
  const std::string_view project_name = aqi::core::project_name();
  const esp_app_desc_t* const app = esp_app_get_description();

  ESP_LOGI(kLogTag, "%.*s %s initialized (ESP-IDF %s, board profile %s)",
           static_cast<int>(project_name.size()), project_name.data(), app->version,
           esp_get_idf_version(), CONFIG_AQI_BOARD_PROFILE_NAME);

#if defined(AQI_SYSTEM_DIAGNOSTICS_ENABLED)
  aqi::diagnostics::log_system_startup();
#endif

#if CONFIG_AQI_SENSOR_STATION
  aqi::station::run_sensor_station();
#else
  ESP_LOGW(kLogTag, "No sensor driver is enabled in this build profile");
#endif
}
