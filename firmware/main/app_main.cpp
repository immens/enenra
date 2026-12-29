#include <string_view>

#include "enenra/core/build_identity.h"
#include "esp_app_desc.h"
#include "esp_idf_version.h"
#include "esp_log.h"
#include "esp_psram.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "platform/board_profile.h"
#include "sdkconfig.h"
#include "station/sensor_station.h"

namespace {

constexpr char kLogTag[] = "boot";
// DEC-175: keep acquisition ahead of the future CPU1 GUI (priority 4), below SDK networking.
constexpr UBaseType_t kStationTaskPriority = 6U;
static_assert(CONFIG_FREERTOS_NUMBER_OF_CORES == 2);
static_assert(CONFIG_ESP_MAIN_TASK_AFFINITY == 1);
static_assert(kStationTaskPriority < CONFIG_LWIP_TCPIP_TASK_PRIO);

void check_psram_size() noexcept {
  const auto psram_bytes = esp_psram_get_size();
  if (psram_bytes == enenra::station::board::kUsablePsramBytes) {
    return;
  }
  ESP_LOGW(kLogTag, "event=board.psram_size_mismatch expected=%zu actual=%zu",
           enenra::station::board::kUsablePsramBytes, psram_bytes);
}

}  // namespace

extern "C" void app_main() {
  // app_main never returns: raise this existing SDK task instead of creating a second station task.
  vTaskPrioritySet(nullptr, kStationTaskPriority);
  const std::string_view project_name = enenra::core::project_name();
  const esp_app_desc_t* const app = esp_app_get_description();

  ESP_LOGI(kLogTag, "%.*s %s initialized (ESP-IDF %s, board profile %s, wiring %s)",
           static_cast<int>(project_name.size()), project_name.data(), app->version,
           esp_get_idf_version(), enenra::station::board::kName,
           enenra::station::board::kHardwareRevision);
  check_psram_size();

  enenra::station::run_sensor_station();
}
