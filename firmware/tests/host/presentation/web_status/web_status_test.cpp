#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <string>
#include <string_view>

#include "enenra/auth/owner_auth.h"
#include "enenra/core/attention_profile.h"
#include "enenra/json/json.h"
#include "enenra/location/location_configuration.h"
#include "enenra/mqtt/mqtt_configuration.h"
#include "enenra/network/network_configuration.h"
#include "enenra/presentation/brightness.h"
#include "enenra/time/time_configuration.h"
#include "enenra/weather/forecast_protocol.h"
#include "enenra/weather/weather_configuration.h"
#include "enenra/web/ambient_light_api.h"
#include "enenra/web/configuration_api.h"
#include "enenra/web/diagnostics_overview_api.h"
#include "enenra/web/driver_input_diagnostics_api.h"
#include "enenra/web/http_authority.h"
#include "enenra/web/inventory_control_api.h"
#include "enenra/web/inventory_diagnostics_api.h"
#include "enenra/web/maintenance_api.h"
#include "enenra/web/manual_time_api.h"
#include "enenra/web/mqtt_diagnostics_api.h"
#include "enenra/web/network_configuration_api.h"
#include "enenra/web/network_diagnostics_api.h"
#include "enenra/web/owner_password_api.h"
#include "enenra/web/platform_diagnostics_api.h"
#include "enenra/web/significant_events_api.h"
#include "enenra/web/status_api.h"
#include "enenra/web/system_health_api.h"
#include "enenra/web/system_time_api.h"
#include "enenra/web/weather_api.h"

namespace {

namespace core = enenra::core;
namespace auth = enenra::auth;
namespace history = enenra::history;
namespace location = enenra::location;
namespace mqtt = enenra::mqtt;
namespace network = enenra::network;
namespace presentation = enenra::presentation;
namespace time = enenra::time;
namespace weather = enenra::weather;
namespace web = enenra::web;

constexpr std::string_view kFactoryAttentionProfileJson =
    R"({"carbon_dioxide":[800,1000,1500],"tvoc":[200,600,2000],)"
    R"("voc_index":[150,250,400],"nox_index":[20,150,300],)"
    R"("pm2_5":[15,37.5,50],"pm10":[45,75,100],"formaldehyde":[40,80,100],)"
    R"("temperature":[12,16,18,24,27,30],)"
    R"("relative_humidity":[20,25,30,50,60,70],)"
    R"("recovery_margin":[50,2,5,10,50,0.5,3,0,0],)"
    R"("particulate_window_seconds":300,"worsening_dwell_seconds":30,)"
    R"("recovery_dwell_seconds":120,)"
    R"("factor_order":["pm2_5","pm10","formaldehyde","carbon_dioxide","nox_index","voc_index","tvoc",)"
    R"("humidity_high","humidity_low","temperature_high","temperature_low"],)"
    R"("factor_actions":["reduce_particle_sources","reduce_particle_sources",)"
    R"("reduce_formaldehyde_sources_and_ventilate_if_outdoor_air_allows",)"
    R"("improve_ventilation_if_outdoor_air_allows",)"
    R"("reduce_combustion_sources_and_ventilate_if_outdoor_air_allows",)"
    R"("reduce_voc_sources_and_ventilate_if_outdoor_air_allows",)"
    R"("reduce_voc_sources_and_ventilate_if_outdoor_air_allows","reduce_humidity",)"
    R"("increase_humidity_cautiously","cool_room","warm_room"]})";

struct Capture {
  std::string body;
  std::size_t chunk_count{};
  std::size_t maximum_chunk{};
  std::size_t accepted_chunks{static_cast<std::size_t>(-1)};
};

[[nodiscard]] bool capture_chunk(void* const context, const std::string_view chunk) noexcept {
  auto& capture = *static_cast<Capture*>(context);
  if (capture.chunk_count >= capture.accepted_chunks) {
    return false;
  }
  capture.body.append(chunk);
  ++capture.chunk_count;
  capture.maximum_chunk = std::max(capture.maximum_chunk, chunk.size());
  return true;
}

[[nodiscard]] web::JsonChunkSink sink(Capture& capture) noexcept {
  return {.context = &capture, .write = capture_chunk};
}

TEST_CASE("JSON writer rejects non-finite numbers before emitting a token") {
  for (const float value :
       {std::numeric_limits<float>::quiet_NaN(), std::numeric_limits<float>::infinity(),
        -std::numeric_limits<float>::infinity()}) {
    Capture capture{};
    enenra::json::Writer writer{{.context = &capture, .write = capture_chunk}};
    CHECK_FALSE(writer.float_value(value));
    CHECK_FALSE(writer.finish());
    CHECK(capture.body.empty());
  }
}

TEST_CASE("diagnostics overview preserves independently available sections") {
  core::StationSnapshot station{};
  station.attention.evaluated_at_ms = 31U;
  mqtt::PublisherDiagnostics mqtt_snapshot{};
  mqtt_snapshot.last_published_generation = 2U;
  mqtt_snapshot.last_publish_ms = 20U;
  web::DiagnosticsOverview overview{
      .station_copied_ms = 35U,
      .runtime_copied_ms = 41U,
      .station = &station,
      .mqtt = &mqtt_snapshot,
  };
  Capture partial;
  CHECK_EQ(web::stream_diagnostics_overview_json(overview, sink(partial)),
           web::WebStatusApiStatus::ok);
  CHECK(partial.body.starts_with(
      "{\"station_copied_ms\":35,\"runtime_copied_ms\":41,\"assessment\":{\"state\":\"ready\","
      "\"evaluated_ms\":31"));
  CHECK(partial.body.find("\"maintenance\":null,\"network\":null") != std::string::npos);
  CHECK(partial.body.find("\"devices\":[]") != std::string::npos);
  CHECK(partial.body.find("\"timestamp_ms\":20,\"age_ms\":21") != std::string::npos);
  CHECK(partial.body.ends_with(",\"light\":null,\"time\":null}"));
  CHECK_LE(partial.maximum_chunk, web::kWebJsonChunkBytes);

  const web::MaintenanceSubmissionSnapshot submission{};
  overview.maintenance_submission = &submission;
  overview.station = nullptr;
  const core::AmbientLightSnapshot light{};
  overview.light = &light;
  Capture starting;
  CHECK_EQ(web::stream_diagnostics_overview_json(overview, sink(starting)),
           web::WebStatusApiStatus::ok);
  CHECK(starting.body.find("\"assessment\":{\"state\":\"starting\"") != std::string::npos);
  CHECK(starting.body.find("\"devices\":null") != std::string::npos);
  CHECK(starting.body.find("\"light\":{\"model\":\"VEML7700\",\"state\":\"disabled\"") !=
        std::string::npos);
  CHECK(starting.body.find("\"maintenance\":{\"state\":\"startup\",\"captured_ms\":0") !=
        std::string::npos);
  Capture rejecting{.body = {}, .accepted_chunks = 2U};
  CHECK_EQ(web::stream_diagnostics_overview_json(overview, sink(rejecting)),
           web::WebStatusApiStatus::write_failed);
  CHECK_EQ(rejecting.chunk_count, 2U);
}

[[nodiscard]] core::Metric temperature(const float value,
                                       const core::MonotonicTimeMs timestamp_ms) noexcept {
  return {
      .capability = core::CapabilityId::temperature,
      .value = core::MetricValue::from_float(value),
      .timestamp_ms = timestamp_ms,
      .quality = core::MetricQuality::degraded,
      .reason = core::QualityReason::accuracy_not_guaranteed,
      .kind = core::MetricKind::canonical,
      .provenance = {.producer_id = "test", .source_instance_id = 0x1234U},
      .has_value = true,
  };
}

[[nodiscard]] core::StationSnapshot history_model(const core::MonotonicTimeMs timestamp_ms,
                                                  const bool with_value = true) noexcept {
  core::StationSnapshot result{};
  result.generation = timestamp_ms + 1U;
  result.created_at_ms = timestamp_ms;
  if (with_value) {
    CHECK(result.canonical_metrics.push_back(temperature(20.0F, timestamp_ms)));
  }
  return result;
}

[[nodiscard]] bool direct_snapshot(void* const context,
                                   history::TrendHistorySnapshot& output) noexcept {
  output = static_cast<history::TrendHistoryService*>(context)->snapshot();
  return true;
}

[[nodiscard]] history::TrendHistoryStatus direct_read(
    void* const context, const history::TrendHistorySnapshot& snapshot_value,
    const std::size_t offset, const std::size_t metric_index,
    const std::span<history::TrendMetricAggregate> output,
    history::TrendMetricOccupancy* const occupancy) noexcept {
  return static_cast<history::TrendHistoryService*>(context)->read_metric_batch(
      snapshot_value, offset, output, metric_index, occupancy);
}

[[nodiscard]] web::TrendHistoryReader reader(history::TrendHistoryService& service) noexcept {
  return {.context = &service, .snapshot = direct_snapshot, .read_metric_batch = direct_read};
}

[[nodiscard]] bool direct_event_snapshot(void* const context,
                                         core::SignificantEventRingSnapshot& output) noexcept {
  output = static_cast<core::SignificantEventRing*>(context)->snapshot();
  return true;
}

[[nodiscard]] core::SignificantEventRingStatus direct_event_read(
    void* const context, const core::SignificantEventRingSnapshot& snapshot_value,
    const std::size_t offset, core::SignificantEvent& output) noexcept {
  return static_cast<core::SignificantEventRing*>(context)->read(snapshot_value, offset, output);
}

[[nodiscard]] web::SignificantEventReader event_reader(core::SignificantEventRing& ring) noexcept {
  return {.context = &ring, .snapshot = direct_event_snapshot, .read = direct_event_read};
}

constexpr std::array<core::SourceCapabilityDescriptor, 2> kInventoryCapabilities{{
    {.capability = core::CapabilityId::temperature,
     .source_id = "test.temperature",
     .value_type = core::ValueType::float32,
     .freshness_ms = 5'000U,
     .evidence_id = "test"},
    {.capability = core::CapabilityId::relative_humidity,
     .source_id = "test.humidity",
     .value_type = core::ValueType::float32,
     .freshness_ms = 5'000U,
     .evidence_id = "test"},
}};

[[nodiscard]] constexpr core::DriverIdentity inventory_identity(
    const char* const family, const std::string_view model, const core::ManufacturerSerial serial,
    const std::uint8_t address, const std::uint64_t instance) noexcept {
  return {.driver_type = family,
          .manufacturer = "Test Manufacturer",
          .model = model,
          .manufacturer_serial = serial,
          .firmware_version = {.major = 1U, .minor = 4U, .available = true},
          .bus_id = 0U,
          .address = address,
          .instance_id = instance};
}

[[nodiscard]] core::AcceptedInventory diagnostic_inventory(
    const std::span<const core::DriverIdentity> identities) noexcept {
  core::AcceptedInventory inventory{};
  for (const core::DriverIdentity& identity : identities) {
    if (core::append_inventory_device(inventory, identity, kInventoryCapabilities) !=
        core::InventoryBuildStatus::ok) {
      return {};
    }
  }
  return inventory;
}

[[nodiscard]] bool register_complete_configuration(core::ConfigurationRegistry& registry) noexcept {
  return presentation::register_brightness_configuration(registry, true) ==
             core::ConfigurationRegistryStatus::ok &&
         core::register_attention_configuration(registry) ==
             core::ConfigurationRegistryStatus::ok &&
         time::register_time_configuration(registry) == core::ConfigurationRegistryStatus::ok &&
         location::register_location_configuration(registry) ==
             core::ConfigurationRegistryStatus::ok &&
         weather::register_weather_configuration(registry) ==
             core::ConfigurationRegistryStatus::ok &&
         mqtt::register_mqtt_configuration(registry) == core::ConfigurationRegistryStatus::ok &&
         network::register_network_configuration(registry) == core::ConfigurationRegistryStatus::ok;
}

[[nodiscard]] std::span<const std::uint8_t> text_bytes(const std::string_view text) noexcept {
  return {reinterpret_cast<const std::uint8_t*>(text.data()), text.size()};
}

[[nodiscard]] std::span<std::uint8_t> mutable_bytes(std::string& text) noexcept {
  return {reinterpret_cast<std::uint8_t*>(text.data()), text.size()};
}

[[nodiscard]] std::string_view decoded_text(const std::span<const std::uint8_t> bytes) noexcept {
  return {reinterpret_cast<const char*>(bytes.data()), bytes.size()};
}

TEST_CASE("JSON text rejects invalid UTF-8 but round-trips an escaped NUL") {
  Capture capture{};
  enenra::json::Writer invalid{{.context = &capture, .write = capture_chunk}};
  CHECK_FALSE(invalid.quoted("\xFF"));
  CHECK_FALSE(invalid.finish());
  CHECK(capture.body.empty());

  std::string malformed{"\"\xFF\""};
  enenra::json::Reader bad{mutable_bytes(malformed)};
  std::span<const std::uint8_t> decoded{};
  CHECK_EQ(bad.in_place_string(3U, decoded), enenra::json::ReadStatus::malformed);

  constexpr std::string_view text{"a\0b", 3U};
  enenra::json::Writer writer{{.context = &capture, .write = capture_chunk}};
  CHECK(writer.quoted(text));
  CHECK(writer.finish());
  enenra::json::Reader reader{mutable_bytes(capture.body)};
  CHECK_EQ(reader.in_place_string(3U, decoded), enenra::json::ReadStatus::ok);
  CHECK(reader.complete());
  CHECK_EQ(decoded_text(decoded), text);
}

struct CredentialStorage final : auth::IOwnerCredentialStorage {
  [[nodiscard]] auth::OwnerCredentialStorageReadResult read(
      const std::span<std::uint8_t> output) noexcept override {
    if (!present) {
      return {.status = auth::OwnerCredentialStorageStatus::not_found};
    }
    if (size > output.size()) {
      return {.status = auth::OwnerCredentialStorageStatus::capacity_exceeded};
    }
    std::copy_n(bytes.begin(), size, output.begin());
    return {.status = auth::OwnerCredentialStorageStatus::ok, .size = size};
  }

  [[nodiscard]] auth::OwnerCredentialStorageResult write(
      const std::span<const std::uint8_t> input) noexcept override {
    if (input.size() > bytes.size()) {
      return {.status = auth::OwnerCredentialStorageStatus::capacity_exceeded};
    }
    std::copy(input.begin(), input.end(), bytes.begin());
    size = input.size();
    present = true;
    return {.status = auth::OwnerCredentialStorageStatus::ok};
  }

  [[nodiscard]] auth::OwnerCredentialStorageResult erase() noexcept override {
    bytes.fill(0U);
    size = 0U;
    present = false;
    return {.status = auth::OwnerCredentialStorageStatus::ok};
  }

  std::array<std::uint8_t, auth::kOwnerCredentialRecordBytes> bytes{};
  std::size_t size{};
  bool present{};
};

struct CredentialCrypto final : auth::IOwnerPasswordCrypto {
  [[nodiscard]] auth::OwnerPasswordCryptoResult random_salt(
      auth::OwnerSalt& output) noexcept override {
    for (std::size_t index = 0U; index < output.size(); ++index) {
      output[index] = static_cast<std::uint8_t>(index + salt_generation);
    }
    ++salt_generation;
    return {.status = auth::OwnerPasswordCryptoStatus::ok};
  }

  [[nodiscard]] auth::OwnerPasswordCryptoResult derive(
      const std::span<const std::uint8_t> password, const auth::OwnerSalt& salt,
      const std::uint32_t iterations, auth::OwnerVerifier& output) noexcept override {
    ++derive_calls;
    output.fill(static_cast<std::uint8_t>(iterations & 0xFFU));
    for (std::size_t index = 0U; index < password.size(); ++index) {
      output[index % output.size()] ^= static_cast<std::uint8_t>(password[index] + index);
    }
    for (std::size_t index = 0U; index < salt.size(); ++index) {
      output[index % output.size()] ^= salt[index];
    }
    return {.status = auth::OwnerPasswordCryptoStatus::ok};
  }

  [[nodiscard]] bool constant_time_equal(const auth::OwnerVerifier& left,
                                         const auth::OwnerVerifier& right) noexcept override {
    std::uint8_t difference = 0U;
    for (std::size_t index = 0U; index < left.size(); ++index) {
      difference |= left[index] ^ right[index];
    }
    return difference == 0U;
  }

  void secure_zero(const std::span<std::uint8_t> bytes) noexcept override {
    ++scrub_calls;
    std::fill(bytes.begin(), bytes.end(), 0U);
  }

  std::size_t derive_calls{};
  std::size_t scrub_calls{};
  std::uint8_t salt_generation{1U};
};

struct ConfigurationStorage final : core::IConfigurationStorage {
  [[nodiscard]] core::ConfigurationStorageReadResult read(
      const std::span<std::uint8_t> output) noexcept override {
    if (!present) {
      return {.status = core::ConfigurationStorageStatus::not_found};
    }
    if (size > output.size()) {
      return {.status = core::ConfigurationStorageStatus::capacity_exceeded, .size = size};
    }
    std::copy_n(bytes.begin(), size, output.begin());
    return {.status = core::ConfigurationStorageStatus::ok, .size = size};
  }

  [[nodiscard]] core::ConfigurationStorageResult write(
      const std::span<const std::uint8_t> input) noexcept override {
    ++write_count;
    if ((fail_on_write_call != 0U && write_count == fail_on_write_call) ||
        input.size() > bytes.size()) {
      return {.status = core::ConfigurationStorageStatus::io_error, .detail = 0x1002U};
    }
    std::copy(input.begin(), input.end(), bytes.begin());
    size = input.size();
    present = true;
    return {.status = core::ConfigurationStorageStatus::ok};
  }

  std::array<std::uint8_t, core::kConfigurationBlobCapacity> bytes{};
  std::size_t size{};
  std::size_t write_count{};
  std::size_t fail_on_write_call{};
  bool present{};
};

struct ConfigurationApplier final : core::IConfigurationApplier {
  [[nodiscard]] bool apply(const core::ConfigurationSnapshot& snapshot) noexcept override {
    ++apply_count;
    if (fail_on_apply_call != 0U && apply_count == fail_on_apply_call) {
      return false;
    }
    return core::read_configuration_u8(snapshot, core::SettingId::brightness_level, brightness);
  }

  std::size_t apply_count{};
  std::size_t fail_on_apply_call{};
  std::uint8_t brightness{};
};

struct ConfigurationHarness {
  ConfigurationHarness() : repository(registry, storage), service(registry, repository, applier) {
    CHECK(register_complete_configuration(registry));
    CHECK_EQ(service.initialize(), core::ConfigurationInitializeStatus::ready_defaults_persisted);
  }

  core::ConfigurationRegistry registry{};
  ConfigurationStorage storage{};
  core::ConfigurationRepository repository;
  ConfigurationApplier applier{};
  core::ConfigurationService service;
};

[[nodiscard]] web::ConfigurationMutationSubmissionRequest configuration_mutation_request(
    const std::uint8_t brightness, const std::uint64_t expected_revision = 1U) noexcept {
  web::ConfigurationMutationSubmissionRequest request{
      .request_id = 1U,
      .expected_revision = expected_revision,
      .client_request_id = 301U,
  };
  CHECK(request.updates.append(core::SettingId::brightness_level,
                               core::SettingValueType::enumerated_u8,
                               std::span<const std::uint8_t>{&brightness, 1U}));
  return request;
}

[[nodiscard]] core::ConfigurationSnapshot configured_snapshot(
    const core::ConfigurationRegistry& registry) noexcept {
  core::ConfigurationSnapshot defaults{};
  CHECK_EQ(registry.defaults(defaults), core::ConfigurationValidationStatus::ok);

  network::StationNetworkProfile profile{};
  profile.assignment = network::IpAssignmentMode::static_ipv4;
  profile.static_ipv4.address = network::Ipv4Address::from_octets(192U, 168U, 10U, 25U);
  profile.static_ipv4.prefix_length = 24U;
  profile.static_ipv4.gateway = {.value = network::Ipv4Address::from_octets(192U, 168U, 10U, 1U),
                                 .present = true};
  CHECK(
      profile.static_ipv4.dns_servers.push_back(network::Ipv4Address::from_octets(1U, 1U, 1U, 1U)));
  network::SntpServerName sntp;
  CHECK(sntp.assign("time.example.test"));
  CHECK(profile.explicit_sntp_servers.push_back(sntp));
  std::array<std::uint8_t, network::kMaximumEncodedStationProfileSize> profile_bytes{};
  std::size_t profile_size{};
  CHECK_EQ(network::encode_station_network_profile(profile, profile_bytes, profile_size),
           network::NetworkConfigurationStatus::ok);

  constexpr std::string_view ssid{"Home \"Lab\""};
  constexpr std::string_view passphrase{"not-returned"};
  constexpr std::string_view mqtt_username{"local-user"};
  constexpr std::string_view mqtt_password{"broker-not-returned"};
  constexpr std::array<std::uint8_t, 1> hidden{{1U}};
  core::ConfigurationSnapshot result{};
  result.generation = 7U;
  for (const core::ConfigurationEntry& entry : defaults.entries.values()) {
    std::span<const std::uint8_t> value = defaults.value(entry);
    switch (entry.id) {
      case core::SettingId::network_station_ssid:
        value = text_bytes(ssid);
        break;
      case core::SettingId::network_station_passphrase:
        value = text_bytes(passphrase);
        break;
      case core::SettingId::network_station_hidden:
        value = hidden;
        break;
      case core::SettingId::network_station_profile:
        value = {profile_bytes.data(), profile_size};
        break;
      case core::SettingId::mqtt_username:
        value = text_bytes(mqtt_username);
        break;
      case core::SettingId::mqtt_password:
        value = text_bytes(mqtt_password);
        break;
      case core::SettingId::weather_weatherapi_api_key:
        value = text_bytes("weatherapi-fixture-secret");
        break;
      case core::SettingId::weather_yandex_api_key:
        value = text_bytes("yandex-fixture-secret");
        break;
      case core::SettingId::brightness_level:
      case core::SettingId::brightness_mode:
      case core::SettingId::brightness_day_level:
      case core::SettingId::brightness_night_level:
      case core::SettingId::brightness_night_start:
      case core::SettingId::brightness_night_end:
      case core::SettingId::system_time_zone:
      case core::SettingId::system_location_latitude:
      case core::SettingId::system_location_longitude:
      case core::SettingId::weather_enabled:
      case core::SettingId::weather_refresh_interval:
      case core::SettingId::weather_provider:
      case core::SettingId::mqtt_enabled:
      case core::SettingId::mqtt_broker_host:
      case core::SettingId::mqtt_broker_port:
      case core::SettingId::mqtt_publish_interval:
      case core::SettingId::evaluator_attention_profile:
        break;
    }
    CHECK(result.append(entry.id, entry.type, value));
  }
  CHECK_EQ(registry.validate(result), core::ConfigurationValidationStatus::ok);
  return result;
}

}  // namespace

TEST_CASE("station JSON exposes explicit startup state in one bounded stream") {
  Capture capture;
  CHECK_EQ(web::stream_station_json(nullptr, 1'000U, sink(capture)), web::WebStatusApiStatus::ok);
  CHECK_EQ(capture.body,
           "{\"state\":\"starting\",\"generation\":0,\"created_ms\":null,"
           "\"age_ms\":null,\"attention\":null,\"summary\":null,\"faults\":[],\"metrics\":[]}");
  CHECK_LE(capture.maximum_chunk, web::kWebJsonChunkBytes);
}

TEST_CASE("DIAG-021 preserves the independent AQI-021 window and input quality") {
  Capture starting;
  CHECK_EQ(web::stream_assessment_diagnostics_json(nullptr, sink(starting)),
           web::WebStatusApiStatus::ok);
  CHECK_EQ(starting.body, "{\"state\":\"starting\",\"evaluated_ms\":null,\"domains\":null}");

  core::AttentionSnapshot snapshot{};
  snapshot.evaluated_at_ms = 12'345U;
  snapshot.formaldehyde = {.level = core::ConditionLevel::fair,
                           .factor = core::FactorId::formaldehyde,
                           .quality = core::MetricQuality::degraded,
                           .reason = core::QualityReason::warming_window,
                           .has_level = true};
  snapshot.voc = {.level = core::ConditionLevel::good,
                  .quality = core::MetricQuality::degraded,
                  .reason = core::QualityReason::accuracy_not_guaranteed,
                  .has_level = true};
  Capture warming;
  CHECK_EQ(web::stream_assessment_diagnostics_json(&snapshot, sink(warming)),
           web::WebStatusApiStatus::ok);
  CHECK(warming.body.starts_with("{\"state\":\"ready\",\"evaluated_ms\":12345,\"domains\":{"));
  for (const std::string_view domain : {"\"co2\"", "\"particulate\"", "\"nox\"", "\"comfort\""}) {
    CHECK(warming.body.find(domain) != std::string::npos);
  }
  CHECK(warming.body.find("\"formaldehyde\":{\"available\":true,\"level\":\"fair\","
                          "\"quality\":\"degraded\",\"reason\":\"warming_window\","
                          "\"factor\":\"formaldehyde\"}") != std::string::npos);
  CHECK(warming.body.find("\"voc\":{\"available\":true,\"level\":\"good\","
                          "\"quality\":\"degraded\",\"reason\":\"accuracy_not_guaranteed\"") !=
        std::string::npos);
  CHECK(warming.body.find("\"nox\":{\"available\":false,\"level\":null,"
                          "\"quality\":\"unavailable\",\"reason\":\"input_unavailable\"") !=
        std::string::npos);

  snapshot.formaldehyde.quality = core::MetricQuality::valid;
  snapshot.formaldehyde.reason = core::QualityReason::none;
  Capture ready;
  CHECK_EQ(web::stream_assessment_diagnostics_json(&snapshot, sink(ready)),
           web::WebStatusApiStatus::ok);
  CHECK(ready.body.find("\"formaldehyde\":{\"available\":true,\"level\":\"fair\","
                        "\"quality\":\"valid\",\"reason\":\"none\"") != std::string::npos);
  CHECK_LE(ready.maximum_chunk, web::kWebJsonChunkBytes);
}

TEST_CASE("WEB-012 station summary uses shared selection and independent reading assessment") {
  core::StationSnapshot model{};
  core::AttentionEvaluator evaluator;
  core::AttentionInputs inputs{};
  inputs.temperature = temperature(21.0F, 1'000U);
  inputs.relative_humidity = temperature(65.0F, 1'000U);
  inputs.relative_humidity.capability = core::CapabilityId::relative_humidity;
  model.attention = evaluator.evaluate(inputs, 1'000U);
  CHECK(model.canonical_metrics.push_back(inputs.temperature));
  CHECK(model.canonical_metrics.push_back(inputs.relative_humidity));
  auto proxy = temperature(600.0F, 1'000U);
  proxy.capability = core::CapabilityId::equivalent_carbon_dioxide;
  CHECK(model.canonical_metrics.push_back(proxy));
  auto pressure = temperature(990.0F, 1'000U);
  pressure.capability = core::CapabilityId::atmospheric_pressure;
  CHECK(model.canonical_metrics.push_back(pressure));
  model.expected_capabilities = core::capability_bit(core::CapabilityId::formaldehyde);
  Capture capture;
  CHECK_EQ(web::stream_station_json(&model, 1'000U, sink(capture)), web::WebStatusApiStatus::ok);
  CHECK(capture.body.find(
            "{\"metric\":\"equivalent_carbon_dioxide\",\"group\":\"gases\",\"proxy\":true}") !=
        std::string::npos);
  CHECK(capture.body.find("{\"metric\":\"formaldehyde\",\"group\":\"gases\",\"proxy\":false}") !=
        std::string::npos);
  CHECK(capture.body.find("\"assessment\":{\"available\":true,\"level\":\"good\"") !=
        std::string::npos);
  CHECK(capture.body.find("\"assessment\":{\"available\":true,\"level\":\"poor\"") !=
        std::string::npos);
  CHECK(capture.body.find("\"assessment\":null") != std::string::npos);
  CHECK(capture.body.find("\"id\":\"equivalent_carbon_dioxide\",\"value\":600,\"unit\":\"ppm\","
                          "\"group\":\"gases\",\"show_in_summary\":true") != std::string::npos);
  CHECK(capture.body.find("\"id\":\"atmospheric_pressure\",\"value\":990,\"unit\":\"hPa\","
                          "\"group\":\"microclimate\",\"show_in_summary\":false") !=
        std::string::npos);
  CHECK_LE(capture.maximum_chunk, web::kWebJsonChunkBytes);
}

TEST_CASE("station JSON preserves current status health quality units and freshness") {
  core::StationSnapshot model{};
  model.generation = 42U;
  model.created_at_ms = 1'000U;
  model.attention.overall = {
      .level = core::ConditionLevel::fair,
      .factor = core::FactorId::temperature_high,
      .quality = core::MetricQuality::degraded,
      .reason = core::QualityReason::input_degraded,
      .has_level = true,
  };
  model.attention.dominant_factor = core::FactorId::temperature_high;
  model.attention.primary_action = core::ActionId::cool_room;
  model.attention.profile_generation = 7U;
  model.attention.base_factory_version = 1U;
  model.attention.profile_modified = true;
  model.attention.excluded_factor_mask =
      1U << core::attention_factor_index(core::FactorId::humidity_high);
  core::DriverIdentity identity{
      .driver_type = "fake",
      .manufacturer = "Test \"Lab\"",
      .model = "Line\nBreak",
      .bus_id = 0U,
      .address = 0x40U,
      .instance_id = 0x1234U,
  };
  core::DriverDiagnosticSnapshot health{};
  health.state = core::DriverState::degraded;
  health.has_success = true;
  health.last_success_ms = 900U;
  health.last_error = core::operation_error(core::OperationStatus::nack,
                                            core::OperationContext::measurement, 0x108U);
  health.consecutive_errors = 1U;
  health.acquisition_error_count = 7U;
  health.last_acquisition_error = core::operation_error(core::OperationStatus::timeout,
                                                        core::OperationContext::readiness, 0x55U);
  health.last_acquisition_error_ms = 925U;
  health.has_acquisition_error = true;
  health.device_status.supported = true;
  health.device_status.available = true;
  health.device_status.checked_ms = 975U;
  health.device_status.last_read_error =
      core::operation_error(core::OperationStatus::ok, core::OperationContext::device_status);
  health.device_status.raw_status = (1U << 21U) | (1U << 4U);
  health.device_status.fault_mask = 1U << 21U;
  CHECK(model.devices.push_back({.identity = identity, .health = health}));
  core::DriverIdentity unsupported_identity = identity;
  unsupported_identity.model = "No status";
  unsupported_identity.address = 0x41U;
  unsupported_identity.instance_id = 0x5678U;
  CHECK(model.devices.push_back({.identity = unsupported_identity, .health = {}}));
  CHECK(model.canonical_metrics.push_back(temperature(23.5F, 950U)));

  Capture capture;
  CHECK_EQ(web::stream_station_json(&model, 1'050U, sink(capture)), web::WebStatusApiStatus::ok);
  CHECK(capture.body.find("\"state\":\"ready\",\"generation\":42") != std::string::npos);
  CHECK(capture.body.find("\"overall\":{\"available\":true,\"level\":\"fair\"") !=
        std::string::npos);
  CHECK(capture.body.find("\"action\":\"cool_room\"") != std::string::npos);
  CHECK(capture.body.find("\"profile\":{\"id\":\"indoor_attention_v1\","
                          "\"base_factory_version\":1,\"configuration_generation\":7,"
                          "\"modified\":true,\"excluded_factors\":[\"humidity_high\"]}") !=
        std::string::npos);
  CHECK(capture.body.find("\"faults\":[{\"model\":\"Line\\nBreak\",\"state\":\"degraded\","
                          "\"hardware_fault\":true}]") != std::string::npos);
  CHECK(capture.body.find("\"acquisition_error_count\"") == std::string::npos);
  Capture devices;
  CHECK_EQ(web::stream_station_devices_json(model, 1'050U, sink(devices)),
           web::WebStatusApiStatus::ok);
  CHECK(devices.body.find(R"("last_success_ms":null,"last_success_age_ms":null)") !=
        std::string::npos);
  CHECK(devices.body.find(R"("last_success_ms":900,"last_success_age_ms":150)") !=
        std::string::npos);
  CHECK(devices.body.find("Test \\\"Lab\\\"") != std::string::npos);
  CHECK(devices.body.find("\"acquisition_error_count\":7") != std::string::npos);
  CHECK(devices.body.find("\"last_acquisition_error\":{\"status\":\"timeout\","
                          "\"context\":\"readiness\",\"io_operation\":\"none\","
                          "\"detail\":85,"
                          "\"occurred_ms\":925,\"age_ms\":125}") != std::string::npos);
  CHECK(devices.body.find("\"device_status\":{\"supported\":true,\"available\":true,"
                          "\"checked_ms\":975,\"age_ms\":75,\"last_error\":{"
                          "\"status\":\"ok\",\"context\":\"device_status\","
                          "\"io_operation\":\"none\",\"detail\":0},"
                          "\"raw_status\":2097168,\"fault_mask\":2097152}") != std::string::npos);
  CHECK(devices.body.find("\"device_status\":{\"supported\":false,\"available\":false,"
                          "\"checked_ms\":null,\"age_ms\":null,\"last_error\":{"
                          "\"status\":\"unsupported\",\"context\":\"device_status\","
                          "\"io_operation\":\"none\",\"detail\":0},"
                          "\"raw_status\":0,\"fault_mask\":0}") != std::string::npos);
  CHECK(capture.body.find("Line\\nBreak") != std::string::npos);
  CHECK(capture.body.find("\"state\":\"degraded\"") != std::string::npos);
  CHECK(devices.body.find("\"status\":\"nack\"") != std::string::npos);
  CHECK(capture.body.find("\"id\":\"temperature\",\"value\":23.5,\"unit\":\"degC\"") !=
        std::string::npos);
  CHECK(capture.body.find("\"age_ms\":100") != std::string::npos);
  CHECK(capture.body.find("\"quality\":\"degraded\",\"reason\":"
                          "\"accuracy_not_guaranteed\"") != std::string::npos);
  CHECK(capture.chunk_count > 1U);
  CHECK_LE(capture.maximum_chunk, web::kWebJsonChunkBytes);
}

TEST_CASE("entity tags are fixed and compare without hidden compatibility parsing") {
  const web::WebEntityTag station = web::station_entity_tag(17U, 42U);
  const web::WebEntityTag configuration = web::configuration_entity_tag(7U);
  const web::WebEntityTag system = web::system_health_entity_tag(17U, 3U);
  CHECK_FALSE(web::entity_tag_matches(system.view(), web::system_health_entity_tag(18U, 3U)));
  CHECK_EQ(station.view(), "\"station-0000000000000011-42\"");
  CHECK_EQ(configuration.view(), "\"config-7\"");
  CHECK_EQ(system.view(), "\"s-0000000000000011-3\"");
  CHECK(web::entity_tag_matches("\"station-0000000000000011-42\"", station));
  CHECK(web::entity_tag_matches("\"config-7\"", configuration));
  CHECK_FALSE(web::entity_tag_matches("W/\"station-0000000000000011-42\"", station));
  CHECK_FALSE(web::entity_tag_matches(station.view(), web::station_entity_tag(17U, 41U)));
  CHECK_FALSE(web::entity_tag_matches(station.view(), web::station_entity_tag(18U, 42U)));
}

TEST_CASE("history validates one boot, range, and stable wall time projection") {
  const history::TrendHistorySnapshot snapshot{.revision = 99U};
  const web::HistoryRequest selected{.metric_index = 4U};
  const auto unsynchronized = web::history_entity_tag(1U, snapshot, selected, {});
  CHECK(unsynchronized.view().starts_with("\"h-"));
  CHECK_FALSE(web::entity_tag_matches(unsynchronized.view(),
                                      web::history_entity_tag(1U, snapshot, {}, {})));
  CHECK_FALSE(web::entity_tag_matches(
      unsynchronized.view(),
      web::history_entity_tag(1U, snapshot, {.metric_index = 4U, .maximum_bucket_count = 36U},
                              {})));
  CHECK_FALSE(web::entity_tag_matches(unsynchronized.view(),
                                      web::history_entity_tag(2U, snapshot, selected, {})));

  time::WallClockSnapshot wall_time{.validity = time::WallClockValidity::valid,
                                    .source = time::WallClockSource::sntp,
                                    .last_sync_unix_seconds = 1'700'000'000,
                                    .last_sync_ms = 9'000U};
  CHECK(wall_time.time_zone.assign("UTC"));
  const auto synchronized = web::history_entity_tag(1U, snapshot, selected, wall_time);
  CHECK_FALSE(web::entity_tag_matches(unsynchronized.view(), synchronized));
  CHECK_NE(web::history_entity_tag(1U, snapshot, selected, wall_time, 7U).view(),
           web::history_entity_tag(1U, snapshot, selected, wall_time, 8U).view());
  CHECK_EQ(web::history_entity_tag(1U, snapshot, {}, wall_time, 7U).view(),
           web::history_entity_tag(1U, snapshot, {}, wall_time, 8U).view());
  wall_time.captured_ms = 20'000U;
  wall_time.utc_unix_seconds = 1'700'000'011;
  CHECK(web::entity_tag_matches(synchronized.view(),
                                web::history_entity_tag(1U, snapshot, selected, wall_time)));
  ++wall_time.last_sync_unix_seconds;
  CHECK_FALSE(web::entity_tag_matches(synchronized.view(),
                                      web::history_entity_tag(1U, snapshot, selected, wall_time)));
  --wall_time.last_sync_unix_seconds;
  CHECK(wall_time.time_zone.assign("Europe/Moscow"));
  CHECK_FALSE(web::entity_tag_matches(synchronized.view(),
                                      web::history_entity_tag(1U, snapshot, selected, wall_time)));
}

TEST_CASE("history query selects a known metric and rejects ambiguous projections") {
  web::HistoryRequest request{};
  CHECK(web::parse_history_query({}, request));
  CHECK_FALSE(request.includes_series());
  CHECK_EQ(request.maximum_bucket_count, 0U);

  CHECK(web::parse_history_query("metric=temperature", request));
  CHECK(request.includes_series());
  CHECK_EQ(request.metric_index, 4U);
  CHECK_EQ(request.maximum_bucket_count, 0U);

  CHECK(web::parse_history_query("buckets=36&metric=nox_index", request));
  CHECK_EQ(request.metric_index, 8U);
  CHECK_EQ(request.maximum_bucket_count, 36U);

  for (const std::string_view invalid : {
           "buckets=36",
           "metric=unknown",
           "metric=temperature&metric=temperature",
           "metric=temperature&buckets=0",
           "metric=temperature&buckets=289",
           "metric=temperature&buckets=36&extra=true",
           "metric=temperature&",
       }) {
    CHECK_FALSE(web::parse_history_query(invalid, request));
  }
}

TEST_CASE("system health JSON exposes safe-default storage fallback without stored values") {
  core::SystemHealthSnapshot health{};
  health.revision = 3U;
  health.project_storage.status = core::SystemSubsystemStatus::healthy;
  health.configuration.status = core::SystemSubsystemStatus::degraded;
  health.configuration.initialization = core::ConfigurationInitializeStatus::ready_safe_defaults;
  health.configuration.initialization_available = true;
  health.configuration.load = core::ConfigurationLoadStatus::incompatible;
  health.configuration.storage_detail = 0x108U;
  health.authentication.status = core::SystemSubsystemStatus::healthy;
  health.authentication.authority = core::AuthenticationAuthorityState::open;
  health.inventory.status = core::SystemSubsystemStatus::healthy;
  health.inventory.load = core::InventoryLoadStatus::valid;
  health.inventory.reconciliation = core::InventoryReconciliationStatus::ok;
  health.inventory.reconciliation_available = true;
  health.inventory.generation = 4U;
  health.inventory.accepted_count = 5U;
  health.inventory.found_count = 5U;
  health.inventory.matched_count = 5U;
  health.station = core::SystemSubsystemStatus::healthy;

  Capture capture;
  CHECK_EQ(web::stream_system_health_json(health, 12'345U, sink(capture)),
           web::WebStatusApiStatus::ok);
  CHECK(capture.body.find("\"revision\":3,\"uptime_ms\":12345") != std::string::npos);
  CHECK(capture.body.find("\"status\":\"degraded\",\"issue\":"
                          "\"configuration_safe_defaults\"") != std::string::npos);
  CHECK(capture.body.find("\"initialization\":\"ready_safe_defaults\"") != std::string::npos);
  CHECK(capture.body.find("\"load\":\"incompatible\"") != std::string::npos);
  CHECK(capture.body.find("\"storage_detail\":264") != std::string::npos);
  CHECK(capture.body.find("\"authentication\":{\"status\":\"healthy\",\"authority\":\"open\"") !=
        std::string::npos);
  CHECK(capture.body.find("password") == std::string::npos);
  CHECK(capture.body.find("verifier") == std::string::npos);
  CHECK(capture.body.find("salt") == std::string::npos);
  CHECK(capture.body.find("\"accepted\":5,\"found\":5,\"matched\":5") != std::string::npos);
  CHECK_LE(capture.maximum_chunk, web::kWebJsonChunkBytes);
}

TEST_CASE(
    "MQTT diagnostics JSON exposes bounded publisher state without configuration or secrets") {
  mqtt::PublisherDiagnostics diagnostics{};
  diagnostics.enabled = true;
  diagnostics.state = mqtt::PublisherState::connected;
  diagnostics.session_usable = true;
  diagnostics.last_published_generation = 42U;
  diagnostics.last_publish_ms = 10'000U;
  diagnostics.connection_count = 3U;
  diagnostics.disconnect_count = 2U;
  diagnostics.publication_failure_count = 1U;

  Capture capture;
  Capture reversed;
  CHECK_EQ(web::stream_mqtt_diagnostics_json(diagnostics, 9'999U, sink(reversed)),
           web::WebStatusApiStatus::ok);
  CHECK(reversed.body.find(R"("generation":42,"timestamp_ms":10000,"age_ms":null)") !=
        std::string::npos);
  CHECK_EQ(web::stream_mqtt_diagnostics_json(diagnostics, 12'000U, sink(capture)),
           web::WebStatusApiStatus::ok);
  CHECK(capture.body.find("\"enabled\":true,\"state\":\"connected\"") != std::string::npos);
  CHECK(capture.body.find("\"generation\":42,\"timestamp_ms\":10000,\"age_ms\":2000") !=
        std::string::npos);
  CHECK(capture.body.find("\"connections\":3,\"disconnects\":2,\"publication_failures\":1") !=
        std::string::npos);
  CHECK(capture.body.find("password") == std::string::npos);
  CHECK(capture.body.find("broker") == std::string::npos);
}

TEST_CASE("system health JSON reports unavailable typed phases and bounded sink failure") {
  core::SystemHealthSnapshot health{};
  Capture capture;
  CHECK_EQ(web::stream_system_health_json(health, 0U, sink(capture)), web::WebStatusApiStatus::ok);
  CHECK(capture.body.find("\"status\":\"starting\",\"issue\":\"none\"") != std::string::npos);
  CHECK(capture.body.find("\"initialization\":null") != std::string::npos);
  CHECK(capture.body.find("\"reconciliation\":null") != std::string::npos);

  Capture rejecting;
  rejecting.accepted_chunks = 0U;
  CHECK_EQ(web::stream_system_health_json(health, 0U, sink(rejecting)),
           web::WebStatusApiStatus::write_failed);
}

TEST_CASE("LIGHT-004 diagnostics separates disabled, dark, saturated and unavailable samples") {
  core::AmbientLightSnapshot value{};
  Capture empty;
  CHECK_EQ(web::stream_ambient_light_json(value, 100, sink(empty)), web::WebStatusApiStatus::ok);
  CHECK_NE(empty.body.find("\"state\":\"disabled\""), std::string::npos);
  CHECK_NE(empty.body.find("\"sample\":null"), std::string::npos);
  value.state = core::AmbientLightState::operational;
  value.identified = true;
  value.has_sample = true;
  value.sampled_ms = 100;
  Capture dark;
  CHECK_EQ(web::stream_ambient_light_json(value, 200, sink(dark)), web::WebStatusApiStatus::ok);
  CHECK_NE(dark.body.find("\"current\":true"), std::string::npos);
  CHECK_NE(dark.body.find("\"lux\":0"), std::string::npos);
  value.saturated = true;
  value.error_count = 1;
  value.last_failure =
      core::operation_error(core::OperationStatus::nack, core::OperationContext::measurement, 123);
  Capture saturated;
  CHECK_EQ(web::stream_ambient_light_json(value, 201, sink(saturated)),
           web::WebStatusApiStatus::ok);
  CHECK_NE(saturated.body.find("\"saturated\":true"), std::string::npos);
  CHECK_NE(saturated.body.find("\"detail\":123"), std::string::npos);
  value.state = core::AmbientLightState::unavailable;
  Capture unavailable;
  CHECK_EQ(web::stream_ambient_light_json(value, 202, sink(unavailable)),
           web::WebStatusApiStatus::ok);
  CHECK_NE(unavailable.body.find("\"current\":false"), std::string::npos);
  CHECK_NE(unavailable.body.find("\"sample\":{\"lux\":0"), std::string::npos);
  Capture rejecting;
  rejecting.accepted_chunks = 0;
  CHECK_EQ(web::stream_ambient_light_json(value, 203, sink(rejecting)),
           web::WebStatusApiStatus::write_failed);
}

TEST_CASE("system time JSON keeps UTC authority distinct from local projection") {
  time::WallClockSnapshot snapshot{};
  snapshot.validity = time::WallClockValidity::valid;
  snapshot.source = time::WallClockSource::sntp;
  snapshot.last_result = time::WallClockSynchronizationResult::success;
  snapshot.last_attempt_source = time::WallClockSource::sntp;
  CHECK(snapshot.time_zone.assign("Europe/Moscow"));
  snapshot.utc_unix_seconds = 1'700'000'004;
  snapshot.last_sync_unix_seconds = 1'700'000'000;
  snapshot.captured_ms = 5'000;
  snapshot.synchronization_age_ms = 4'000;
  snapshot.last_attempt_age_ms = 4'000;

  Capture capture;
  CHECK_EQ(web::stream_system_time_json(snapshot, sink(capture)), web::WebStatusApiStatus::ok);
  CHECK(capture.body.find("\"validity\":\"valid\",\"source\":\"sntp\"") != std::string::npos);
  CHECK(capture.body.find("\"time_zone\":\"Europe/Moscow\"") != std::string::npos);
  CHECK(capture.body.find("\"catalog_version\":\"2026f\"") != std::string::npos);
  CHECK(capture.body.find("\"utc_unix_seconds\":1700000004") != std::string::npos);
  CHECK(capture.body.find("\"result\":\"success\",\"source\":\"sntp\"") != std::string::npos);
  CHECK_LE(capture.maximum_chunk, web::kWebJsonChunkBytes);
}

TEST_CASE("time-zone catalogue JSON streams every sorted name and bounds sink failure") {
  Capture capture;
  CHECK_EQ(web::stream_time_zone_catalog_json(sink(capture)), web::WebStatusApiStatus::ok);
  CHECK(capture.body.starts_with(
      "{\"catalog_version\":\"2026f\",\"count\":597,\"zones\":[\"Africa/Abidjan\""));
  CHECK(capture.body.find("\"Etc/UTC\"") != std::string::npos);
  CHECK(capture.body.find("\"Europe/Moscow\"") != std::string::npos);
  CHECK(capture.body.ends_with("\"Zulu\"]}"));
  CHECK_LE(capture.maximum_chunk, web::kWebJsonChunkBytes);

  Capture rejecting;
  rejecting.accepted_chunks = 0U;
  CHECK_EQ(web::stream_time_zone_catalog_json(sink(rejecting)),
           web::WebStatusApiStatus::write_failed);
}

TEST_CASE("platform diagnostics JSON is complete, bounded, and secret-free") {
  core::PlatformDiagnosticsSnapshot snapshot{};
  CHECK(snapshot.build.project.assign("enenra"));
  CHECK(snapshot.build.version.assign("0.1.0-dev"));
  CHECK(snapshot.build.compiled_date.assign("2026-08-30"));
  CHECK(snapshot.build.compiled_time.assign("00:42:17Z"));
  CHECK(snapshot.build.idf_version.assign("v6.0.2"));
  CHECK(snapshot.build.app_elf_sha256.assign(
      "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef"));
  CHECK(snapshot.build.board_profile.assign("ai-s3-devkitc1-n16r8"));
  snapshot.platform = {.core_count = 2U, .silicon_revision = 1U, .configured_cpu_mhz = 240U};
  snapshot.reset_reason = core::PlatformResetReason::brownout;
  snapshot.reset_code = 9U;
  snapshot.uptime_ms = 123'456U;
  snapshot.resources.internal_heap = {
      .total_bytes = 400'000U,
      .free_bytes = 300'000U,
      .minimum_free_bytes = 200'000U,
      .largest_free_block_bytes = 100'000U,
      .used_percent_hundredths = 2'500U,
      .peak_used_percent_hundredths = 5'000U,
  };
  snapshot.resources.current_task_stack = {
      .total_bytes = 6'144U,
      .minimum_free_bytes = 2'048U,
      .peak_used_percent_hundredths = 6'667U,
  };
  snapshot.resources.current_task_execution = {
      .affinity_core = 0, .observed_core = 0U, .priority = 5U};
  snapshot.station_loop = {
      .available = true,
      .station_task_stack_available = true,
      .cycle_count = 120U,
      .window_duration_ms = 30'000U,
      .cycle_wall_total_us = 2'000'000U,
      .cycle_wall_max_us = 30'000U,
      .scheduler_late_max_ms = 4U,
      .cycle_wall_share_percent_hundredths = 667U,
      .station_task_stack =
          {
              .total_bytes = 8'192U,
              .minimum_free_bytes = 4'096U,
              .peak_used_percent_hundredths = 5'000U,
          },
      .task_execution = {.affinity_core = 1, .observed_core = 1U, .priority = 6U},
  };
  snapshot.weather_worker = {
      .available = true,
      .task_stack =
          {
              .total_bytes = 6'144U,
              .minimum_free_bytes = 3'072U,
              .peak_used_percent_hundredths = 5'000U,
          },
      .task_execution = {.affinity_core = 0, .observed_core = 0U, .priority = 4U},
  };
  snapshot.gui_task = snapshot.weather_worker;
  snapshot.gui_task.task_execution = {.affinity_core = 1, .observed_core = 1U, .priority = 4U};
  snapshot.features = {
      .sensor_driver_capacity = 5U,
      .sensor_station = true,
      .network = true,
      .trend_history = true,
      .web_status = true,
      .mqtt_telemetry = true,
      .rgb_output = true,
      .protected_storage = false,
  };

  Capture capture;
  CHECK_EQ(web::stream_platform_diagnostics_json(snapshot, sink(capture)),
           web::WebStatusApiStatus::ok);
  CHECK(capture.body.find("\"uptime_ms\":123456") != std::string::npos);
  CHECK(capture.body.find("\"version\":\"0.1.0-dev\"") != std::string::npos);
  CHECK(capture.body.find("\"compiled_date\":\"2026-08-30\"") != std::string::npos);
  CHECK(capture.body.find("\"compiled_time\":\"00:42:17Z\"") != std::string::npos);
  CHECK(capture.body.find("\"reset\":{\"reason\":\"brownout\",\"code\":9}") != std::string::npos);
  CHECK(capture.body.find("\"internal_heap\":{\"present\":true,\"total_bytes\":400000") !=
        std::string::npos);
  CHECK(capture.body.find("\"largest_free_block_bytes\":100000") != std::string::npos);
  CHECK(capture.body.find("\"used_percent\":25") != std::string::npos);
  CHECK(capture.body.find("\"psram\":{\"present\":false,\"total_bytes\":0") != std::string::npos);
  CHECK(capture.body.find(R"("web_task_stack":{"total_bytes":6144,"minimum_free_bytes":2048,)") !=
        std::string::npos);
  enenra::json::Reader reader{mutable_bytes(capture.body)};
  CHECK(reader.skip_value());
  CHECK(reader.complete());
  CHECK(capture.body.find("\"station_loop\":{\"available\":true") != std::string::npos);
  CHECK(capture.body.find(
            "\"web_task_execution\":{\"affinity_core\":0,\"observed_core\":0,\"priority\":5}") !=
        std::string::npos);
  CHECK(capture.body.find(
            "\"task_execution\":{\"affinity_core\":1,\"observed_core\":1,\"priority\":6}") !=
        std::string::npos);
  CHECK(capture.body.find("\"cycle_wall_share_percent\":6.67") != std::string::npos);
  CHECK(capture.body.find("\"station_task_stack\":{\"available\":true,\"total_bytes\":8192,"
                          "\"minimum_free_bytes\":4096,\"peak_used_percent\":50}") !=
        std::string::npos);
  CHECK(capture.body.find("\"task_stack\":{\"total_bytes\":6144,\"minimum_free_bytes\":3072,"
                          "\"peak_used_percent\":50}") != std::string::npos);
  CHECK(capture.body.find("\"weather_worker\":{\"available\":true") != std::string::npos);
  CHECK(capture.body.find("\"gui_task\":{\"available\":true") != std::string::npos);
  CHECK(capture.body.find(
            "\"task_execution\":{\"affinity_core\":0,\"observed_core\":0,\"priority\":4}") !=
        std::string::npos);
  CHECK(capture.body.find("\"sensor_driver_capacity\":5") != std::string::npos);
  CHECK(capture.body.find("passphrase") == std::string::npos);
  CHECK_LE(capture.maximum_chunk, web::kWebJsonChunkBytes);

  Capture rejecting;
  rejecting.accepted_chunks = 0U;
  CHECK_EQ(web::stream_platform_diagnostics_json(snapshot, sink(rejecting)),
           web::WebStatusApiStatus::write_failed);
}

TEST_CASE(
    "platform task evidence distinguishes unbound execution from an unavailable station window") {
  core::PlatformDiagnosticsSnapshot snapshot{};
  snapshot.resources.current_task_execution = {
      .affinity_core = -1, .observed_core = 1U, .priority = 5U};
  Capture capture;
  CHECK_EQ(web::stream_platform_diagnostics_json(snapshot, sink(capture)),
           web::WebStatusApiStatus::ok);
  CHECK(capture.body.find(
            "\"web_task_execution\":{\"affinity_core\":-1,\"observed_core\":1,\"priority\":5}") !=
        std::string::npos);
  CHECK(capture.body.find("\"station_loop\":{\"available\":false}") != std::string::npos);
  CHECK(capture.body.find("\"weather_worker\":{\"available\":false}") != std::string::npos);
  CHECK(capture.body.find("\"gui_task\":{\"available\":false}") != std::string::npos);
  CHECK(capture.body.find("\"task_execution\":") == std::string::npos);
}

TEST_CASE("network diagnostics JSON is complete bounded and secret-free") {
  network::NetworkDiagnosticsSnapshot snapshot{};
  snapshot.runtime.station_state = network::NetworkStationState::reconnect_wait;
  snapshot.runtime.captive_state = network::CaptiveTransitionState::captive_available;
  snapshot.runtime.last_failure = network::NetworkPlatformFailure::authentication_rejected;
  snapshot.runtime.last_platform_detail = 202U;
  snapshot.runtime.reconnect_attempt_count = 3U;
  snapshot.runtime.next_action_ms = 13'000U;
  snapshot.runtime.dropped_platform_event_count = 2U;
  snapshot.runtime.captive_client_count = 1U;
  CHECK(snapshot.device_names.hostname.assign("enenra-a1b2c3"));
  CHECK(snapshot.device_names.mdns_name.assign("enenra-a1b2c3.local"));
  CHECK(snapshot.accepted_ssid.assign("public-network-name"));
  snapshot.station_ipv4 = {.value = network::Ipv4Address::from_octets(192U, 0U, 2U, 42U),
                           .present = true};
  snapshot.assignment = network::IpAssignmentMode::static_ipv4;
  snapshot.station_configured = true;
  snapshot.captive_access_active = true;

  Capture capture;
  CHECK_EQ(web::stream_network_diagnostics_json(snapshot, 10'000U, sink(capture)),
           web::WebStatusApiStatus::ok);
  CHECK(capture.body.find("\"configured\":true,\"state\":\"reconnect_wait\"") != std::string::npos);
  CHECK(capture.body.find("\"accepted_ssid\":\"public-network-name\"") != std::string::npos);
  CHECK(capture.body.find("\"assignment\":\"static_ipv4\"") != std::string::npos);
  CHECK(capture.body.find("\"ipv4\":\"192.0.2.42\"") != std::string::npos);
  CHECK(capture.body.find("\"mdns_name\":\"enenra-a1b2c3.local\"") != std::string::npos);
  CHECK(capture.body.find("\"active\":true,\"state\":\"captive_available\"") != std::string::npos);
  CHECK(capture.body.find("\"status\":\"authentication_rejected\",\"detail\":202") !=
        std::string::npos);
  CHECK(capture.body.find("\"next_action_ms\":13000,\"next_action_in_ms\":3000") !=
        std::string::npos);
  CHECK(capture.body.find("\"dropped_platform_events\":2") != std::string::npos);
  CHECK(capture.body.find("passphrase") == std::string::npos);
  CHECK(capture.body.find("never-exposed-password") == std::string::npos);
  CHECK_LE(capture.maximum_chunk, web::kWebJsonChunkBytes);

  Capture rejecting;
  rejecting.accepted_chunks = 0U;
  CHECK_EQ(web::stream_network_diagnostics_json(snapshot, 10'000U, sink(rejecting)),
           web::WebStatusApiStatus::write_failed);
}

TEST_CASE("configuration JSON exposes explicit startup state and generation entity tag") {
  core::ConfigurationRegistry registry;
  CHECK(register_complete_configuration(registry));
  Capture capture;
  CHECK_EQ(web::stream_configuration_json(registry, nullptr, sink(capture)),
           web::WebConfigurationApiStatus::ok);
  CHECK_EQ(capture.body, "{\"state\":\"starting\",\"revision\":0,\"settings\":[]}");
  CHECK_EQ(web::configuration_entity_tag(7U).view(), "\"config-7\"");
  CHECK_LE(capture.maximum_chunk, web::kWebJsonChunkBytes);
}

TEST_CASE("configuration JSON projects the complete registry and never returns a secret") {
  core::ConfigurationRegistry registry;
  CHECK(register_complete_configuration(registry));
  const core::ConfigurationSnapshot configuration = configured_snapshot(registry);
  web::ConfigurationClientSnapshot public_configuration;
  CHECK_EQ(public_configuration.capture(registry, configuration),
           web::WebConfigurationApiStatus::ok);
  const std::string_view public_bytes{reinterpret_cast<const char*>(&public_configuration),
                                      sizeof(public_configuration)};
  for (const std::string_view secret : {"weatherapi-fixture-secret", "yandex-fixture-secret",
                                        "broker-not-returned", "not-returned"}) {
    CHECK(public_bytes.find(secret) == std::string_view::npos);
  }
  Capture capture;
  CHECK_EQ(web::stream_configuration_json(registry, &public_configuration, sink(capture)),
           web::WebConfigurationApiStatus::ok);
  CHECK(capture.body.find("\"state\":\"ready\",\"revision\":7") != std::string::npos);
  CHECK(capture.body.find("\"key\":\"brightness.level\"") != std::string::npos);
  CHECK(capture.body.find("\"options\":[\"night\",\"low\",\"medium\",\"high\"]") !=
        std::string::npos);
  CHECK(capture.body.find("\"active\":\"high\",\"default\":\"high\"") != std::string::npos);
  CHECK(capture.body.find("\"key\":\"system.location.latitude\"") != std::string::npos);
  CHECK(capture.body.find("\"key\":\"system.location.longitude\"") != std::string::npos);
  CHECK(capture.body.find("\"key\":\"system.location.label\"") == std::string::npos);
  CHECK(capture.body.find("\"key\":\"evaluator.attention_profile\"") != std::string::npos);
  CHECK(capture.body.find(std::string{"\"active\":"} + std::string{kFactoryAttentionProfileJson}) !=
        std::string::npos);
  CHECK(capture.body.find("\"key\":\"weather.enabled\"") != std::string::npos);
  CHECK(capture.body.find("\"key\":\"weather.provider\"") != std::string::npos);
  for (const auto key : {"weather.weatherapi.api_key", "weather.yandex.api_key"}) {
    const auto start = capture.body.find(std::string{"\"key\":\""} + key + "\"");
    CHECK(start != std::string::npos);
    if (start != std::string::npos) {
      const auto descriptor = capture.body.substr(start, capture.body.find('}', start) - start);
      CHECK(descriptor.find("\"active\":null,\"default\":null,\"configured\":true") !=
            std::string::npos);
    }
  }
  CHECK(capture.body.find("weatherapi-fixture-secret") == std::string::npos);
  CHECK(capture.body.find("yandex-fixture-secret") == std::string::npos);
  CHECK(capture.body.find("Home \\\"Lab\\\"") != std::string::npos);
  CHECK(capture.body.find("\"key\":\"network.station.passphrase\"") != std::string::npos);
  CHECK(capture.body.find("\"key\":\"mqtt.password\"") != std::string::npos);
  CHECK(capture.body.find("\"active\":null,\"default\":null,\"configured\":true") !=
        std::string::npos);
  CHECK(capture.body.find("not-returned") == std::string::npos);
  CHECK(capture.body.find("broker-not-returned") == std::string::npos);
  CHECK(capture.body.find("\"disclosure\":\"expert\"") != std::string::npos);
  CHECK(capture.body.find("\"assignment\":\"static\"") != std::string::npos);
  CHECK(capture.body.find("\"address\":\"192.168.10.25\"") != std::string::npos);
  CHECK(capture.body.find("\"gateway\":\"192.168.10.1\"") != std::string::npos);
  CHECK(capture.body.find("\"dns\":[\"1.1.1.1\"]") != std::string::npos);
  CHECK(capture.body.find("\"sntp_servers\":[\"time.example.test\"]") != std::string::npos);
  CHECK(capture.chunk_count > 1U);
  CHECK_LE(capture.maximum_chunk, web::kWebJsonChunkBytes);
}

TEST_CASE("configuration JSON reports an empty secret only as unconfigured") {
  core::ConfigurationRegistry registry;
  CHECK(register_complete_configuration(registry));
  core::ConfigurationSnapshot defaults{};
  CHECK_EQ(registry.defaults(defaults), core::ConfigurationValidationStatus::ok);
  web::ConfigurationClientSnapshot public_configuration;
  CHECK_EQ(public_configuration.capture(registry, defaults), web::WebConfigurationApiStatus::ok);

  Capture capture;
  CHECK_EQ(web::stream_configuration_json(registry, &public_configuration, sink(capture)),
           web::WebConfigurationApiStatus::ok);
  CHECK(capture.body.find("\"key\":\"network.station.passphrase\"") != std::string::npos);
  CHECK(capture.body.find("\"active\":null,\"default\":null,\"configured\":false") !=
        std::string_view::npos);
}

TEST_CASE("configuration JSON rejects malformed snapshots and bounded sink failure") {
  core::ConfigurationRegistry registry;
  CHECK(register_complete_configuration(registry));
  core::ConfigurationSnapshot malformed{};
  CHECK(malformed.append(registry.descriptors().front().id, registry.descriptors().front().type,
                         registry.descriptors().front().default_value));
  web::ConfigurationClientSnapshot public_configuration;
  CHECK_EQ(public_configuration.capture(registry, malformed),
           web::WebConfigurationApiStatus::invalid_snapshot);
  Capture invalid;
  CHECK_EQ(web::stream_configuration_json(registry, &public_configuration, sink(invalid)),
           web::WebConfigurationApiStatus::invalid_snapshot);
  CHECK(invalid.body.empty());

  const core::ConfigurationSnapshot configuration = configured_snapshot(registry);
  CHECK_EQ(public_configuration.capture(registry, configuration),
           web::WebConfigurationApiStatus::ok);
  Capture rejecting;
  rejecting.accepted_chunks = 0U;
  CHECK_EQ(web::stream_configuration_json(registry, &public_configuration, sink(rejecting)),
           web::WebConfigurationApiStatus::write_failed);
}

TEST_CASE("configuration mutation parser owns one strict eligible update set") {
  core::ConfigurationRegistry registry;
  CHECK(register_complete_configuration(registry));
  std::string body =
      R"({"expected_revision":7,"client_request_id":301,"owner_password":"device-pass","updates":{"brightness.level":"low"}})";
  web::ParsedConfigurationMutationRequest parsed{};
  CHECK_EQ(web::parse_configuration_mutation_request(registry, mutable_bytes(body), parsed),
           web::ConfigurationMutationParseStatus::ok);
  CHECK_EQ(parsed.expected_revision, 7U);
  CHECK_EQ(parsed.client_request_id, 301U);
  CHECK_EQ(decoded_text(parsed.owner_password), "device-pass");
  CHECK_EQ(parsed.updates.entries.size(), 1U);
  const core::ConfigurationEntry& update = parsed.updates.entries[0];
  CHECK_EQ(update.id, core::SettingId::brightness_level);
  CHECK_EQ(update.type, core::SettingValueType::enumerated_u8);
  CHECK_EQ(parsed.updates.value(update).size(), 1U);
  CHECK_EQ(parsed.updates.value(update).front(),
           static_cast<std::uint8_t>(presentation::BrightnessLevel::low));
}

TEST_CASE("configuration mutation accepts the write-only MQTT secret without returning it") {
  core::ConfigurationRegistry registry;
  CHECK(register_complete_configuration(registry));
  std::string body =
      R"({"expected_revision":7,"client_request_id":302,"updates":{"mqtt.username":"local-user","mqtt.password":"broker-secret"}})";
  web::ParsedConfigurationMutationRequest parsed{};
  CHECK_EQ(web::parse_configuration_mutation_request(registry, mutable_bytes(body), parsed),
           web::ConfigurationMutationParseStatus::ok);
  CHECK_EQ(parsed.updates.entries.size(), 2U);
  const core::ConfigurationEntry* password{};
  for (const core::ConfigurationEntry& entry : parsed.updates.entries.values()) {
    if (entry.id == core::SettingId::mqtt_password) {
      password = &entry;
    }
  }
  CHECK(password != nullptr);
  if (password != nullptr) {
    CHECK_EQ(decoded_text(parsed.updates.value(*password)), "broker-secret");
  }
}

TEST_CASE("WTHR-018 PATCH accepts a staged provider and two bounded write-only credentials") {
  core::ConfigurationRegistry registry;
  CHECK(register_complete_configuration(registry));
  const std::string key(weather::kMaximumWeatherKeyBytes, '~');
  std::string body = R"({"expected_revision":7,"client_request_id":309,"updates":{)"
                     R"("weather.provider":"yandex","weather.enabled":false,)"
                     R"("weather.weatherapi.api_key":")" +
                     key + R"(","weather.yandex.api_key":")" + key + "\"}}";
  web::ParsedConfigurationMutationRequest parsed{};
  CHECK_EQ(web::parse_configuration_mutation_request(registry, mutable_bytes(body), parsed),
           web::ConfigurationMutationParseStatus::ok);
  CHECK_EQ(parsed.updates.entries.size(), 4U);
  for (const auto& entry : parsed.updates.entries.values()) {
    if (entry.id == core::SettingId::weather_weatherapi_api_key ||
        entry.id == core::SettingId::weather_yandex_api_key) {
      CHECK_EQ(decoded_text(parsed.updates.value(entry)), key);
    }
  }
}

TEST_CASE("configuration mutation parser decodes shared system location values") {
  core::ConfigurationRegistry registry;
  CHECK(register_complete_configuration(registry));
  std::string body =
      R"({"expected_revision":7,"client_request_id":307,"updates":{"system.location.latitude":55.7558,"system.location.longitude":37.6173}})";
  web::ParsedConfigurationMutationRequest parsed{};
  CHECK_EQ(web::parse_configuration_mutation_request(registry, mutable_bytes(body), parsed),
           web::ConfigurationMutationParseStatus::ok);
  CHECK_EQ(parsed.updates.entries.size(), 2U);

  const core::ConfigurationEntry* latitude{};
  for (const core::ConfigurationEntry& entry : parsed.updates.entries.values()) {
    if (entry.id == core::SettingId::system_location_latitude) {
      latitude = &entry;
    }
  }
  CHECK(latitude != nullptr);
  std::int32_t decoded{};
  if (latitude != nullptr) {
    CHECK(location::decode_coordinate(parsed.updates.value(*latitude), decoded));
    CHECK_EQ(decoded, 55'755'800);
  }
}

TEST_CASE("configuration mutation profile JSON is complementary with the read projection") {
  core::ConfigurationRegistry registry;
  CHECK(register_complete_configuration(registry));
  std::string body =
      std::string{
          R"({"expected_revision":7,"client_request_id":308,"updates":{"evaluator.attention_profile":)"} +
      std::string{kFactoryAttentionProfileJson} + "}}";
  web::ParsedConfigurationMutationRequest parsed{};
  CHECK_EQ(web::parse_configuration_mutation_request(registry, mutable_bytes(body), parsed),
           web::ConfigurationMutationParseStatus::ok);
  CHECK_EQ(parsed.updates.entries.size(), 1U);
  const core::ConfigurationEntry& update = parsed.updates.entries[0];
  CHECK_EQ(update.id, core::SettingId::evaluator_attention_profile);
  core::AttentionProfile decoded{};
  CHECK_EQ(core::decode_attention_profile(parsed.updates.value(update), decoded),
           core::AttentionProfileStatus::ok);
  CHECK_EQ(decoded, core::kFactoryAttentionProfile);
}

TEST_CASE("configuration mutation rejects invalid attention profile as one update") {
  core::ConfigurationRegistry registry;
  CHECK(register_complete_configuration(registry));
  std::string invalid{kFactoryAttentionProfileJson};
  const std::string original{"\"particulate_window_seconds\":300"};
  const std::size_t offset = invalid.find(original);
  CHECK_NE(offset, std::string::npos);
  if (offset != std::string::npos) {
    invalid.replace(offset, original.size(), "\"particulate_window_seconds\":120");
  }
  std::string body =
      std::string{
          R"({"expected_revision":7,"client_request_id":309,"updates":{"evaluator.attention_profile":)"} +
      invalid + "}}";
  web::ParsedConfigurationMutationRequest parsed{};
  CHECK_EQ(web::parse_configuration_mutation_request(registry, mutable_bytes(body), parsed),
           web::ConfigurationMutationParseStatus::invalid_value);
  CHECK(parsed.updates.entries.empty());

  invalid = std::string{kFactoryAttentionProfileJson};
  const std::string formaldehyde_original{"\"formaldehyde\":[40,80,100]"};
  const std::size_t formaldehyde_offset = invalid.find(formaldehyde_original);
  CHECK_NE(formaldehyde_offset, std::string::npos);
  if (formaldehyde_offset != std::string::npos) {
    invalid.replace(formaldehyde_offset, formaldehyde_original.size(),
                    "\"formaldehyde\":[40,80,2000.1]");
  }
  body =
      std::string{
          R"({"expected_revision":7,"client_request_id":310,"updates":{"evaluator.attention_profile":)"} +
      invalid + "}}";
  parsed = {};
  CHECK_EQ(web::parse_configuration_mutation_request(registry, mutable_bytes(body), parsed),
           web::ConfigurationMutationParseStatus::invalid_value);
  CHECK(parsed.updates.entries.empty());
}

TEST_CASE("DEC-173 profile JSON requires both valid index bands exactly once") {
  core::ConfigurationRegistry registry;
  CHECK(register_complete_configuration(registry));
  constexpr std::string_view original{"\"nox_index\":[20,150,300],"};
  constexpr std::array<std::string_view, 4> replacements{
      "\"nox_index\":[20,150,500],", "\"nox_index\":[0,150,300],", "",
      "\"nox_index\":[20,150,300],\"nox_index\":[20,150,300],"};
  for (const auto replacement : replacements) {
    CAPTURE(replacement);
    std::string profile{kFactoryAttentionProfileJson};
    const auto offset = profile.find(original);
    CHECK_NE(offset, std::string::npos);
    if (offset == std::string::npos) {
      return;
    }
    profile.replace(offset, original.size(), replacement);
    std::string body =
        std::string{
            R"({"expected_revision":7,"client_request_id":309,"updates":{"evaluator.attention_profile":)"} +
        profile + "}}";
    web::ParsedConfigurationMutationRequest parsed{};
    CHECK_EQ(web::parse_configuration_mutation_request(registry, mutable_bytes(body), parsed),
             web::ConfigurationMutationParseStatus::invalid_value);
    CHECK(parsed.updates.entries.empty());
  }
}

TEST_CASE("configuration mutation parser rejects unknown separate duplicate and invalid settings") {
  core::ConfigurationRegistry registry;
  CHECK(register_complete_configuration(registry));
  const auto parse = [&registry](std::string body) {
    web::ParsedConfigurationMutationRequest parsed{};
    return web::parse_configuration_mutation_request(registry, mutable_bytes(body), parsed);
  };

  CHECK_EQ(parse(R"({"expected_revision":7,"client_request_id":302,"updates":{"missing":"dim"}})"),
           web::ConfigurationMutationParseStatus::unknown_setting);
  CHECK_EQ(
      parse(
          R"({"expected_revision":7,"client_request_id":303,"updates":{"network.station.hidden":true}})"),
      web::ConfigurationMutationParseStatus::ineligible_setting);
  CHECK_EQ(
      parse(
          R"({"expected_revision":7,"client_request_id":304,"updates":{"brightness.level":"low","brightness.level":"medium"}})"),
      web::ConfigurationMutationParseStatus::duplicate_setting);
  CHECK_EQ(
      parse(
          R"({"expected_revision":7,"client_request_id":305,"updates":{"brightness.level":"maximum"}})"),
      web::ConfigurationMutationParseStatus::invalid_value);
  CHECK_EQ(parse(R"({"expected_revision":7,"client_request_id":306,"updates":{}})"),
           web::ConfigurationMutationParseStatus::invalid_schema);
  CHECK_EQ(
      parse(
          R"({"expected_revision":7,"client_request_id":0,"updates":{"brightness.level":"low"}})"),
      web::ConfigurationMutationParseStatus::invalid_value);
}

TEST_CASE("configuration mutation mailbox reserves releases and publishes one terminal result") {
  web::ConfigurationMutationUpdates updates{};
  constexpr std::array<std::uint8_t, 1> dim{
      {static_cast<std::uint8_t>(presentation::BrightnessLevel::low)}};
  CHECK(updates.append(core::SettingId::brightness_level, core::SettingValueType::enumerated_u8,
                       dim));

  web::ConfigurationMutationMailbox mailbox;
  const web::ConfigurationMutationSubmitResult accepted = mailbox.submit(updates, 7U, 307U);
  CHECK_EQ(accepted.status, web::ConfigurationMutationSubmitStatus::accepted);
  CHECK_EQ(mailbox.submit(updates, 7U, 308U).status, web::ConfigurationMutationSubmitStatus::busy);
  CHECK_EQ(mailbox.snapshot().state, web::ConfigurationMutationSubmissionState::queued);

  web::ConfigurationMutationSubmissionRequest request{};
  CHECK_FALSE(mailbox.take(request));
  CHECK(mailbox.release_to_station(accepted.request_id));
  CHECK(mailbox.take(request));
  CHECK_EQ(request.client_request_id, 307U);
  CHECK_EQ(request.updates.value(request.updates.entries[0]).front(), dim.front());
  mailbox.publish_result(request.request_id, web::ConfigurationMutationStatus::applied, 8U);
  CHECK_EQ(mailbox.snapshot().state, web::ConfigurationMutationSubmissionState::succeeded);
  CHECK_EQ(mailbox.snapshot().resulting_revision, 8U);

  const web::ConfigurationMutationSubmitResult next = mailbox.submit(updates, 8U, 309U);
  CHECK_EQ(next.status, web::ConfigurationMutationSubmitStatus::accepted);
  CHECK_EQ(mailbox.snapshot(307U).status, web::ConfigurationMutationStatus::applied);
  CHECK_EQ(mailbox.snapshot(309U).state, web::ConfigurationMutationSubmissionState::queued);
  CHECK(mailbox.cancel_submission(next.request_id));
  CHECK_EQ(mailbox.snapshot().state, web::ConfigurationMutationSubmissionState::idle);
  CHECK_EQ(mailbox.snapshot(309U).state, web::ConfigurationMutationSubmissionState::idle);
  CHECK_EQ(mailbox.snapshot(307U).request_id, accepted.request_id);
}

TEST_CASE("competing configuration clients can read their own result within six submissions") {
  using State = web::ConfigurationMutationSubmissionState;
  using Status = web::ConfigurationMutationStatus;
  web::ConfigurationMutationUpdates updates{};
  const std::array<std::uint8_t, 1> enabled{1};
  CHECK(updates.append(core::SettingId::mqtt_enabled, core::SettingValueType::boolean, enabled));
  web::ConfigurationMutationMailbox mailbox;
  web::ConfigurationMutationSubmissionRequest request{};
  for (std::uint64_t id = 100; id < 106; ++id) {
    const auto submission = mailbox.submit(updates, 7, id);
    CHECK(mailbox.release_to_station(submission.request_id));
    CHECK(mailbox.take(request));
    mailbox.publish_result(request.request_id,
                           id == 100 ? Status::applied : Status::revision_conflict, 8);
  }
  CHECK_EQ(mailbox.snapshot(0).client_request_id, 105U);
  CHECK_EQ(mailbox.snapshot(100).state, State::succeeded);
  CHECK_EQ(mailbox.snapshot(100).resulting_revision, 8U);
  CHECK_EQ(mailbox.snapshot(101).status, Status::revision_conflict);
  CHECK_EQ(mailbox.snapshot(106).state, State::idle);
  const auto next = mailbox.submit(updates, 8, 101);
  CHECK_EQ(mailbox.snapshot(101).request_id, next.request_id);
  CHECK_EQ(mailbox.snapshot(100).state, State::idle);
}

TEST_CASE("configuration result selector accepts only one positive JSON-safe client ID") {
  std::uint64_t id = 1;
  CHECK(web::parse_configuration_operation_query({}, id));
  CHECK_EQ(id, 0U);
  CHECK(web::parse_configuration_operation_query("client_request_id=9007199254740991", id));
  CHECK_EQ(id, 9'007'199'254'740'991ULL);
  for (const auto* query :
       {"request_id=1", "client_request_id=", "client_request_id=0", "client_request_id=-1",
        "client_request_id=01", "client_request_id=1&x=2", "client_request_id=9007199254740992",
        "client_request_id=18446744073709551616"}) {
    CHECK_FALSE(web::parse_configuration_operation_query(query, id));
  }
}

TEST_CASE("configuration mutation operation JSON is bounded and secret-free") {
  const web::ConfigurationMutationSubmissionSnapshot snapshot{
      .state = web::ConfigurationMutationSubmissionState::failed,
      .status = web::ConfigurationMutationStatus::persistence_failed_rolled_back,
      .request_id = 12U,
      .client_request_id = 310U,
      .expected_revision = 7U,
      .resulting_revision = 7U,
  };
  Capture capture;
  CHECK_EQ(web::stream_configuration_mutation_operation_json(snapshot, sink(capture)),
           web::WebStatusApiStatus::ok);
  CHECK(capture.body.find("\"state\":\"failed\"") != std::string::npos);
  CHECK(capture.body.find("\"status\":\"persistence_failed_rolled_back\"") != std::string::npos);
  CHECK(capture.body.find("\"client_request_id\":310") != std::string::npos);
  CHECK(capture.body.find("password") == std::string::npos);
  CHECK_LE(capture.maximum_chunk, web::kWebJsonChunkBytes);
}

TEST_CASE("Shared brightness applies a complete draft and rejects an invalid partial edit") {
  ConfigurationHarness harness;
  std::array<core::SettingUpdate, core::kConfigurationSettingCapacity> scratch{};
  const auto submit = [&](std::string body) {
    web::ParsedConfigurationMutationRequest parsed{};
    CHECK_EQ(
        web::parse_configuration_mutation_request(harness.registry, mutable_bytes(body), parsed),
        web::ConfigurationMutationParseStatus::ok);
    web::ConfigurationMutationSubmissionRequest request{
        .updates = parsed.updates,
        .request_id = 1U,
        .expected_revision = parsed.expected_revision,
        .client_request_id = parsed.client_request_id};
    return web::execute_configuration_mutation(harness.service, request, scratch);
  };
  const auto applied = submit(R"({"expected_revision":1,"client_request_id":12,"updates":{
    "brightness.mode":"scheduled","brightness.night_start":"22:30","brightness.night_end":"06:45",
    "brightness.day_level":"medium","brightness.night_level":"low"}})");
  CHECK_EQ(applied.status, web::ConfigurationMutationStatus::applied);
  const auto invalid = submit(R"({"expected_revision":2,"client_request_id":13,"updates":{
    "brightness.mode":"automatic","brightness.day_level":"night"}})");
  CHECK_EQ(invalid.status, web::ConfigurationMutationStatus::invalid_update);
  CHECK_EQ(invalid.resulting_revision, 2U);
  presentation::BrightnessSettings settings;
  CHECK(presentation::read_brightness_configuration(*harness.service.current(), settings));
  CHECK_EQ(settings.mode, presentation::BrightnessMode::scheduled);
  CHECK_EQ(settings.night_start, 1350U);
  CHECK_EQ(settings.night_end, 405U);
  CHECK_EQ(settings.night, presentation::BrightnessLevel::low);
  CHECK_EQ(settings.day, presentation::BrightnessLevel::medium);
}

TEST_CASE("configuration mutation executor maps apply revision and validation results") {
  std::array<core::SettingUpdate, core::kConfigurationSettingCapacity> scratch{};
  ConfigurationHarness harness;

  const web::ConfigurationMutationExecutionResult applied = web::execute_configuration_mutation(
      harness.service,
      configuration_mutation_request(static_cast<std::uint8_t>(presentation::BrightnessLevel::low)),
      scratch);
  CHECK_EQ(applied.status, web::ConfigurationMutationStatus::applied);
  CHECK_EQ(applied.resulting_revision, 2U);
  CHECK_EQ(harness.applier.brightness,
           static_cast<std::uint8_t>(presentation::BrightnessLevel::low));

  const web::ConfigurationMutationExecutionResult conflict = web::execute_configuration_mutation(
      harness.service,
      configuration_mutation_request(
          static_cast<std::uint8_t>(presentation::BrightnessLevel::medium), 1U),
      scratch);
  CHECK_EQ(conflict.status, web::ConfigurationMutationStatus::revision_conflict);
  CHECK_EQ(conflict.resulting_revision, 2U);

  const web::ConfigurationMutationExecutionResult invalid = web::execute_configuration_mutation(
      harness.service, configuration_mutation_request(0xFFU, 2U), scratch);
  CHECK_EQ(invalid.status, web::ConfigurationMutationStatus::invalid_update);
  CHECK_EQ(invalid.resulting_revision, 2U);
}

TEST_CASE("configuration mutation executor reports apply and persistence rollback failures") {
  std::array<core::SettingUpdate, core::kConfigurationSettingCapacity> scratch{};
  const auto request = configuration_mutation_request(
      static_cast<std::uint8_t>(presentation::BrightnessLevel::medium));

  ConfigurationHarness apply_failure;
  apply_failure.applier.fail_on_apply_call = 2U;
  const web::ConfigurationMutationExecutionResult apply_failed =
      web::execute_configuration_mutation(apply_failure.service, request, scratch);
  CHECK_EQ(apply_failed.status, web::ConfigurationMutationStatus::apply_failed);
  CHECK_EQ(apply_failed.resulting_revision, 1U);

  ConfigurationHarness persistence_failure;
  persistence_failure.storage.fail_on_write_call = 2U;
  const web::ConfigurationMutationExecutionResult rolled_back =
      web::execute_configuration_mutation(persistence_failure.service, request, scratch);
  CHECK_EQ(rolled_back.status, web::ConfigurationMutationStatus::persistence_failed_rolled_back);
  CHECK_EQ(rolled_back.resulting_revision, 1U);
  CHECK_EQ(persistence_failure.applier.brightness,
           static_cast<std::uint8_t>(presentation::BrightnessLevel::high));

  ConfigurationHarness rollback_failure;
  rollback_failure.storage.fail_on_write_call = 2U;
  rollback_failure.applier.fail_on_apply_call = 3U;
  const web::ConfigurationMutationExecutionResult rollback_failed =
      web::execute_configuration_mutation(rollback_failure.service, request, scratch);
  CHECK_EQ(rollback_failed.status, web::ConfigurationMutationStatus::rollback_failed);
  CHECK_EQ(rollback_failed.resulting_revision, 1U);
}

TEST_CASE("owner password JSON parser decodes exact bounded strings for each transaction") {
  std::string create_body = R"({"new_password":"p\u00E4ss\\word\u0021"})";
  web::ParsedOwnerPasswordRequest create{};
  CHECK_EQ(web::parse_owner_password_request(web::OwnerPasswordTransaction::create,
                                             mutable_bytes(create_body), create),
           web::OwnerPasswordParseStatus::ok);
  CHECK(create.current_password.empty());
  CHECK_EQ(decoded_text(create.new_password), "päss\\word!");

  std::string replace_body =
      R"( { "new_password" : "next-password" , "current_password" : "old\npassword" } )";
  web::ParsedOwnerPasswordRequest replace{};
  CHECK_EQ(web::parse_owner_password_request(web::OwnerPasswordTransaction::replace,
                                             mutable_bytes(replace_body), replace),
           web::OwnerPasswordParseStatus::ok);
  CHECK_EQ(decoded_text(replace.current_password), "old\npassword");
  CHECK_EQ(decoded_text(replace.new_password), "next-password");
}

TEST_CASE("owner password JSON parser rejects ambiguous or malformed schemas") {
  const auto parse = [](const web::OwnerPasswordTransaction transaction, std::string body) {
    web::ParsedOwnerPasswordRequest parsed{};
    return web::parse_owner_password_request(transaction, mutable_bytes(body), parsed);
  };

  CHECK_EQ(parse(web::OwnerPasswordTransaction::create,
                 R"({"new_password":"12345678","new_password":"abcdefgh"})"),
           web::OwnerPasswordParseStatus::invalid_schema);
  CHECK_EQ(parse(web::OwnerPasswordTransaction::create,
                 R"({"new_password":"12345678","extra":"value"})"),
           web::OwnerPasswordParseStatus::invalid_schema);
  CHECK_EQ(parse(web::OwnerPasswordTransaction::create, R"({"new_password":12345678})"),
           web::OwnerPasswordParseStatus::invalid_schema);
  CHECK_EQ(parse(web::OwnerPasswordTransaction::create, R"({"new_password":"broken\uD800"})"),
           web::OwnerPasswordParseStatus::malformed_json);
  CHECK_EQ(parse(web::OwnerPasswordTransaction::create, R"({"new_password":"12345678"} trailing)"),
           web::OwnerPasswordParseStatus::malformed_json);
  CHECK_EQ(parse(web::OwnerPasswordTransaction::create,
                 R"({"current_password":"12345678","new_password":"abcdefgh"})"),
           web::OwnerPasswordParseStatus::invalid_schema);

  std::string oversized = "{\"new_password\":\"";
  oversized.append(auth::kMaximumOwnerPasswordBytes + 1U, 'a');
  oversized.append("\"}");
  CHECK_EQ(parse(web::OwnerPasswordTransaction::create, oversized),
           web::OwnerPasswordParseStatus::decoded_value_too_long);
}

TEST_CASE("SEC-008 HTTP authority belongs to the actual interface or configured device name") {
  constexpr std::string_view hostname = "enenra-a1b2c3";
  constexpr std::string_view address = "192.0.2.10";
  constexpr web::HttpEndpoint endpoint{.hostname = hostname, .local_ipv4 = address};
  CHECK(web::device_http_authority(address, endpoint));
  CHECK(web::device_http_authority("192.0.2.10:80", endpoint));
  CHECK(web::device_http_authority("ENENRA-A1B2C3.local.:80", endpoint));
  CHECK(web::device_http_authority(hostname, endpoint));
  CHECK_FALSE(web::device_http_authority("attacker.example", endpoint));
  CHECK_FALSE(web::device_http_authority("192.0.2.11", endpoint));
  CHECK_FALSE(web::device_http_authority("enenra-a1b2c3.local.attacker.example", endpoint));
  CHECK_FALSE(web::device_http_authority("enenra-a1b2c3.local:8080", endpoint));
  CHECK_FALSE(web::device_http_authority("enenra-a1b2c3.local:80:80", endpoint));
  CHECK_FALSE(web::device_http_authority("user@enenra-a1b2c3.local", endpoint));
  CHECK(web::same_http_authority("ENENRA-A1B2C3.local.:80", "enenra-a1b2c3.local"));
  CHECK_FALSE(web::same_http_authority("enenra-a1b2c3.local:8080", "enenra-a1b2c3.local"));
}

TEST_CASE("owner password mutation guard enforces non-simple same-origin JSON") {
  const web::WebMutationMetadata valid{
      .method_allowed = true,
      .content_type = "application/json; charset=UTF-8",
      .request_header = "1",
      .host = "enenra-abc123.local",
      .origin = "http://ENENRA-ABC123.local",
  };
  CHECK_EQ(web::validate_web_mutation(valid), web::WebMutationGuardStatus::ok);

  auto invalid = valid;
  invalid.method_allowed = false;
  CHECK_EQ(web::validate_web_mutation(invalid), web::WebMutationGuardStatus::method_not_allowed);
  invalid = valid;
  invalid.content_type = "text/plain";
  CHECK_EQ(web::validate_web_mutation(invalid),
           web::WebMutationGuardStatus::unsupported_media_type);
  invalid = valid;
  invalid.request_header = {};
  CHECK_EQ(web::validate_web_mutation(invalid),
           web::WebMutationGuardStatus::missing_request_header);
  invalid = valid;
  invalid.host = "enenra.local/path";
  CHECK_EQ(web::validate_web_mutation(invalid), web::WebMutationGuardStatus::invalid_host);
  invalid = valid;
  invalid.origin = "http://other.local";
  CHECK_EQ(web::validate_web_mutation(invalid), web::WebMutationGuardStatus::cross_origin);
  invalid = valid;
  invalid.origin = "https://enenra-1234ab.local";
  CHECK_EQ(web::validate_web_mutation(invalid), web::WebMutationGuardStatus::cross_origin);
  invalid = valid;
  invalid.host = std::nullopt;
  invalid.origin = std::nullopt;
  CHECK_EQ(web::validate_web_mutation(invalid), web::WebMutationGuardStatus::ok);
}

TEST_CASE("forwarded IPv4 authority preserves the external port but keeps local peers bound") {
  constexpr std::string_view host = "station.example:18080";
  constexpr std::uint32_t station = 0xC0A8'010AU;
  constexpr std::uint32_t mask = 0xFFFF'FF00U;
  constexpr std::uint32_t outside = 0xCB00'7107U;
  CHECK(web::forwarded_http_authority(host, station, mask, outside));
  CHECK_FALSE(web::forwarded_http_authority(host, station, 0U, outside));
  CHECK_FALSE(web::forwarded_http_authority(host, outside + 1U, mask, outside));
  for (const std::uint32_t local : {0U, 0xC0A8'0101U, 0x0A04'0005U, 0xAC10'0001U, 0x6440'0001U,
                                    0x7F00'0001U, 0xA9FE'0001U, 0xE000'0001U}) {
    CHECK_FALSE(web::forwarded_http_authority(host, station, mask, local));
  }
  CHECK_FALSE(web::forwarded_http_authority("user@station.example:18080", station, mask, outside));
  CHECK_FALSE(web::forwarded_http_authority("station.example:65536", station, mask, outside));

  web::WebMutationMetadata mutation{.method_allowed = true,
                                    .content_type = "application/json",
                                    .request_header = "1",
                                    .host = host,
                                    .origin = "http://station.example:18080"};
  CHECK_EQ(web::validate_web_mutation(mutation), web::WebMutationGuardStatus::ok);
  mutation.origin = "http://station.example";
  CHECK_EQ(web::validate_web_mutation(mutation), web::WebMutationGuardStatus::cross_origin);
}

TEST_CASE("owner password Web lifecycle maps authorization without retaining plaintext") {
  CredentialStorage storage;
  CredentialCrypto crypto;
  auth::OwnerCredentialService service{storage, crypto};
  CHECK_EQ(service.initialize().status, auth::OwnerCredentialOperationStatus::ok);

  std::string create_body = R"({"new_password":"first-password"})";
  web::ParsedOwnerPasswordRequest create{};
  CHECK_EQ(web::parse_owner_password_request(web::OwnerPasswordTransaction::create,
                                             mutable_bytes(create_body), create),
           web::OwnerPasswordParseStatus::ok);
  CHECK_EQ(web::execute_owner_password_transaction(service, web::OwnerPasswordTransaction::create,
                                                   create, 100U)
               .status,
           web::OwnerPasswordHttpStatus::ok);
  CHECK_EQ(auth::owner_credential_health(service.snapshot(100U)).authority,
           core::AuthenticationAuthorityState::configured);
  CHECK_EQ(web::execute_owner_password_transaction(service, web::OwnerPasswordTransaction::create,
                                                   create, 100U)
               .status,
           web::OwnerPasswordHttpStatus::state_conflict);

  std::string missing_current_body = R"({"new_password":"second-password"})";
  web::ParsedOwnerPasswordRequest missing_current{};
  CHECK_EQ(web::parse_owner_password_request(web::OwnerPasswordTransaction::replace,
                                             mutable_bytes(missing_current_body), missing_current),
           web::OwnerPasswordParseStatus::ok);
  const std::size_t derives_before_missing = crypto.derive_calls;
  CHECK_EQ(web::execute_owner_password_transaction(service, web::OwnerPasswordTransaction::replace,
                                                   missing_current, 200U)
               .status,
           web::OwnerPasswordHttpStatus::authentication_failed);
  CHECK_EQ(crypto.derive_calls, derives_before_missing + 1U);

  std::string wrong_body =
      R"({"current_password":"wrong-password","new_password":"second-password"})";
  web::ParsedOwnerPasswordRequest wrong{};
  CHECK_EQ(web::parse_owner_password_request(web::OwnerPasswordTransaction::replace,
                                             mutable_bytes(wrong_body), wrong),
           web::OwnerPasswordParseStatus::ok);
  CHECK_EQ(web::execute_owner_password_transaction(service, web::OwnerPasswordTransaction::replace,
                                                   wrong, 300U)
               .status,
           web::OwnerPasswordHttpStatus::authentication_failed);

  std::string replace_body =
      R"({"current_password":"first-password","new_password":"second-password"})";
  web::ParsedOwnerPasswordRequest replace{};
  CHECK_EQ(web::parse_owner_password_request(web::OwnerPasswordTransaction::replace,
                                             mutable_bytes(replace_body), replace),
           web::OwnerPasswordParseStatus::ok);
  CHECK_EQ(web::execute_owner_password_transaction(service, web::OwnerPasswordTransaction::replace,
                                                   replace, 400U)
               .status,
           web::OwnerPasswordHttpStatus::ok);

  const std::size_t scrubs_before = crypto.scrub_calls;
  service.scrub_plaintext(mutable_bytes(replace_body));
  CHECK_EQ(crypto.scrub_calls, scrubs_before + 1U);
  CHECK(std::all_of(replace_body.begin(), replace_body.end(),
                    [](const char value) { return value == '\0'; }));
}

TEST_CASE("common Web mutation authorization maps open configured and throttled authority") {
  CredentialStorage storage;
  CredentialCrypto crypto;
  auth::OwnerCredentialService service{storage, crypto};
  CHECK_EQ(service.initialize().status, auth::OwnerCredentialOperationStatus::ok);
  CHECK_EQ(web::authorize_web_mutation(service, {}, 100U).status,
           web::WebMutationAuthorizationStatus::authorized);

  CHECK_EQ(service.create(text_bytes("device-password")).status,
           auth::OwnerCredentialOperationStatus::ok);
  CHECK_EQ(web::authorize_web_mutation(service, text_bytes("device-password"), 200U).status,
           web::WebMutationAuthorizationStatus::authorized);
  CHECK_EQ(web::authorize_web_mutation(service, text_bytes("wrong-password"), 300U).status,
           web::WebMutationAuthorizationStatus::authentication_failed);
  CHECK_EQ(web::authorize_web_mutation(service, text_bytes("wrong-password"), 301U).status,
           web::WebMutationAuthorizationStatus::authentication_failed);
  CHECK_EQ(web::authorize_web_mutation(service, text_bytes("wrong-password"), 302U).status,
           web::WebMutationAuthorizationStatus::authentication_failed);
  const web::WebMutationAuthorizationResult throttled =
      web::authorize_web_mutation(service, text_bytes("wrong-password"), 302U);
  CHECK_EQ(throttled.status, web::WebMutationAuthorizationStatus::too_many_requests);
  CHECK_GE(throttled.retry_after_seconds, 1U);
}

TEST_CASE("history JSON streams a compact catalogue and one selected 24-hour series") {
  history::TrendHistoryStorage storage{};
  history::TrendHistoryService service{storage};
  CHECK_EQ(service.ingest(history_model(0U)), history::TrendHistoryStatus::ok);
  CHECK_EQ(service.ingest(history_model(history::kTrendBucketDurationMs, false)),
           history::TrendHistoryStatus::ok);
  for (std::size_t number = 2U; number < history::kTrendBucketCapacity; ++number) {
    const core::MonotonicTimeMs timestamp = number * history::kTrendBucketDurationMs;
    CHECK_EQ(service.ingest(history_model(timestamp)), history::TrendHistoryStatus::ok);
  }

  time::WallClockSnapshot wall_time{};
  wall_time.validity = time::WallClockValidity::valid;
  wall_time.source = time::WallClockSource::sntp;
  wall_time.utc_unix_seconds = 1'700'000'000;
  wall_time.captured_ms = 86'400'000U;
  wall_time.last_sync_unix_seconds = wall_time.utc_unix_seconds - 1;
  wall_time.last_sync_ms = wall_time.captured_ms - 1'000U;
  CHECK(wall_time.time_zone.assign("Europe/Moscow"));
  Capture catalogue;
  CHECK_EQ(web::stream_history_json(reader(service), &wall_time, sink(catalogue), {}),
           web::WebStatusApiStatus::ok);
  CHECK(catalogue.body.find("\"bucket_duration_ms\":300000") != std::string::npos);
  CHECK(catalogue.body.find("\"bucket_count\":288") != std::string::npos);
  CHECK(catalogue.body.find("\"wall_time\":{\"captured_ms\":86399000,") != std::string::npos);
  CHECK(catalogue.body.find("\"utc_unix_seconds\":1699999999") != std::string::npos);
  CHECK(catalogue.body.find("\"time_zone\":\"Europe/Moscow\",\"source\":\"sntp\"") !=
        std::string::npos);
  CHECK(catalogue.body.find("\"series\":null") != std::string::npos);
  CHECK(catalogue.body.find("\"id\":\"carbon_dioxide\",\"unit\":\"ppm\",\"has_samples\":false") !=
        std::string::npos);
  CHECK(catalogue.body.find("\"id\":\"temperature\",\"unit\":\"degC\",\"has_samples\":true") !=
        std::string::npos);
  CHECK(catalogue.body.find("\"id\":\"formaldehyde\",\"unit\":\"ppb\","
                            "\"has_samples\":false") != std::string::npos);
  CHECK_LE(catalogue.maximum_chunk, web::kWebJsonChunkBytes);

  Capture capture;
  const web::HistoryRequest temperature_request{.metric_index = 4U};
  core::ConfigurationRegistry registry{};
  CHECK(register_complete_configuration(registry));
  const auto configuration = configured_snapshot(registry);
  const auto bands = web::history_profile_bands(configuration, temperature_request);
  CHECK_EQ(web::stream_history_json(reader(service), &wall_time, sink(capture), temperature_request,
                                    bands),
           web::WebStatusApiStatus::ok);
  CHECK(capture.body.find("\"series\":{\"metric\":{\"id\":\"temperature\","
                          "\"unit\":\"degC\"},\"bands\":{\"configuration_revision\":7,"
                          "\"lower\":[12,16,18],\"upper\":[24,27,30]},\"buckets\":[") !=
        std::string::npos);
  CHECK(capture.body.find("\"value\":null") != std::string::npos);
  CHECK(capture.body.find("\"mean\":20,\"min\":20,\"max\":20,\"count\":1") != std::string::npos);
  CHECK(capture.chunk_count > catalogue.chunk_count);
  CHECK_LE(capture.maximum_chunk, web::kWebJsonChunkBytes);

  Capture recent;
  CHECK_EQ(web::stream_history_json(reader(service), &wall_time, sink(recent),
                                    {.metric_index = 4U, .maximum_bucket_count = 36U}),
           web::WebStatusApiStatus::ok);
  CHECK(recent.body.find("\"oldest_start_ms\":75600000") != std::string::npos);
  CHECK(recent.body.find("\"bucket_count\":36") != std::string::npos);
  CHECK(recent.body.find("\"bands\":null") != std::string::npos);
  CHECK(recent.chunk_count < capture.chunk_count);
  CHECK_LE(recent.maximum_chunk, web::kWebJsonChunkBytes);

  // TEST-028. Correcting civil time changes the anchor but not the monotonic series.
  wall_time.source = time::WallClockSource::manual;
  wall_time.utc_unix_seconds -= 3'600;
  wall_time.last_sync_unix_seconds = wall_time.utc_unix_seconds;
  wall_time.last_sync_ms = wall_time.captured_ms;
  Capture corrected;
  CHECK_EQ(web::stream_history_json(reader(service), &wall_time, sink(corrected),
                                    temperature_request, bands),
           web::WebStatusApiStatus::ok);
  CHECK(corrected.body.find("\"utc_unix_seconds\":1699996400") != std::string::npos);
  CHECK(corrected.body.find("\"source\":\"manual\"") != std::string::npos);
  const auto series = [](const std::string& body) {
    const auto offset = body.find("\"series\":{");
    return offset == std::string::npos ? std::string_view{} : std::string_view{body}.substr(offset);
  };
  CHECK_FALSE(series(capture.body).empty());
  CHECK_EQ(series(corrected.body), series(capture.body));
}

TEST_CASE("history profile bands preserve current thresholds and factor participation") {
  core::ConfigurationSnapshot configuration{};
  configuration.generation = 19U;
  auto profile = core::kFactoryAttentionProfile;
  profile.carbon_dioxide.good_upper = 750.0F;
  profile.factor_actions[core::attention_factor_index(core::FactorId::temperature_high)] =
      core::ActionId::none;
  profile.factor_actions[core::attention_factor_index(core::FactorId::pm2_5)] =
      core::ActionId::none;
  std::array<std::uint8_t, core::kEncodedAttentionProfileSize> encoded{};
  CHECK_EQ(core::encode_attention_profile(profile, encoded), core::AttentionProfileStatus::ok);
  CHECK(configuration.append(core::SettingId::evaluator_attention_profile,
                             core::SettingValueType::structured, encoded));

  const auto co2 = web::history_profile_bands(configuration, {.metric_index = 0U});
  CHECK_EQ(co2.configuration_revision, 19U);
  CHECK((co2.upper == std::array{750.0F, 1'000.0F, 1'500.0F}));
  CHECK_FALSE(co2.lower.has_value());
  const auto temperature = web::history_profile_bands(configuration, {.metric_index = 4U});
  CHECK(temperature.lower.has_value());
  CHECK_FALSE(temperature.upper.has_value());
  CHECK_EQ(web::history_profile_bands(configuration, {.metric_index = 1U}).configuration_revision,
           0U);
  CHECK_EQ(web::history_profile_bands(configuration, {.metric_index = 6U}).configuration_revision,
           0U);
}

TEST_CASE("history serializer propagates snapshot expiry and bounded sink failure") {
  struct ExpiringReader {
    history::TrendHistoryStorage storage{};
    history::TrendHistoryService service{storage};
    std::size_t reads{};
  } expiring;
  CHECK_EQ(expiring.service.ingest(history_model(0U)), history::TrendHistoryStatus::ok);
  CHECK_EQ(expiring.service.ingest(history_model(8U * history::kTrendBucketDurationMs)),
           history::TrendHistoryStatus::ok);

  const auto expiring_snapshot = [](void* const context,
                                    history::TrendHistorySnapshot& output) noexcept {
    output = static_cast<ExpiringReader*>(context)->service.snapshot();
    return true;
  };
  const auto expiring_read = [](void* const context,
                                const history::TrendHistorySnapshot& snapshot_value,
                                const std::size_t offset, const std::size_t metric_index,
                                const std::span<history::TrendMetricAggregate> output,
                                history::TrendMetricOccupancy* const occupancy) noexcept {
    auto& state = *static_cast<ExpiringReader*>(context);
    ++state.reads;
    if (state.reads == 2U) {
      state.service.reset();
    }
    return state.service.read_metric_batch(snapshot_value, offset, output, metric_index, occupancy);
  };
  const web::TrendHistoryReader reader{
      .context = &expiring, .snapshot = expiring_snapshot, .read_metric_batch = expiring_read};
  Capture catalogue;
  CHECK_EQ(web::stream_history_json(reader, nullptr, sink(catalogue), {}),
           web::WebStatusApiStatus::ok);
  CHECK_EQ(expiring.reads, 0U);
  Capture capture;
  CHECK_EQ(web::stream_history_json(reader, nullptr, sink(capture), {.metric_index = 4U}),
           web::WebStatusApiStatus::history_snapshot_expired);
  CHECK_EQ(expiring.reads, 2U);

  Capture rejecting;
  rejecting.accepted_chunks = 0U;
  CHECK_EQ(web::stream_station_json(nullptr, 0U, sink(rejecting)),
           web::WebStatusApiStatus::write_failed);
}

TEST_CASE("inventory control parser accepts strict correlated request and borrowed password") {
  std::string body = R"({"owner_password":"owner\u002Dpassword","expected_generation":42,)"
                     R"("client_request_id":101})";
  web::ParsedInventoryControlRequest parsed{};
  CHECK_EQ(web::parse_inventory_control_request(mutable_bytes(body), parsed),
           web::InventoryControlParseStatus::ok);
  CHECK_EQ(parsed.expected_generation, 42U);
  CHECK_EQ(parsed.client_request_id, 101U);
  CHECK_EQ(decoded_text(parsed.owner_password), "owner-password");
}

TEST_CASE("inventory control parser rejects malformed duplicate and unsafe numeric requests") {
  const auto parse = [](std::string text) {
    web::ParsedInventoryControlRequest parsed{};
    return web::parse_inventory_control_request(mutable_bytes(text), parsed);
  };
  CHECK_EQ(parse(R"({"expected_generation":1,"client_request_id":2,"proposal_id":0})"),
           web::InventoryControlParseStatus::invalid_value);
  CHECK_EQ(parse(R"({"expected_generation":1,"client_request_id":2,"proposal_id":41})"),
           web::InventoryControlParseStatus::ok);
  CHECK_EQ(parse(R"({"expected_generation":1,"client_request_id":2})"),
           web::InventoryControlParseStatus::ok);
  CHECK_EQ(parse(R"({"expected_generation":1,"expected_generation":2,"client_request_id":3})"),
           web::InventoryControlParseStatus::invalid_schema);
  CHECK_EQ(parse(R"({"expected_generation":1,"client_request_id":0})"),
           web::InventoryControlParseStatus::invalid_value);
  CHECK_EQ(parse(R"({"expected_generation":1,"client_request_id":2,"future":true})"),
           web::InventoryControlParseStatus::invalid_schema);
  CHECK_EQ(parse(R"({"expected_generation":1})"), web::InventoryControlParseStatus::invalid_schema);
}

TEST_CASE("inventory control mailbox reserves releases correlates and serializes commands") {
  web::InventoryControlMailbox mailbox;
  const web::InventoryControlSubmitResult accepted =
      mailbox.submit(web::InventoryControlCommand::rescan, 7U, 201U);
  CHECK_EQ(accepted.status, web::InventoryControlSubmitStatus::accepted);
  CHECK_EQ(mailbox.submit(web::InventoryControlCommand::accept, 7U, 202U).status,
           web::InventoryControlSubmitStatus::busy);
  CHECK_FALSE(mailbox.release_to_station(accepted.request_id + 1U));
  CHECK(mailbox.release_to_station(accepted.request_id));
  web::InventoryControlSubmissionRequest request{};
  CHECK(mailbox.take(request));
  CHECK_FALSE(mailbox.take(request));
  CHECK_EQ(request.command, web::InventoryControlCommand::rescan);
  CHECK_EQ(request.expected_generation, 7U);
  CHECK_EQ(request.client_request_id, 201U);
  mailbox.publish_result(request.request_id, web::InventoryControlExecutionStatus::accepted);
  CHECK_EQ(mailbox.snapshot().state, web::InventoryControlSubmissionState::accepted);
  CHECK_EQ(mailbox.snapshot().status, web::InventoryControlExecutionStatus::accepted);

  const web::InventoryControlSubmitResult next =
      mailbox.submit(web::InventoryControlCommand::reject, 7U, 203U);
  CHECK_EQ(next.status, web::InventoryControlSubmitStatus::accepted);
  CHECK(mailbox.cancel_submission(next.request_id));
  CHECK_EQ(mailbox.snapshot().state, web::InventoryControlSubmissionState::idle);
  CHECK_NE(next.request_id, accepted.request_id);
}

TEST_CASE("inventory control execution rejects stale authority and invalid command order") {
  constexpr std::array accepted_identities{inventory_identity(
      "test", "Accepted", core::ManufacturerSerial::from_numeric(1U), 0x40U, 1U)};
  core::AcceptedInventory authoritative = diagnostic_inventory(accepted_identities);
  authoritative.generation = 7U;
  core::SystemControl control;

  const web::InventoryControlSubmissionRequest rescan{
      .command = web::InventoryControlCommand::rescan,
      .request_id = 1U,
      .expected_generation = 7U,
      .client_request_id = 101U,
  };
  CHECK_EQ(web::execute_inventory_control_request(control, nullptr, rescan),
           web::InventoryControlExecutionStatus::no_authoritative_inventory);

  web::InventoryControlSubmissionRequest stale = rescan;
  stale.expected_generation = 6U;
  CHECK_EQ(web::execute_inventory_control_request(control, &authoritative, stale),
           web::InventoryControlExecutionStatus::generation_conflict);
  CHECK_EQ(control.snapshot().state, core::SystemControlState::idle);

  CHECK_EQ(web::execute_inventory_control_request(control, &authoritative, rescan),
           web::InventoryControlExecutionStatus::accepted);
  CHECK_EQ(control.snapshot().state, core::SystemControlState::rescan_requested);
  CHECK_EQ(web::execute_inventory_control_request(control, &authoritative, rescan),
           web::InventoryControlExecutionStatus::invalid_state);
}

TEST_CASE("inventory proposal decision requires its authoritative base generation") {
  constexpr std::array accepted_identities{inventory_identity(
      "test", "Accepted", core::ManufacturerSerial::from_numeric(1U), 0x40U, 1U)};
  constexpr std::array proposal_identities{inventory_identity(
      "test", "Replacement", core::ManufacturerSerial::from_numeric(2U), 0x40U, 2U)};
  core::AcceptedInventory authoritative = diagnostic_inventory(accepted_identities);
  authoritative.generation = 9U;
  const core::AcceptedInventory proposal = diagnostic_inventory(proposal_identities);

  const auto prepare_proposal = [&]() {
    core::SystemControl control;
    CHECK_EQ(control.request_rescan(), core::SystemControlStatus::ok);
    CHECK_EQ(control.begin_rescan(), core::SystemControlStatus::ok);
    CHECK_EQ(
        control.complete_rescan(proposal, &authoritative, {.completed_ms = 10, .proposal_id = 41}),
        core::SystemControlStatus::ok);
    return control;
  };

  web::InventoryControlSubmissionRequest accept{
      .command = web::InventoryControlCommand::accept,
      .request_id = 2U,
      .expected_generation = 8U,
      .client_request_id = 102U,
  };
  core::SystemControl accept_control = prepare_proposal();
  CHECK_EQ(web::execute_inventory_control_request(accept_control, &authoritative, accept),
           web::InventoryControlExecutionStatus::generation_conflict);
  CHECK_EQ(accept_control.snapshot().state, core::SystemControlState::awaiting_rescan_decision);
  accept.expected_generation = authoritative.generation;
  accept.proposal_id = 40;
  CHECK_EQ(web::execute_inventory_control_request(accept_control, &authoritative, accept),
           web::InventoryControlExecutionStatus::invalid_state);
  accept.proposal_id = 41;
  CHECK_EQ(web::execute_inventory_control_request(accept_control, &authoritative, accept),
           web::InventoryControlExecutionStatus::accepted);
  CHECK_EQ(accept_control.snapshot().state, core::SystemControlState::accept_requested);

  core::SystemControl reject_control = prepare_proposal();
  web::InventoryControlSubmissionRequest reject = accept;
  reject.command = web::InventoryControlCommand::reject;
  CHECK_EQ(web::execute_inventory_control_request(reject_control, &authoritative, reject),
           web::InventoryControlExecutionStatus::accepted);
  CHECK_EQ(reject_control.snapshot().state, core::SystemControlState::idle);
  CHECK_FALSE(reject_control.snapshot().has_proposal);
}

TEST_CASE("inventory control operation JSON is bounded correlated and secret-free") {
  const web::InventoryControlSubmissionSnapshot snapshot{
      .command = web::InventoryControlCommand::accept,
      .state = web::InventoryControlSubmissionState::rejected,
      .status = web::InventoryControlExecutionStatus::generation_conflict,
      .request_id = 9U,
      .client_request_id = 301U,
      .expected_generation = 7U,
  };
  Capture capture;
  CHECK_EQ(web::stream_inventory_control_operation_json(snapshot, sink(capture)),
           web::WebStatusApiStatus::ok);
  CHECK(capture.body.find("\"command\":\"accept\"") != std::string::npos);
  CHECK(capture.body.find("\"status\":\"generation_conflict\"") != std::string::npos);
  CHECK(capture.body.find("\"client_request_id\":301") != std::string::npos);
  CHECK(capture.body.find("password") == std::string::npos);
  CHECK_LE(capture.maximum_chunk, web::kWebJsonChunkBytes);
}

TEST_CASE("maintenance parser accepts a concrete typed request and rejects ambiguous input") {
  std::string body = R"({"instance":"0xA123B456C789DEF0","operation":"fan_cleaning",)"
                     R"("client_request_id":401,"owner_password":"owner\u002Dpassword"})";
  web::ParsedMaintenanceRequest parsed{};
  CHECK_EQ(web::parse_maintenance_request(mutable_bytes(body), parsed),
           web::MaintenanceParseStatus::ok);
  CHECK_EQ(parsed.instance_id, 0xA123B456C789DEF0ULL);
  CHECK_EQ(parsed.operation, core::MaintenanceOperation::fan_cleaning);
  CHECK_EQ(parsed.client_request_id, 401U);
  CHECK_EQ(decoded_text(parsed.owner_password), "owner-password");

  const auto parse = [](std::string text) {
    web::ParsedMaintenanceRequest output{};
    return web::parse_maintenance_request(mutable_bytes(text), output);
  };
  CHECK_EQ(parse(R"({"instance":"0x0000000000000000","operation":"fan_cleaning",)"
                 R"("client_request_id":1})"),
           web::MaintenanceParseStatus::invalid_value);
  CHECK_EQ(parse(R"({"instance":"0xA123B456C789DEF0","operation":"reset",)"
                 R"("client_request_id":1})"),
           web::MaintenanceParseStatus::invalid_value);
  CHECK_EQ(parse(R"({"instance":"0xA123B456C789DEF0","operation":"fan_cleaning",)"
                 R"("operation":"fan_cleaning","client_request_id":1})"),
           web::MaintenanceParseStatus::invalid_schema);
}

TEST_CASE("maintenance mailbox serializes admission progress and terminal replacement") {
  web::MaintenanceMailbox mailbox;
  const web::MaintenanceSubmitResult first =
      mailbox.submit(0xA123B456C789DEF0ULL, core::MaintenanceOperation::fan_cleaning, 501U);
  CHECK_EQ(first.status, web::MaintenanceSubmitStatus::accepted);
  CHECK_EQ(mailbox.submit(2U, core::MaintenanceOperation::fan_cleaning, 502U).status,
           web::MaintenanceSubmitStatus::busy);
  CHECK(mailbox.release_to_station(first.request_id));
  web::MaintenanceSubmissionRequest request{};
  CHECK(mailbox.take(request));
  CHECK_EQ(request.instance_id, 0xA123B456C789DEF0ULL);
  CHECK_EQ(request.operation, core::MaintenanceOperation::fan_cleaning);
  mailbox.publish_admission(request.request_id, core::OperationStatus::pending, 1'000U);
  CHECK_EQ(mailbox.snapshot().state, web::MaintenanceSubmissionState::accepted);

  mailbox.publish_progress(
      request.request_id, {.operation = core::MaintenanceOperation::fan_cleaning,
                           .state = core::MaintenanceState::running,
                           .last_result = core::operation_error(
                               core::OperationStatus::pending, core::OperationContext::maintenance),
                           .requested_ms = 1'000U,
                           .started_ms = 1'010U,
                           .deadline_ms = 16'010U});
  CHECK_EQ(mailbox.snapshot().state, web::MaintenanceSubmissionState::running);
  CHECK_EQ(mailbox.submit(2U, core::MaintenanceOperation::fan_cleaning, 502U).status,
           web::MaintenanceSubmitStatus::busy);
  mailbox.publish_progress(request.request_id,
                           {.operation = core::MaintenanceOperation::fan_cleaning,
                            .state = core::MaintenanceState::succeeded,
                            .last_result = core::operation_error(
                                core::OperationStatus::ok, core::OperationContext::maintenance),
                            .requested_ms = 1'000U,
                            .started_ms = 1'010U,
                            .completed_ms = 11'100U,
                            .deadline_ms = 16'010U,
                            .available = true});
  CHECK_EQ(mailbox.snapshot().state, web::MaintenanceSubmissionState::succeeded);
  CHECK_EQ(mailbox.submit(2U, core::MaintenanceOperation::fan_cleaning, 502U).status,
           web::MaintenanceSubmitStatus::accepted);
}

TEST_CASE("MAINT-012 expert payload is explicit bounded and survives the authorized mailbox") {
  const auto parse = [](const std::string& fields, web::ParsedMaintenanceRequest& output) {
    std::string body = R"({"instance":"0x0000000000000123","client_request_id":17,)" + fields + "}";
    return web::parse_maintenance_request(mutable_bytes(body), output);
  };
  web::ParsedMaintenanceRequest parsed{};
  CHECK_EQ(parse(R"("operation":"forced_recalibration","value":480,"confirmed":true)", parsed),
           web::MaintenanceParseStatus::ok);
  CHECK_EQ(parsed.parameters.value, 480);
  CHECK(parsed.parameters.confirmed);
  web::MaintenanceMailbox mailbox;
  const auto accepted = mailbox.submit(parsed.instance_id, parsed.operation,
                                       parsed.client_request_id, parsed.parameters);
  CHECK_EQ(accepted.status, web::MaintenanceSubmitStatus::accepted);
  web::MaintenanceSubmissionRequest request{};
  CHECK_FALSE(mailbox.take(request));
  CHECK(mailbox.release_to_station(accepted.request_id));
  CHECK(mailbox.take(request));
  CHECK_EQ(request.parameters.value, 480);
  CHECK(request.parameters.confirmed);
  for (const std::string fields :
       {R"("operation":"forced_recalibration","value":480)",
        R"("operation":"forced_recalibration","confirmed":true)",
        R"("operation":"forced_recalibration","value":480,"confirmed":false)",
        R"("operation":"forced_recalibration","value":65536,"confirmed":true)",
        R"("operation":"forced_recalibration","value":480.5,"confirmed":true)",
        R"("operation":"forced_recalibration","value":-1,"confirmed":true)",
        R"("operation":"forced_recalibration","value":480,"value":500,"confirmed":true)",
        R"("operation":"set_automatic_self_calibration","value":2,"confirmed":true)",
        R"("operation":"factory_reset","value":1,"confirmed":true)",
        R"("operation":"fan_cleaning","value":480,"confirmed":true)"}) {
    CAPTURE(fields);
    CHECK_NE(parse(fields, parsed), web::MaintenanceParseStatus::ok);
  }
}

TEST_CASE("maintenance diagnostics JSON is bounded correlated and secret-free") {
  core::MaintenanceDiagnosticsSnapshot diagnostics{.captured_ms = 1'200U};
  core::MaintenanceDeviceCapability capability{
      .instance_id = 0xA123B456C789DEF0ULL,
  };
  CHECK(capability.operations.push_back(core::MaintenanceOperation::fan_cleaning));
  CHECK(diagnostics.devices.push_back(capability));

  core::StationSnapshot station{};
  core::StationDeviceSnapshot device{
      .identity = {.driver_type = "sps30",
                   .manufacturer = "Sensirion",
                   .model = "SPS30",
                   .bus_id = 0U,
                   .address = 0x69U,
                   .instance_id = 0xA123B456C789DEF0ULL},
      .health = {.maintenance = {
                     .operation = core::MaintenanceOperation::fan_cleaning,
                     .state = core::MaintenanceState::running,
                     .last_result = core::operation_error(core::OperationStatus::pending,
                                                          core::OperationContext::maintenance),
                     .requested_ms = 1'000U,
                     .started_ms = 1'010U,
                     .deadline_ms = 16'010U,
                 }}};
  CHECK(station.devices.push_back(device));
  const web::MaintenanceSubmissionSnapshot submission{
      .state = web::MaintenanceSubmissionState::running,
      .result = core::operation_error(core::OperationStatus::pending,
                                      core::OperationContext::maintenance),
      .request_id = 7U,
      .client_request_id = 601U,
      .instance_id = 0xA123B456C789DEF0ULL,
      .operation = core::MaintenanceOperation::fan_cleaning,
      .requested_ms = 1'000U,
      .started_ms = 1'010U,
      .deadline_ms = 16'010U};
  Capture capture;
  CHECK_EQ(
      web::stream_maintenance_diagnostics_json(&diagnostics, &station, submission, sink(capture)),
      web::WebStatusApiStatus::ok);
  CHECK(capture.body.find("\"operations\":[\"fan_cleaning\"]") != std::string::npos);
  CHECK(capture.body.find("\"state\":\"running\"") != std::string::npos);
  CHECK(capture.body.find("\"client_request_id\":601") != std::string::npos);
  CHECK(capture.body.find("password") == std::string::npos);
  CHECK_LE(capture.maximum_chunk, web::kWebJsonChunkBytes);
}

TEST_CASE("network mutation parser decodes separate credential and profile requests") {
  std::string credentials_body =
      R"({"hidden":false,"passphrase":"network-password","ssid":"Home\u0020Lab",)"
      R"("owner_password":"owner\u002Dpassword","expected_revision":42,"client_request_id":101})";
  web::ParsedNetworkConfigurationRequest credentials{};
  CHECK_EQ(
      web::parse_network_configuration_request(network::NetworkConfigurationChange::credentials,
                                               mutable_bytes(credentials_body), credentials),
      web::NetworkConfigurationParseStatus::ok);
  CHECK_EQ(credentials.expected_revision, 42U);
  CHECK_EQ(credentials.client_request_id, 101U);
  CHECK_EQ(credentials.candidate.credentials.ssid.view(), "Home Lab");
  CHECK_EQ(credentials.candidate.credentials.passphrase.view(), "network-password");
  CHECK_EQ(decoded_text(credentials.owner_password), "owner-password");

  std::string profile_body =
      R"({"sntp_servers":["time.example.test"],"dns_servers":[],"gateway":null,)"
      R"("prefix_length":0,"address":"0.0.0.0","assignment":"dhcp",)"
      R"("owner_password":"owner\u002Dpassword","expected_revision":43,"client_request_id":102})";
  web::ParsedNetworkConfigurationRequest profile{};
  CHECK_EQ(web::parse_network_configuration_request(network::NetworkConfigurationChange::profile,
                                                    mutable_bytes(profile_body), profile),
           web::NetworkConfigurationParseStatus::ok);
  CHECK_EQ(profile.expected_revision, 43U);
  CHECK_EQ(profile.client_request_id, 102U);
  CHECK(profile.candidate.credentials.passphrase.empty());
  CHECK_EQ(decoded_text(profile.owner_password), "owner-password");
  CHECK_EQ(profile.candidate.profile.assignment, network::IpAssignmentMode::dhcp);
  CHECK_EQ(profile.candidate.profile.explicit_sntp_servers.size(), 1U);
  if (!profile.candidate.profile.explicit_sntp_servers.empty()) {
    CHECK_EQ(profile.candidate.profile.explicit_sntp_servers[0].view(), "time.example.test");
  }
}

TEST_CASE("network mutation parser rejects schema and domain violations") {
  const auto parse = [](const network::NetworkConfigurationChange change, std::string text) {
    web::ParsedNetworkConfigurationRequest parsed{};
    return web::parse_network_configuration_request(change, mutable_bytes(text), parsed);
  };
  const std::string valid_profile =
      R"({"expected_revision":1,"client_request_id":103,"assignment":"static","address":"192.168.1.20",)"
      R"("prefix_length":24,"gateway":"192.168.1.1","dns_servers":["1.1.1.1"],)"
      R"("sntp_servers":[]})";
  CHECK_EQ(parse(network::NetworkConfigurationChange::profile, valid_profile),
           web::NetworkConfigurationParseStatus::ok);

  std::string duplicate = valid_profile;
  duplicate.insert(1U, R"("assignment":"dhcp",)");
  CHECK_EQ(parse(network::NetworkConfigurationChange::profile, duplicate),
           web::NetworkConfigurationParseStatus::invalid_schema);

  std::string unknown = valid_profile;
  unknown.insert(1U, R"("future":true,)");
  CHECK_EQ(parse(network::NetworkConfigurationChange::profile, unknown),
           web::NetworkConfigurationParseStatus::invalid_schema);

  std::string zero_client_request = valid_profile;
  const std::size_t client_request = zero_client_request.find("103");
  CHECK_NE(client_request, std::string::npos);
  if (client_request != std::string::npos) {
    zero_client_request.replace(client_request, 3U, "0");
  }
  CHECK_EQ(parse(network::NetworkConfigurationChange::profile, zero_client_request),
           web::NetworkConfigurationParseStatus::invalid_value);

  std::string invalid_address = valid_profile;
  const std::size_t address = invalid_address.find("192.168.1.20");
  CHECK_NE(address, std::string::npos);
  if (address != std::string::npos) {
    invalid_address.replace(address, std::string_view{"192.168.1.20"}.size(), "999.1.1.1");
  }
  CHECK_EQ(parse(network::NetworkConfigurationChange::profile, invalid_address),
           web::NetworkConfigurationParseStatus::invalid_value);

  const std::string credentials_with_profile =
      R"({"expected_revision":1,"client_request_id":104,"ssid":"Home","passphrase":"network-password",)"
      R"("hidden":false,"assignment":"dhcp"})";
  CHECK_EQ(parse(network::NetworkConfigurationChange::credentials, credentials_with_profile),
           web::NetworkConfigurationParseStatus::invalid_schema);
}

TEST_CASE("network mutation composition preserves the half absent from each request") {
  core::ConfigurationRegistry registry;
  CHECK(register_complete_configuration(registry));
  const core::ConfigurationSnapshot active = configured_snapshot(registry);

  std::string credentials_body =
      R"({"expected_revision":7,"client_request_id":105,"ssid":"Replacement","passphrase":"replacement-secret",)"
      R"("hidden":false})";
  web::ParsedNetworkConfigurationRequest credentials{};
  CHECK_EQ(
      web::parse_network_configuration_request(network::NetworkConfigurationChange::credentials,
                                               mutable_bytes(credentials_body), credentials),
      web::NetworkConfigurationParseStatus::ok);
  network::StationNetworkConfiguration candidate{};
  CHECK_EQ(web::compose_network_configuration_candidate(
               network::NetworkConfigurationChange::credentials, credentials, active, candidate),
           network::NetworkConfigurationStatus::ok);
  CHECK_EQ(candidate.credentials.ssid.view(), "Replacement");
  CHECK_EQ(candidate.profile.assignment, network::IpAssignmentMode::static_ipv4);
  CHECK_EQ(candidate.profile.explicit_sntp_servers.size(), 1U);

  std::string profile_body =
      R"({"expected_revision":7,"client_request_id":106,"assignment":"dhcp","address":"0.0.0.0",)"
      R"("prefix_length":0,"gateway":null,"dns_servers":[],"sntp_servers":[]})";
  web::ParsedNetworkConfigurationRequest profile{};
  CHECK_EQ(web::parse_network_configuration_request(network::NetworkConfigurationChange::profile,
                                                    mutable_bytes(profile_body), profile),
           web::NetworkConfigurationParseStatus::ok);
  CHECK_EQ(web::compose_network_configuration_candidate(
               network::NetworkConfigurationChange::profile, profile, active, candidate),
           network::NetworkConfigurationStatus::ok);
  CHECK_EQ(candidate.credentials.ssid.view(), "Home \"Lab\"");
  CHECK_EQ(candidate.credentials.passphrase.view(), "not-returned");
  CHECK_EQ(candidate.profile.assignment, network::IpAssignmentMode::dhcp);
}

TEST_CASE("network mutation mailbox serializes one request and terminal observation") {
  web::NetworkConfigurationMailbox mailbox;
  network::StationNetworkConfiguration candidate{};
  CHECK(candidate.credentials.ssid.assign("Home"));
  CHECK(candidate.credentials.passphrase.assign("network-password"));

  const web::NetworkConfigurationSubmitResult accepted =
      mailbox.submit(candidate, network::NetworkConfigurationChange::credentials, 7U, 201U);
  CHECK_EQ(accepted.status, web::NetworkConfigurationSubmitStatus::accepted);
  CHECK_EQ(mailbox.submit(candidate, network::NetworkConfigurationChange::profile, 7U, 202U).status,
           web::NetworkConfigurationSubmitStatus::busy);
  CHECK_EQ(mailbox.snapshot().state, web::NetworkConfigurationSubmissionState::queued);
  CHECK_EQ(mailbox.snapshot().operation.expected_generation, 7U);

  web::NetworkConfigurationSubmissionRequest request{};
  CHECK_FALSE(mailbox.take(request));
  CHECK_FALSE(mailbox.release_to_station(accepted.request_id + 1U));
  CHECK(mailbox.release_to_station(accepted.request_id));
  CHECK(mailbox.take(request));
  CHECK_FALSE(mailbox.take(request));
  CHECK_EQ(request.request_id, accepted.request_id);
  CHECK_EQ(request.expected_revision, 7U);
  CHECK_EQ(request.client_request_id, 201U);
  CHECK_EQ(request.change, network::NetworkConfigurationChange::credentials);
  CHECK_EQ(request.candidate.credentials.passphrase.view(), "network-password");

  mailbox.publish_start(
      request.request_id,
      {.status = network::NetworkConfigurationStartStatus::started, .operation_id = 3U});
  CHECK_EQ(mailbox.snapshot().state, web::NetworkConfigurationSubmissionState::trial);
  mailbox.publish_operation({.state = network::NetworkConfigurationOperationState::succeeded,
                             .status = network::NetworkConfigurationOperationStatus::succeeded,
                             .operation_id = 3U,
                             .expected_generation = 7U,
                             .resulting_generation = 8U});
  CHECK_EQ(mailbox.snapshot().state, web::NetworkConfigurationSubmissionState::succeeded);
  CHECK_EQ(mailbox.snapshot().operation.resulting_generation, 8U);
  CHECK_EQ(mailbox.submit(candidate, network::NetworkConfigurationChange::profile, 8U, 203U).status,
           web::NetworkConfigurationSubmitStatus::accepted);

  web::NetworkConfigurationSubmissionRequest rejected_request{};
  CHECK(mailbox.release_to_station(mailbox.snapshot().request_id));
  CHECK(mailbox.take(rejected_request));
  mailbox.publish_start(rejected_request.request_id,
                        {.status = network::NetworkConfigurationStartStatus::runtime_rejected,
                         .runtime_status = network::NetworkRuntimeStatus::platform_error,
                         .platform_failure = network::NetworkPlatformFailure::platform_error,
                         .detail = 0xCAFEU});
  CHECK_EQ(mailbox.snapshot().state, web::NetworkConfigurationSubmissionState::rejected);
  CHECK_EQ(mailbox.snapshot().operation.runtime_status,
           network::NetworkRuntimeStatus::platform_error);
  CHECK_EQ(mailbox.snapshot().operation.platform_failure,
           network::NetworkPlatformFailure::platform_error);
  CHECK_EQ(mailbox.snapshot().operation.detail, 0xCAFEU);
}

TEST_CASE("network mutation mailbox cancels a response that was not delivered") {
  web::NetworkConfigurationMailbox mailbox;
  network::StationNetworkConfiguration candidate{};
  CHECK(candidate.credentials.ssid.assign("Home"));
  CHECK(candidate.credentials.passphrase.assign("network-password"));

  const web::NetworkConfigurationSubmitResult abandoned =
      mailbox.submit(candidate, network::NetworkConfigurationChange::credentials, 7U, 204U);
  CHECK_EQ(abandoned.status, web::NetworkConfigurationSubmitStatus::accepted);
  CHECK_FALSE(mailbox.cancel_submission(abandoned.request_id + 1U));
  CHECK(mailbox.cancel_submission(abandoned.request_id));
  CHECK_EQ(mailbox.snapshot().state, web::NetworkConfigurationSubmissionState::idle);
  CHECK_EQ(mailbox.snapshot().request_id, 0U);

  web::NetworkConfigurationSubmissionRequest request{};
  CHECK_FALSE(mailbox.take(request));
  const web::NetworkConfigurationSubmitResult accepted =
      mailbox.submit(candidate, network::NetworkConfigurationChange::credentials, 7U, 205U);
  CHECK_EQ(accepted.status, web::NetworkConfigurationSubmitStatus::accepted);
  CHECK_NE(accepted.request_id, abandoned.request_id);
  CHECK(mailbox.release_to_station(accepted.request_id));
  CHECK(mailbox.take(request));
  CHECK_EQ(request.request_id, accepted.request_id);
}

TEST_CASE("network operation JSON is secret-free and bounded") {
  web::NetworkConfigurationSubmissionSnapshot snapshot{
      .state = web::NetworkConfigurationSubmissionState::failed,
      .start_status = network::NetworkConfigurationStartStatus::started,
      .operation = {.state = network::NetworkConfigurationOperationState::failed,
                    .status = network::NetworkConfigurationOperationStatus::trial_failed,
                    .runtime_status = network::NetworkRuntimeStatus::platform_error,
                    .platform_failure = network::NetworkPlatformFailure::authentication_rejected,
                    .operation_id = 9U,
                    .expected_generation = 7U,
                    .resulting_generation = 7U,
                    .detail = 123U},
      .request_id = 11U,
      .client_request_id = 206U,
      .start_result_available = true,
  };
  const network::OptionalIpv4Address handover_address{
      .value = network::Ipv4Address::from_octets(192, 0, 2, 14), .present = true};
  Capture capture;
  CHECK_EQ(web::stream_network_configuration_operation_json(snapshot, "enenra-a1b2c3.local",
                                                            handover_address, sink(capture)),
           web::WebStatusApiStatus::ok);
  CHECK(capture.body.find("\"state\":\"failed\"") != std::string::npos);
  CHECK(capture.body.find("\"client_request_id\":206") != std::string::npos);
  CHECK(capture.body.find("\"platform_failure\":\"authentication_rejected\"") != std::string::npos);
  CHECK(capture.body.find("\"mdns_name\":\"enenra-a1b2c3.local\"") != std::string::npos);
  CHECK(capture.body.find("\"station_ipv4\":null") != std::string::npos);
  CHECK(capture.body.find("password") == std::string::npos);
  CHECK_LE(capture.maximum_chunk, web::kWebJsonChunkBytes);
  snapshot.state = web::NetworkConfigurationSubmissionState::succeeded;
  snapshot.operation = {.state = network::NetworkConfigurationOperationState::succeeded,
                        .operation_id = 9U,
                        .expected_generation = 7U,
                        .resulting_generation = 8U};
  capture = {};
  CHECK_EQ(web::stream_network_configuration_operation_json(snapshot, "enenra-a1b2c3.local",
                                                            handover_address, sink(capture)),
           web::WebStatusApiStatus::ok);
  CHECK(capture.body.find("\"station_ipv4\":\"192.0.2.14\"") != std::string::npos);
  capture = {};
  CHECK_EQ(web::stream_network_configuration_operation_json(snapshot, "enenra-a1b2c3.local", {},
                                                            sink(capture)),
           web::WebStatusApiStatus::ok);
  CHECK(capture.body.find("\"station_ipv4\":null") != std::string::npos);
}

TEST_CASE("driver input diagnostics JSON is typed self-contained and bounded") {
  core::DriverInputDiagnosticsSnapshot snapshot{.captured_ms = 2'000U};
  CHECK(snapshot.inputs.push_back({
      .target = {.driver_type = "sgp30",
                 .manufacturer = "Sensirion",
                 .model = "SGP30",
                 .manufacturer_serial = core::ManufacturerSerial::from_numeric(0x1234U),
                 .bus_id = 0U,
                 .address = 0x58U,
                 .instance_id = 0x1234U},
      .descriptor = {.capability = core::CapabilityId::absolute_humidity,
                     .purpose = core::DriverInputPurpose::runtime_compensation,
                     .requirement = core::DriverInputRequirement::optional,
                     .quality_policy = core::DriverInputQualityPolicy::valid_only,
                     .maximum_age_ms = 5'000U,
                     .minimum_application_interval_ms = 60'000U,
                     .minimum_value = 0.0F,
                     .maximum_value = 256.0F},
      .diagnostic = {.capability = core::CapabilityId::absolute_humidity,
                     .state = core::DriverInputState::apply_failed,
                     .last_result =
                         core::operation_error(core::OperationStatus::nack,
                                               core::OperationContext::runtime_input, 0x108U),
                     .last_observed_ms = 1'900U,
                     .last_applied_ms = 1'000U,
                     .last_applied_provenance = {.producer_id = "absolute_humidity_v1",
                                                 .source_instance_id = 0xA0U,
                                                 .additional_source_instance_ids = {0xB0U, 0U, 0U}},
                     .last_application = core::DriverInputApplication::unchanged,
                     .has_last_applied = true},
  }));

  Capture capture;
  CHECK_EQ(web::stream_driver_input_diagnostics_json(&snapshot, sink(capture)),
           web::WebStatusApiStatus::ok);
  CHECK(capture.body.find("\"state\":\"ready\"") != std::string::npos);
  CHECK(capture.body.find("\"captured_ms\":2000") != std::string::npos);
  CHECK(capture.body.find("\"family\":\"sgp30\"") != std::string::npos);
  CHECK(capture.body.find("\"capability\":\"absolute_humidity\"") != std::string::npos);
  CHECK(capture.body.find("\"state\":\"apply_failed\"") != std::string::npos);
  CHECK(capture.body.find("\"status\":\"nack\",\"context\":\"runtime_input\","
                          "\"io_operation\":\"none\",\"detail\":264") != std::string::npos);
  CHECK(capture.body.find("\"last_applied_ms\":1000") != std::string::npos);
  CHECK(capture.body.find("\"last_application\":\"unchanged\"") != std::string::npos);
  CHECK(capture.body.find("\"producer\":\"absolute_humidity_v1\"") != std::string::npos);
  CHECK(capture.body.find("\"sources\":[\"0x00000000000000A0\",\"0x00000000000000B0\"]") !=
        std::string::npos);
  CHECK(capture.body.find("password") == std::string::npos);
  CHECK_LE(capture.maximum_chunk, web::kWebJsonChunkBytes);
}

TEST_CASE("driver input diagnostics JSON has explicit startup and sink failure") {
  Capture startup;
  CHECK_EQ(web::stream_driver_input_diagnostics_json(nullptr, sink(startup)),
           web::WebStatusApiStatus::ok);
  CHECK_EQ(startup.body, "{\"state\":\"starting\",\"captured_ms\":null,\"inputs\":[]}");

  core::DriverInputDiagnosticsSnapshot snapshot{};
  Capture rejecting;
  rejecting.accepted_chunks = 0U;
  CHECK_EQ(web::stream_driver_input_diagnostics_json(&snapshot, sink(rejecting)),
           web::WebStatusApiStatus::write_failed);
}

TEST_CASE("inventory diagnostics JSON preserves accepted observed and additional identities") {
  constexpr std::array accepted_identities{
      inventory_identity("sensor_a", "Model A", core::ManufacturerSerial::from_numeric(1U), 0x40U,
                         0xA1U),
      inventory_identity("sensor_b", "Model B", core::ManufacturerSerial::from_text("SERIAL-B"),
                         0x41U, 0xB1U),
  };
  constexpr std::array observed_identities{
      inventory_identity("sensor_a", "Model A", core::ManufacturerSerial::from_numeric(1U), 0x40U,
                         0xA1U),
      inventory_identity("sensor_b", "Model B", core::ManufacturerSerial::from_text("SERIAL-C"),
                         0x41U, 0xB2U),
      inventory_identity("sensor_c", "Model C", core::ManufacturerSerial::from_numeric(3U), 0x42U,
                         0xC1U),
  };
  core::AcceptedInventory accepted = diagnostic_inventory(accepted_identities);
  const core::AcceptedInventory observed = diagnostic_inventory(observed_identities);
  accepted.generation = 8U;
  core::InventoryDiagnosticsSnapshot snapshot{};
  CHECK_EQ(core::build_inventory_diagnostics_snapshot({.captured_ms = 5'000U,
                                                       .load = core::InventoryLoadStatus::valid,
                                                       .storage_detail = 17U,
                                                       .accepted = &accepted,
                                                       .observed = &observed},
                                                      snapshot),
           core::InventoryDiagnosticsBuildStatus::ok);

  Capture capture;
  CHECK_EQ(web::stream_inventory_diagnostics_json(&snapshot, sink(capture)),
           web::WebStatusApiStatus::ok);
  CHECK(capture.body.find("\"state\":\"ready\"") != std::string::npos);
  CHECK(capture.body.find("\"load\":\"valid\",\"generation\":8") != std::string::npos);
  CHECK(capture.body.find("\"kind\":\"current_discovery\"") != std::string::npos);
  CHECK(capture.body.find("\"accepted\":2,\"observed\":3,\"matched\":1") != std::string::npos);
  CHECK(capture.body.find("\"match\":\"replaced\"") != std::string::npos);
  CHECK(capture.body.find("\"format\":\"text\",\"value\":\"SERIAL-B\"") != std::string::npos);
  CHECK(capture.body.find("\"family\":\"sensor_c\"") != std::string::npos);
  CHECK(capture.body.find("\"capabilities\":[\"temperature\",\"relative_humidity\"]") !=
        std::string::npos);
  CHECK(capture.body.find("password") == std::string::npos);
  CHECK_LE(capture.maximum_chunk, web::kWebJsonChunkBytes);
}

TEST_CASE("inventory diagnostics JSON exposes proposal authority and unavailable startup") {
  Capture startup;
  CHECK_EQ(web::stream_inventory_diagnostics_json(nullptr, sink(startup)),
           web::WebStatusApiStatus::ok);
  CHECK_EQ(startup.body,
           "{\"state\":\"starting\",\"captured_ms\":null,\"repository\":null,"
           "\"control\":null,\"observation\":null,\"accepted\":[],\"additional\":[]}");

  constexpr std::array accepted_identities{
      inventory_identity("sensor_a", "Model A", core::ManufacturerSerial::from_numeric(1U), 0x40U,
                         0xA1U),
  };
  constexpr std::array proposal_identities{
      inventory_identity("sensor_a", "Model A", core::ManufacturerSerial::from_numeric(2U), 0x40U,
                         0xA2U),
  };
  core::AcceptedInventory accepted = diagnostic_inventory(accepted_identities);
  const core::AcceptedInventory proposal = diagnostic_inventory(proposal_identities);
  accepted.generation = 3U;
  core::SystemControl control;
  CHECK_EQ(control.request_rescan(), core::SystemControlStatus::ok);
  CHECK_EQ(control.begin_rescan(), core::SystemControlStatus::ok);
  CHECK_EQ(control.complete_rescan(proposal, &accepted, {.completed_ms = 10, .proposal_id = 41}),
           core::SystemControlStatus::ok);
  core::InventoryDiagnosticsSnapshot snapshot{};
  CHECK_EQ(core::build_inventory_diagnostics_snapshot(
               {.captured_ms = 6'000U,
                .load = core::InventoryLoadStatus::valid,
                .accepted = &accepted,
                .observed = control.proposal(),
                .observation_kind = core::InventoryObservationKind::rescan_proposal,
                .control = control.snapshot()},
               snapshot),
           core::InventoryDiagnosticsBuildStatus::ok);

  Capture proposal_capture;
  CHECK_EQ(web::stream_inventory_diagnostics_json(&snapshot, sink(proposal_capture)),
           web::WebStatusApiStatus::ok);
  CHECK(proposal_capture.body.find("\"state\":\"awaiting_rescan_decision\"") != std::string::npos);
  CHECK(proposal_capture.body.find("\"has_proposal\":true") != std::string::npos);
  CHECK(proposal_capture.body.find("\"kind\":\"rescan_proposal\"") != std::string::npos);

  Capture rejecting;
  rejecting.accepted_chunks = 0U;
  CHECK_EQ(web::stream_inventory_diagnostics_json(&snapshot, sink(rejecting)),
           web::WebStatusApiStatus::write_failed);
}

TEST_CASE("significant diagnostic events JSON is typed chronological and bounded") {
  core::SignificantEventRing ring;
  CHECK_EQ(ring.append({.timestamp_ms = 100U,
                        .subject_instance_id = 0x1234U,
                        .error = core::operation_error(core::OperationStatus::nack,
                                                       core::OperationContext::measurement, 0x108U),
                        .kind = core::SignificantEventKind::recovery_started}),
           core::SignificantEventRingStatus::ok);
  CHECK_EQ(ring.append({.timestamp_ms = 200U,
                        .subject_instance_id = 0x20U,
                        .related_instance_id = 0x10U,
                        .preferred_instance_id = 0x20U,
                        .kind = core::SignificantEventKind::source_restored,
                        .capability = core::CapabilityId::temperature}),
           core::SignificantEventRingStatus::ok);
  CHECK_EQ(ring.append({.timestamp_ms = 300U,
                        .subject_instance_id = 0x30U,
                        .kind = core::SignificantEventKind::maintenance_running,
                        .maintenance_operation = core::MaintenanceOperation::fan_cleaning}),
           core::SignificantEventRingStatus::ok);

  Capture capture;
  CHECK_EQ(web::stream_significant_events_json(event_reader(ring), sink(capture)),
           web::WebStatusApiStatus::ok);
  CHECK(capture.body.find("\"capacity\":32") != std::string::npos);
  CHECK(capture.body.find("\"count\":3") != std::string::npos);
  CHECK(capture.body.find("\"overwritten\":0") != std::string::npos);
  const std::size_t recovery = capture.body.find("\"event\":\"recovery.started\"");
  const std::size_t restored = capture.body.find("\"event\":\"source.restored\"");
  CHECK(recovery != std::string::npos);
  CHECK(restored != std::string::npos);
  CHECK_LT(recovery, restored);
  CHECK(capture.body.find("\"severity\":\"warning\"") != std::string::npos);
  CHECK(capture.body.find("\"status\":\"nack\"") != std::string::npos);
  CHECK(capture.body.find("\"detail\":264") != std::string::npos);
  CHECK(capture.body.find("\"capability\":\"temperature\"") != std::string::npos);
  CHECK(capture.body.find("\"operation\":\"fan_cleaning\"") != std::string::npos);
  CHECK(capture.body.find("password") == std::string::npos);
  CHECK_LE(capture.maximum_chunk, web::kWebJsonChunkBytes);
}

namespace {

struct ExpiringEventReader {
  core::SignificantEventRing ring{};
  bool mutated{};
};

[[nodiscard]] bool expiring_snapshot(void* const context,
                                     core::SignificantEventRingSnapshot& output) noexcept {
  auto& reader_context = *static_cast<ExpiringEventReader*>(context);
  output = reader_context.ring.snapshot();
  return true;
}

[[nodiscard]] core::SignificantEventRingStatus expiring_read(
    void* const context, const core::SignificantEventRingSnapshot& snapshot_value,
    const std::size_t offset, core::SignificantEvent& output) noexcept {
  auto& reader_context = *static_cast<ExpiringEventReader*>(context);
  if (!reader_context.mutated) {
    reader_context.mutated = true;
    static_cast<void>(reader_context.ring.append(
        {.timestamp_ms = 2U, .kind = core::SignificantEventKind::inventory_reconciled}));
  }
  return reader_context.ring.read(snapshot_value, offset, output);
}

}  // namespace

TEST_CASE("significant diagnostic event serialization rejects an expired snapshot") {
  ExpiringEventReader reader_context;
  CHECK_EQ(reader_context.ring.append(
               {.timestamp_ms = 1U, .kind = core::SignificantEventKind::inventory_enrolled}),
           core::SignificantEventRingStatus::ok);
  Capture capture;
  CHECK_EQ(web::stream_significant_events_json(
               {.context = &reader_context, .snapshot = expiring_snapshot, .read = expiring_read},
               sink(capture)),
           web::WebStatusApiStatus::diagnostic_event_snapshot_expired);
}

TEST_CASE("weather JSON exposes attribution and coherent visible Forecast data") {
  using weather::WeatherField;
  weather::WeatherSnapshot snapshot{};
  const auto* protocol = weather::find_weather_protocol(weather::ProviderId::open_meteo);
  if (protocol == nullptr) {
    FAIL("Open-Meteo is not admitted");
    return;
  }
  snapshot.profile = &protocol->profile();
  snapshot.state = weather::WeatherServiceState::ready;
  snapshot.last_result = weather::ProviderResultStatus::success;
  snapshot.current_freshness = weather::WeatherFreshness::fresh;
  snapshot.forecast_freshness = weather::WeatherFreshness::stale;
  snapshot.revision = 7U;
  snapshot.captured_ms = 10'000U;
  snapshot.acquired_ms = 9'000U;
  snapshot.acquired_utc_seconds = 1'800'000'000;
  snapshot.age_ms = 1'000U;
  snapshot.location = {.latitude_e6 = -500'000, .longitude_e6 = 37'617'300, .configured = true};
  CHECK(snapshot.time_zone.assign("Europe/Moscow"));
  snapshot.refresh_interval = weather::RefreshInterval::minutes_30;
  snapshot.data.current.utc_unix_seconds = 1'800'000'000;
  snapshot.data.current.origin = weather::WeatherOrigin::model;
  snapshot.data.current.fields = weather::field_bit(WeatherField::air_temperature) |
                                 weather::field_bit(WeatherField::dew_point) |
                                 weather::field_bit(WeatherField::wind_direction) |
                                 weather::field_bit(WeatherField::wind_gusts) |
                                 weather::field_bit(WeatherField::visibility);
  snapshot.data.current.air_temperature_c = 20.5F;
  snapshot.data.current.dew_point_c = 11.25F;
  snapshot.data.current.wind_direction_degrees = 275.0F;
  snapshot.data.current.wind_gusts_kmh = 22.8F;
  snapshot.data.current.visibility_m = 18'400.0F;
  snapshot.data.forecast_start_utc_seconds = 1'800'003'600;
  snapshot.data.forecast_count = 1U;
  snapshot.data.forecast[0] = {
      .utc_unix_seconds = 1'800'003'600,
      .period = {1'800'000'000, 1'800'003'600},
      .air_temperature_c = 21.0F,
      .resolution_seconds = 3'600U,
      .fields = weather::field_bit(WeatherField::air_temperature) |
                weather::field_bit(WeatherField::condition) |
                weather::field_bit(WeatherField::any_probability),
      .condition = weather::WeatherCondition::overcast,
      .origin = weather::WeatherOrigin::model,
      .any_probability_percent = 0U,
  };
  Capture capture;
  CHECK_EQ(web::stream_weather_json(snapshot, sink(capture)), web::WebStatusApiStatus::ok);
  CHECK(capture.body.find("\"attribution_url\":\"https://open-meteo.com/\"") != std::string::npos);
  CHECK(capture.body.find("\"latitude\":-0.500000") != std::string::npos);
  CHECK(capture.body.find("\"time_zone\":\"Europe/Moscow\"") != std::string::npos);
  CHECK(capture.body.find("\"refresh_interval\":\"30_minutes\"") != std::string::npos);
  CHECK(capture.body.find("\"current\":{\"freshness\":\"fresh\"") != std::string::npos);
  CHECK(capture.body.find("\"relative_humidity_percent\":null") != std::string::npos);
  CHECK(capture.body.find("\"dew_point_c\":11.25") != std::string::npos);
  CHECK(capture.body.find("\"wind_direction_degrees\":275") != std::string::npos);
  CHECK(capture.body.find("\"wind_gusts_kmh\":") != std::string::npos);
  CHECK(capture.body.find("\"visibility_m\":18400") != std::string::npos);
  CHECK(capture.body.find("\"forecast\":{\"freshness\":\"stale\"") != std::string::npos);
  CHECK(capture.body.find("\"records\":[{") != std::string::npos);
  CHECK(capture.body.find("\"condition\":\"overcast\"") != std::string::npos);
  CHECK(capture.body.find("\"start_utc_seconds\":1800000000") != std::string::npos);
  CHECK(capture.body.find("\"any_probability_percent\":0") != std::string::npos);
  CHECK(capture.body.find("\"rain_probability_percent\":null") != std::string::npos);
  CHECK(capture.body.find("\"snow_probability_percent\":null") != std::string::npos);
  CHECK(capture.body.find("\"weather_code\"") == std::string::npos);
  CHECK(capture.body.find("\"today\"") == std::string::npos);
  CHECK_LE(capture.maximum_chunk, web::kWebJsonChunkBytes);
}

TEST_CASE("weather JSON hides expired numeric data") {
  weather::WeatherSnapshot snapshot{};
  snapshot.last_result = weather::ProviderResultStatus::tls_failed;
  snapshot.last_detail = 0x801AU;
  snapshot.transport_error = {.tls_code = -0x2700, .certificate_flags = 0x08U, .socket_errno = 11};
  snapshot.state = weather::WeatherServiceState::provider_failed;
  snapshot.current_freshness = weather::WeatherFreshness::expired;
  snapshot.forecast_freshness = weather::WeatherFreshness::expired;
  snapshot.data.current.fields = weather::field_bit(weather::WeatherField::air_temperature);
  snapshot.data.current.air_temperature_c = 99.0F;
  snapshot.data.current.dew_point_c = 98.0F;
  snapshot.data.forecast_count = 1U;
  snapshot.data.forecast[0].air_temperature_c = 99.0F;

  Capture capture;
  CHECK_EQ(web::stream_weather_json(snapshot, sink(capture)), web::WebStatusApiStatus::ok);
  CHECK(capture.body.find("\"air_temperature_c\":null") != std::string::npos);
  CHECK(capture.body.find("\"dew_point_c\":null") != std::string::npos);
  CHECK(capture.body.find("\"records\":[]") != std::string::npos);
  CHECK(
      capture.body.find(
          "\"transport_error\":{\"tls_code\":-9984,\"certificate_flags\":8,\"socket_errno\":11}") !=
      std::string::npos);
  CHECK(capture.body.find("\"today\"") == std::string::npos);
  CHECK(capture.body.find(":99") == std::string::npos);
}

TEST_CASE("WTHR-016 weather JSON does not derive total precipitation probability") {
  weather::WeatherSnapshot snapshot{};
  const auto* protocol = weather::find_weather_protocol(weather::ProviderId::weatherapi);
  CHECK(protocol != nullptr);
  if (protocol == nullptr) return;
  snapshot.provider_id = weather::ProviderId::weatherapi;
  snapshot.profile = &protocol->profile();
  snapshot.forecast_freshness = weather::WeatherFreshness::fresh;
  snapshot.data.forecast_count = 1U;
  snapshot.data.forecast[0] = {
      .utc_unix_seconds = 1'800'010'800,
      .period = {1'800'000'000, 1'800'010'800},
      .resolution_seconds = 10'800U,
      .fields = weather::field_bit(weather::WeatherField::rain_probability) |
                weather::field_bit(weather::WeatherField::snow_probability),
      .rain_probability_percent = 25U,
      .snow_probability_percent = 30U,
  };
  Capture capture;
  CHECK_EQ(web::stream_weather_json(snapshot, sink(capture)), web::WebStatusApiStatus::ok);
  CHECK(capture.body.find("\"id\":\"weatherapi\",\"name\":\"WeatherAPI.com\",\"available\":true") !=
        std::string::npos);
  CHECK(capture.body.find(
            R"("credential_key":"weather.weatherapi.api_key","fixed_refresh_ms":null)") !=
        std::string::npos);
  CHECK(capture.body.find(
            R"("credential_key":"weather.yandex.api_key","fixed_refresh_ms":3600000)") !=
        std::string::npos);
  CHECK(
      capture.body.find(R"("attribution_url":"https://www.weatherapi.com/","current_fields":[)") !=
      std::string::npos);
  CHECK(capture.body.find("\"resolution_seconds\":10800") != std::string::npos);
  CHECK(capture.body.find("\"any_probability_percent\":null") != std::string::npos);
  CHECK(capture.body.find("\"rain_probability_percent\":25") != std::string::npos);
  CHECK(capture.body.find("\"snow_probability_percent\":30") != std::string::npos);
}

TEST_CASE("manual time request parser accepts exact bounded UTC and rejects schema errors") {
  std::string body = R"({"utc_unix_seconds":1800000000,"client_request_id":91,)"
                     R"("owner_password":"owner\u002Dpassword"})";
  web::ParsedManualTimeRequest parsed{};
  CHECK_EQ(web::parse_manual_time_request(mutable_bytes(body), parsed),
           web::ManualTimeParseStatus::ok);
  CHECK_EQ(parsed.utc_unix_seconds, 1'800'000'000);
  CHECK_EQ(parsed.client_request_id, 91U);
  CHECK_EQ(decoded_text(parsed.owner_password), "owner-password");

  const auto parse = [](std::string text) {
    web::ParsedManualTimeRequest output{};
    return web::parse_manual_time_request(mutable_bytes(text), output);
  };
  CHECK_EQ(parse(R"({"utc_unix_seconds":946684799,"client_request_id":1})"),
           web::ManualTimeParseStatus::invalid_value);
  CHECK_EQ(parse(R"({"utc_unix_seconds":7258118400,"client_request_id":1})"),
           web::ManualTimeParseStatus::invalid_value);
  CHECK_EQ(parse(R"({"utc_unix_seconds":1800000000,"client_request_id":0})"),
           web::ManualTimeParseStatus::invalid_value);
  CHECK_EQ(parse(R"({"utc_unix_seconds":1800000000,"utc_unix_seconds":1800000001,)"
                 R"("client_request_id":1})"),
           web::ManualTimeParseStatus::invalid_schema);
}

TEST_CASE("manual time mailbox correlates one terminal operation and streams no secret") {
  web::ManualTimeMailbox mailbox;
  const web::ManualTimeSubmitResult submitted = mailbox.submit(1'800'000'000, 101U);
  CHECK_EQ(submitted.status, web::ManualTimeSubmitStatus::accepted);
  CHECK_EQ(mailbox.submit(1'800'000'001, 102U).status, web::ManualTimeSubmitStatus::busy);
  CHECK(mailbox.release_to_station(submitted.request_id));
  web::ManualTimeSubmissionRequest request{};
  CHECK(mailbox.take(request, 1'000U));
  CHECK_EQ(request.utc_unix_seconds, 1'800'000'000);
  CHECK_EQ(mailbox.snapshot().state, web::ManualTimeSubmissionState::running);
  mailbox.publish_result(request.request_id,
                         {.status = time::ManualTimeSynchronizationStatus::applied}, 1'050U);
  CHECK_EQ(mailbox.snapshot().state, web::ManualTimeSubmissionState::succeeded);

  Capture capture;
  CHECK_EQ(web::stream_manual_time_operation_json(mailbox.snapshot(), sink(capture)),
           web::WebStatusApiStatus::ok);
  CHECK(capture.body.find("\"state\":\"succeeded\"") != std::string::npos);
  CHECK(capture.body.find("\"status\":\"applied\"") != std::string::npos);
  CHECK(capture.body.find("\"requested_utc_unix_seconds\":1800000000") != std::string::npos);
  CHECK(capture.body.find("password") == std::string::npos);

  const web::ManualTimeSubmitResult next = mailbox.submit(1'800'000'002, 103U);
  CHECK_EQ(next.status, web::ManualTimeSubmitStatus::accepted);
  CHECK(mailbox.release_to_station(next.request_id));
  CHECK(mailbox.take(request, 2'000U));
  mailbox.publish_result(request.request_id,
                         {.status = time::ManualTimeSynchronizationStatus::platform_error}, 2'050U);
  CHECK_EQ(mailbox.snapshot().state, web::ManualTimeSubmissionState::failed);
}
