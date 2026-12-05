#include "station/station_events.h"

#include "enenra/web/status_runtime.h"
#include "esp_log.h"

namespace enenra::station {

// ESP-IDF logging macros expand to nested control flow that inflates this metric.
// NOLINTNEXTLINE(readability-function-cognitive-complexity)
void record_significant_event(core::SignificantEventRing& ring,
                              const core::SignificantEvent& event) noexcept {
  const bool recorded = web::status_server_running()
                            ? web::append_significant_event(event)
                            : ring.append(event) == core::SignificantEventRingStatus::ok;
  if (!recorded) {
    ESP_LOGE("station", "event=diagnostics.significant_event_append_failed kind=%.*s",
             static_cast<int>(core::to_string(event.kind).size()),
             core::to_string(event.kind).data());
  }
}

}  // namespace enenra::station
