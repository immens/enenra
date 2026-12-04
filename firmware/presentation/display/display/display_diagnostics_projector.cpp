#include "enenra/presentation/display_diagnostics_projector.h"

#include <algorithm>
#include <cinttypes>
#include <cstdarg>
#include <cstdio>
#include <ctime>

#include "display_metric_format.h"

namespace enenra::presentation {
namespace {

template <std::size_t Capacity>
void text(DisplayText<Capacity>& output, const std::string_view source) noexcept {
  output.fill('\0');
  std::copy_n(source.begin(), std::min(source.size(), Capacity - 1U), output.begin());
}

template <std::size_t Capacity>
void format(DisplayText<Capacity>& output, const char* const pattern, ...) noexcept {
  output.fill('\0');
  va_list args;
  va_start(args, pattern);
  static_cast<void>(std::vsnprintf(output.data(), output.size(), pattern, args));
  va_end(args);
}

template <std::size_t Capacity>
void human(DisplayText<Capacity>& output, const std::string_view value) noexcept {
  text(output, value);
  for (char& character : output) {
    if (character == '_') {
      character = ' ';
    }
  }
  if (output[0] >= 'a' && output[0] <= 'z') {
    output[0] = static_cast<char>(output[0] - 'a' + 'A');
  }
}

template <std::size_t Capacity>
void age(DisplayText<Capacity>& output, const core::MonotonicTimeMs now,
         const core::MonotonicTimeMs then) noexcept {
  const auto elapsed = core::monotonic_elapsed(now, then);
  if (then == 0 || elapsed == std::numeric_limits<core::MonotonicTimeMs>::max()) {
    text(output, "Not available");
  } else if (elapsed < 60'000U) {
    format(output, "%" PRIu64 " s ago", elapsed / 1'000U);
  } else if (elapsed < 3'600'000U) {
    format(output, "%" PRIu64 " min ago", elapsed / 60'000U);
  } else {
    format(output, "%" PRIu64 " h ago", elapsed / 3'600'000U);
  }
}

void project_network(const network::NetworkDiagnosticsSnapshot& input, const bool web_running,
                     DisplayDiagnosticsView& output) noexcept {
  output.network_tone = DisplayTone::neutral;
  if (input.candidate_active) {
    text(output.network_status, "Testing connection");
    text(output.network_description, "Testing Wi-Fi credentials and requesting an IP address.");
    output.network_tone = DisplayTone::progress;
  } else if (input.runtime.station_state == network::NetworkStationState::connected) {
    text(output.network_status, input.captive_access_active ? "AP + Wi-Fi" : "Connected");
    text(output.network_description, web_running ? "Open Web on the same local network."
                                                 : "Wi-Fi is connected. Web is unavailable.");
    output.network_tone = DisplayTone::good;
  } else if (input.runtime.last_failure != network::NetworkPlatformFailure::none) {
    text(output.network_status,
         input.runtime.station_state == network::NetworkStationState::reconnect_wait
             ? "Reconnecting"
             : "Connection failed");
    DisplayText<64> failure{};
    human(failure, network::to_string(input.runtime.last_failure));
    format(output.network_description, "%s. %s", failure.data(),
           input.captive_access_active ? "Local setup is available."
                                       : "Web is unreachable over station Wi-Fi.");
    output.network_tone = DisplayTone::warning;
  } else if (input.captive_access_active) {
    text(output.network_status, "Local access");
    text(output.network_description, "Captive portal is active. No station Wi-Fi connection.");
    output.network_tone = DisplayTone::good;
  } else if (input.station_configured) {
    text(output.network_status, "Connecting");
    text(output.network_description, "Waiting for a usable network connection.");
    output.network_tone = DisplayTone::progress;
  } else {
    text(output.network_status, "Not configured");
    text(output.network_description, "No accepted station Wi-Fi profile.");
  }
  text(output.ssid, input.station_configured ? input.accepted_ssid.view() : "Not configured");
  if (input.station_ipv4.present &&
      input.runtime.station_state == network::NetworkStationState::connected) {
    const auto& address = input.station_ipv4.value.octets;
    format(output.address, "%u.%u.%u.%u", address[0], address[1], address[2], address[3]);
  } else {
    text(output.address, "Not available");
  }
  text(output.hostname, input.device_names.mdns_name.view().empty()
                            ? "Not available"
                            : input.device_names.mdns_name.view());
}

void project_time(const time::WallClockSnapshot& input, DisplayDiagnosticsView& output) noexcept {
  const char* source = "None";
  switch (input.source) {
    case time::WallClockSource::none:
      break;
    case time::WallClockSource::sntp:
      source = "SNTP";
      break;
    case time::WallClockSource::rtc:
      source = "RTC";
      break;
    case time::WallClockSource::manual:
      source = "Manual";
      break;
  }
  text(output.time_source, source);
  text(output.clock, "Not synchronized");
  text(output.date_zone, input.time_zone.view());
  human(output.time_sync, time::to_string(input.last_result));
  if (input.validity == time::WallClockValidity::valid) {
    const auto timestamp = static_cast<std::time_t>(input.utc_unix_seconds);
    std::tm calendar{};
    if (localtime_r(&timestamp, &calendar) != nullptr) {
      format(output.clock, "%02d:%02d", calendar.tm_hour, calendar.tm_min);
      format(output.date_zone, "%04d-%02d-%02d / %.*s", calendar.tm_year + 1900,
             calendar.tm_mon + 1, calendar.tm_mday, static_cast<int>(input.time_zone.view().size()),
             input.time_zone.view().data());
    }
  }
}

void project_services(const DisplayDiagnosticsSources& input,
                      DisplayDiagnosticsView& output) noexcept {
  switch (input.mqtt.state) {
    case mqtt::PublisherState::disabled:
      text(output.mqtt, "Disabled");
      break;
    case mqtt::PublisherState::waiting_for_network:
      text(output.mqtt, "Waiting for network");
      break;
    case mqtt::PublisherState::waiting_for_time:
      text(output.mqtt, "Waiting for time");
      break;
    case mqtt::PublisherState::connecting:
      text(output.mqtt, "Connecting / retrying");
      break;
    case mqtt::PublisherState::connected:
      text(output.mqtt, input.mqtt.session_usable ? "Connected" : "Disconnected / retrying");
      break;
    case mqtt::PublisherState::fault:
      text(output.mqtt, "Connection failed");
      break;
  }
  switch (input.weather.state) {
    case weather::WeatherServiceState::disabled:
      text(output.weather, "Disabled");
      break;
    case weather::WeatherServiceState::unconfigured:
      text(output.weather, "Not configured");
      break;
    case weather::WeatherServiceState::waiting_for_dependencies:
      text(output.weather, "Waiting for network / time");
      break;
    case weather::WeatherServiceState::fetching:
      text(output.weather, "Updating");
      break;
    case weather::WeatherServiceState::ready:
      text(output.weather, "Ready");
      break;
    case weather::WeatherServiceState::stale:
      text(output.weather, "Stale data");
      break;
    case weather::WeatherServiceState::provider_failed:
      human(output.weather, weather::to_string(input.weather.last_result));
      break;
  }
  text(output.provider,
       input.weather.profile == nullptr ? "Not selected" : input.weather.profile->name);
  text(output.web, input.web_running ? "Available" : "Unavailable");
}

void project_platform(const core::PlatformDiagnosticsSnapshot& input,
                      DisplayDiagnosticsView& output) noexcept {
  format(output.uptime, "%" PRIu64 " d %02" PRIu64 " h %02" PRIu64 " min",
         input.uptime_ms / 86'400'000U, input.uptime_ms / 3'600'000U % 24U,
         input.uptime_ms / 60'000U % 60U);
  format(output.heap, "%u KiB free / %u KiB\nMinimum %u KiB since boot",
         input.resources.internal_heap.free_bytes / 1024U,
         input.resources.internal_heap.total_bytes / 1024U,
         input.resources.internal_heap.minimum_free_bytes / 1024U);
  format(output.psram, "%u KiB free / %u KiB", input.resources.psram.free_bytes / 1024U,
         input.resources.psram.total_bytes / 1024U);
  if (input.station_loop.available) {
    format(output.loop, "Longest cycle: %" PRIu64 " ms\nMax start delay: %" PRIu64 " ms",
           input.station_loop.cycle_wall_max_us / 1000U, input.station_loop.scheduler_late_max_ms);
  } else {
    text(output.loop, "Waiting for a complete 30 s window");
  }
  text(output.firmware, input.build.version.view());
  format(output.built, "%.*s %.*s", static_cast<int>(input.build.compiled_date.view().size()),
         input.build.compiled_date.view().data(),
         static_cast<int>(input.build.compiled_time.view().size()),
         input.build.compiled_time.view().data());
  format(output.platform, "ESP32-S3 / %u cores / %u MHz", input.platform.core_count,
         input.platform.configured_cpu_mhz);
  human(output.reset, core::to_string(input.reset_reason));
}

void project_device(const core::StationDeviceSnapshot& input, const core::MonotonicTimeMs now,
                    DisplayDeviceView& output) noexcept {
  output = {};
  text(output.model, input.identity.model);
  output.address = input.identity.address;
  format(output.identity, "0x%012" PRIX64 " / I2C 0x%02X", input.identity.instance_id,
         input.identity.address);
  human(output.state, core::to_string(input.health.state));
  age(output.age, now, input.health.last_success_ms);
  const bool hardware_fault =
      input.health.device_status.available && input.health.device_status.fault_mask != 0;
  output.fault = input.health.state == core::DriverState::failed ||
                 input.health.state == core::DriverState::degraded ||
                 input.health.state == core::DriverState::unavailable || hardware_fault;
  if (hardware_fault && input.health.state == core::DriverState::operational) {
    text(output.state, "Hardware fault");
  }
  output.tone = DisplayTone::progress;
  if (output.fault) {
    output.tone = DisplayTone::warning;
  } else if (input.health.state == core::DriverState::operational) {
    output.tone = DisplayTone::good;
  }
  const auto& error = input.health.has_acquisition_error ? input.health.last_acquisition_error
                                                         : input.health.last_error;
  if (error.status == core::OperationStatus::ok) {
    text(output.error, "None");
  } else {
    DisplayText<48> status{};
    human(status, core::to_string(error.status));
    if (error.status == core::OperationStatus::nack) {
      text(status, "NACK");
    }
    format(output.error, "%s / detail 0x%08" PRIX32, status.data(), error.detail);
  }
  format(output.errors, "%u this boot", input.health.acquisition_error_count);
  if (input.health.device_status.available) {
    format(output.hardware, "Status 0x%08" PRIX32 "\nFault mask 0x%08" PRIX32,
           input.health.device_status.raw_status, input.health.device_status.fault_mask);
  } else {
    text(output.hardware, input.health.device_status.supported ? "Not available" : "Not supported");
  }
}

std::size_t append_readings(const core::StationSnapshot& model,
                            const core::StationDeviceSnapshot& device,
                            const core::MonotonicTimeMs now,
                            const std::span<DisplayText<112>> output) noexcept {
  std::size_t count = 0;
  for (const auto& metric : model.canonical_metrics.values()) {
    const auto type = metric.value.type;
    if (metric.provenance.source_instance_id != device.identity.instance_id ||
        (type != core::ValueType::float32 && type != core::ValueType::uint32)) {
      continue;
    }
    const bool current = metric.has_value && metric.quality != core::MetricQuality::stale &&
                         metric.quality != core::MetricQuality::invalid &&
                         metric.quality != core::MetricQuality::unavailable;
    const auto presentation = metric_presentation(metric.capability);
    DisplayText<40> quality{};
    human(quality, metric.reason == core::QualityReason::none ? core::to_string(metric.quality)
                                                              : core::to_string(metric.reason));
    DisplayText<32> elapsed{};
    age(elapsed, now, metric.timestamp_ms);
    // A StationSnapshot contains unique device instances. Each metric enters at most one slice.
    auto& caption = output[count++];
    if (current) {
      const auto value = type == core::ValueType::uint32
                             ? static_cast<double>(metric.value.uint32_value)
                             : static_cast<double>(metric.value.float32_value);
      format(caption, "%s: %.*f %s\n%s / %s", presentation.label,
             static_cast<int>(presentation.decimals), value, presentation.unit, quality.data(),
             elapsed.data());
    } else {
      format(caption, "%s: --\n%s / %s", presentation.label, quality.data(), elapsed.data());
    }
  }
  return count;
}

}  // namespace

void DisplayDiagnosticsProjector::project(const core::StationSnapshot* const model,
                                          const core::MonotonicTimeMs now_ms,
                                          const DisplayDiagnosticsSources& sources,
                                          DisplayDiagnosticsView& output) noexcept {
  const auto summary = core::summarize_system_health(sources.system);
  human(output.status, core::to_string(summary.status));
  human(output.description, core::to_string(summary.issue));
  output.tone = summary.status == core::SystemSubsystemStatus::healthy ? DisplayTone::good
                                                                       : DisplayTone::warning;
  if (summary.issue == core::SystemHealthIssue::none) {
    text(output.description, "No active system faults");
  }
  human(output.storage, core::to_string(sources.system.project_storage.status));
  output.storage_blocker = {};
  const auto& inventory = sources.system.inventory;
  if (model == nullptr &&
      sources.system.project_storage.status == core::SystemSubsystemStatus::failed) {
    text(output.storage_blocker, "Project storage is unreadable.");
  } else if (model == nullptr && (inventory.load == core::InventoryLoadStatus::corrupt ||
                                  inventory.load == core::InventoryLoadStatus::incompatible)) {
    const auto status = core::to_string(inventory.load);
    format(output.storage_blocker, "Saved inventory is %.*s.", static_cast<int>(status.size()),
           status.data());
  } else if (model == nullptr && (inventory.load == core::InventoryLoadStatus::storage_error ||
                                  (inventory.status == core::SystemSubsystemStatus::failed &&
                                   inventory.storage_detail != 0))) {
    text(output.storage_blocker, "Saved inventory is unreadable.");
  }
  project_network(sources.network, sources.web_running, output);
  project_time(sources.time, output);
  project_services(sources, output);
  project_platform(sources.platform, output);
  output.device_count = 0;
  output.readings.fill({});
  for (auto& device : output.devices) {
    device = {};
  }
  if (model == nullptr) {
    if (summary.issue == core::SystemHealthIssue::none) {
      text(output.description, "No complete current model. Measurements unavailable.");
    } else {
      DisplayText<96> issue{};
      human(issue, core::to_string(summary.issue));
      format(output.description, "%s. Measurements unavailable.", issue.data());
    }
    return;
  }
  std::size_t next_reading = 0;
  for (const auto& device : model->devices.values()) {
    auto& projected = output.devices[output.device_count++];
    project_device(device, now_ms, projected);
    projected.first_reading = next_reading;
    projected.reading_count =
        append_readings(*model, device, now_ms, std::span{output.readings}.subspan(next_reading));
    next_reading += projected.reading_count;
  }
}

}  // namespace enenra::presentation
