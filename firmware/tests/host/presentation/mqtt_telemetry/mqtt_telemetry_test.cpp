#include "enenra/mqtt/mqtt_telemetry.h"

#include <doctest/doctest.h>

#include <array>
#include <cstdint>
#include <deque>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "enenra/core/configuration.h"
#include "enenra/core/metric.h"
#include "enenra/mqtt/mqtt_configuration.h"

namespace {

namespace core = enenra::core;
namespace mqtt = enenra::mqtt;

constexpr mqtt::WallTime kValidUtc{.unix_seconds = 1'800'000'000, .valid = true};

class FakePlatform final : public mqtt::IMqttPlatform {
 public:
  mqtt::PlatformResult start(const mqtt::ConnectionParameters& parameters) noexcept override {
    ++start_count;
    client_id.assign(parameters.client_id);
    state_topic.assign(parameters.state_topic);
    availability_topic.assign(parameters.availability_topic);
    return start_result;
  }

  mqtt::PlatformResult stop(const bool graceful) noexcept override {
    ++stop_count;
    graceful_stop = graceful;
    return {};
  }

  mqtt::PlatformResult publish_online() noexcept override {
    publications.emplace_back("online");
    return online_result;
  }

  mqtt::PlatformResult publish_state(const std::string_view payload) noexcept override {
    publications.emplace_back(payload);
    return state_result;
  }

  bool poll_event(mqtt::PlatformEvent& event) noexcept override {
    if (events.empty()) {
      return false;
    }
    event = events.front();
    events.pop_front();
    return true;
  }

  mqtt::PlatformResult start_result{};
  mqtt::PlatformResult online_result{};
  mqtt::PlatformResult state_result{};
  std::deque<mqtt::PlatformEvent> events{};
  std::vector<std::string> publications{};
  std::string client_id{};
  std::string state_topic{};
  std::string availability_topic{};
  std::uint32_t start_count{};
  std::uint32_t stop_count{};
  bool graceful_stop{};
};

[[nodiscard]] mqtt::DeviceIdentity identity() {
  constexpr std::array<std::uint8_t, 6> mac{{0x02U, 0x00U, 0x00U, 0x12U, 0x34U, 0xABU}};
  mqtt::DeviceIdentity result{};
  CHECK(mqtt::make_device_identity(mac, result));
  return result;
}

[[nodiscard]] mqtt::MqttConfiguration enabled_configuration() {
  mqtt::MqttConfiguration result{};
  CHECK(result.broker_host.assign("broker.local"));
  result.enabled = true;
  return result;
}

[[nodiscard]] core::StationSnapshot station_snapshot(const std::uint64_t generation = 7U) {
  core::StationSnapshot result{};
  result.generation = generation;
  result.created_at_ms = 1'000U;
  result.attention.overall = {
      .level = core::ConditionLevel::fair,
      .factor = core::FactorId::temperature_high,
      .quality = core::MetricQuality::valid,
      .reason = core::QualityReason::none,
      .has_level = true,
  };
  result.attention.dominant_factor = core::FactorId::temperature_high;
  result.attention.primary_action = core::ActionId::cool_room;
  CHECK(result.canonical_metrics.push_back({
      .capability = core::CapabilityId::temperature,
      .value = core::MetricValue::from_float(23.5F),
      .timestamp_ms = 950U,
      .quality = core::MetricQuality::valid,
      .reason = core::QualityReason::none,
      .kind = core::MetricKind::canonical,
      .provenance = {.producer_id = "test", .source_instance_id = 0x1234U},
      .has_value = true,
  }));
  core::DriverIdentity driver{
      .driver_type = "scd4x",
      .manufacturer = "Sensirion",
      .model = "SCD41",
      .bus_id = 0U,
      .address = 0x62U,
      .instance_id = 0x1234U,
  };
  core::DriverDiagnosticSnapshot health{};
  health.state = core::DriverState::operational;
  health.has_success = true;
  health.last_success_ms = 950U;
  CHECK(result.devices.push_back({.identity = driver, .health = health}));
  return result;
}

TEST_CASE("MQTT configuration defaults are disabled and decode without hidden state") {
  core::ConfigurationRegistry registry;
  CHECK_EQ(mqtt::register_mqtt_configuration(registry), core::ConfigurationRegistryStatus::ok);
  CHECK_EQ(registry.descriptors().size(), 6U);

  core::ConfigurationSnapshot defaults;
  CHECK_EQ(registry.defaults(defaults), core::ConfigurationValidationStatus::ok);
  mqtt::MqttConfiguration decoded{};
  CHECK_EQ(mqtt::read_mqtt_configuration(defaults, decoded), mqtt::ConfigurationStatus::ok);
  CHECK_FALSE(decoded.enabled);
  CHECK(decoded.broker_host.view().empty());
  CHECK_EQ(decoded.broker_port, 1883U);
  CHECK(decoded.password.empty());
  CHECK_EQ(mqtt::publish_interval_ms(decoded.publish_interval), 60'000U);
}

TEST_CASE("MQTT settings normalize stored decimal IPv4 and reject malformed numeric hosts") {
  core::ConfigurationRegistry registry;
  CHECK_EQ(mqtt::register_mqtt_configuration(registry), core::ConfigurationRegistryStatus::ok);
  core::ConfigurationSnapshot defaults;
  CHECK_EQ(registry.defaults(defaults), core::ConfigurationValidationStatus::ok);
  for (std::string_view host : {"192.168.1.010", "999.999.999.999", "broker.local"}) {
    core::ConfigurationSnapshot candidate;
    for (const auto& entry : defaults.entries.values()) {
      const auto bytes =
          entry.id == core::SettingId::mqtt_broker_host
              ? std::span<const std::uint8_t>{reinterpret_cast<const std::uint8_t*>(host.data()),
                                              host.size()}
              : defaults.value(entry);
      CHECK(candidate.append(entry.id, entry.type, bytes));
    }
    if (host == "999.999.999.999") {
      CHECK_NE(registry.validate(candidate), core::ConfigurationValidationStatus::ok);
    } else {
      mqtt::MqttConfiguration decoded{};
      CHECK_EQ(mqtt::read_mqtt_configuration(candidate, decoded), mqtt::ConfigurationStatus::ok);
      CHECK_EQ(decoded.broker_host.view(),
               host == "broker.local" ? "broker.local" : "192.168.1.10");
    }
  }
}

TEST_CASE("MQTT device age is nullable only before success or on time reversal") {
  auto model = station_snapshot();
  auto& health = model.devices[0].health;
  health = {};
  mqtt::MqttPayloadStorage storage{};
  CHECK_EQ(mqtt::encode_state_json(model, identity(), 1050U, {}, storage), mqtt::EncodeStatus::ok);
  CHECK(storage.view().find(R"("last_success_ms":null,"age_ms":null)") != std::string_view::npos);
  health.has_success = true;
  CHECK_EQ(mqtt::encode_state_json(model, identity(), 1050U, {}, storage), mqtt::EncodeStatus::ok);
  CHECK(storage.view().find(R"("last_success_ms":0,"age_ms":1050)") != std::string_view::npos);
}

TEST_CASE("MQTT identity and state JSON use the exact stable contract") {
  const mqtt::DeviceIdentity device = identity();
  CHECK_EQ(device.device_id.view(), "0200001234ab");
  CHECK_EQ(device.client_id.view(), "enenra-0200001234ab");
  CHECK_EQ(device.state_topic.view(), "enenra/0200001234ab/state");
  CHECK_EQ(device.availability_topic.view(), "enenra/0200001234ab/availability");

  mqtt::MqttPayloadStorage storage{};
  const core::StationSnapshot snapshot = station_snapshot();
  CHECK_EQ(mqtt::encode_state_json(snapshot, device, 1'050U,
                                   {.unix_seconds = 1'800'000'000, .valid = true}, storage),
           mqtt::EncodeStatus::ok);
  CHECK(storage.view().find("\"schema\":1,\"device_id\":\"0200001234ab\"") !=
        std::string_view::npos);
  CHECK(storage.view().find("\"published_at_utc\":1800000000") != std::string_view::npos);
  CHECK(storage.view().find("\"room\":{\"available\":true,\"level\":\"fair\"") !=
        std::string_view::npos);
  CHECK(storage.view().find("\"id\":\"temperature\",\"value\":23.5,\"unit\":\"degC\"") !=
        std::string_view::npos);
  CHECK(storage.view().find("\"family\":\"scd4x\",\"model\":\"SCD41\"") != std::string_view::npos);
}

TEST_CASE("SGP4X-008 MQTT retains separate concentration and index values with quality") {
  auto snapshot = station_snapshot();
  for (const auto capability : {core::CapabilityId::total_volatile_organic_compounds,
                                core::CapabilityId::voc_index, core::CapabilityId::nox_index}) {
    CHECK(snapshot.canonical_metrics.push_back({
        .capability = capability,
        .value = core::MetricValue::from_uint32(150),
        .timestamp_ms = 950,
        .quality = core::MetricQuality::degraded,
        .reason = core::QualityReason::accuracy_not_guaranteed,
        .kind = core::MetricKind::canonical,
        .provenance = {"test", 0x5555, core::capability_bit(capability)},
        .has_value = true,
    }));
  }
  mqtt::MqttPayloadStorage storage{};
  CHECK_EQ(mqtt::encode_state_json(snapshot, identity(), 1'050U, {}, storage),
           mqtt::EncodeStatus::ok);
  CHECK(storage.view().find("\"id\":\"voc_index\",\"value\":150,\"unit\":\"index_points\"") !=
        std::string_view::npos);
  CHECK(storage.view().find("\"id\":\"nox_index\",\"value\":150,\"unit\":\"index_points\"") !=
        std::string_view::npos);
  CHECK(storage.view().find(
            "\"id\":\"total_volatile_organic_compounds\",\"value\":150,\"unit\":\"ppb\"") !=
        std::string_view::npos);
  CHECK(storage.view().find("\"reason\":\"accuracy_not_guaranteed\"") != std::string_view::npos);
}

TEST_CASE("publisher orders availability before state and coalesces material transitions") {
  FakePlatform platform;
  mqtt::MqttPayloadStorage storage{};
  mqtt::MqttTelemetry telemetry{platform, storage, identity()};
  CHECK(telemetry.apply_configuration(enabled_configuration(), 1'000U));
  core::StationSnapshot snapshot = station_snapshot();

  telemetry.service(&snapshot, true, 1'000U, kValidUtc);
  CHECK_EQ(platform.start_count, 1U);
  CHECK(platform.publications.empty());

  platform.events.push_back({.id = mqtt::PlatformEventId::connected});
  telemetry.service(&snapshot, true, 1'001U, kValidUtc);
  CHECK_EQ(platform.publications.size(), 2U);
  if (platform.publications.size() != 2U) {
    return;
  }
  CHECK_EQ(platform.publications[0], "online");
  CHECK(platform.publications[1].find("\"generation\":7") != std::string::npos);

  snapshot.generation = 8U;
  snapshot.created_at_ms = 2'000U;
  telemetry.service(&snapshot, true, 2'000U, kValidUtc);
  CHECK_EQ(platform.publications.size(), 2U);

  snapshot.attention.overall.level = core::ConditionLevel::poor;
  telemetry.service(&snapshot, true, 2'100U, kValidUtc);
  CHECK_EQ(platform.publications.size(), 2U);
  telemetry.service(&snapshot, true, 7'099U, kValidUtc);
  CHECK_EQ(platform.publications.size(), 2U);
  telemetry.service(&snapshot, true, 7'100U, kValidUtc);
  CHECK_EQ(platform.publications.size(), 3U);
  if (platform.publications.size() != 3U) {
    return;
  }
  CHECK(platform.publications.back().find("\"generation\":8") != std::string::npos);
}

TEST_CASE("publisher reconnects after ten seconds without replaying stale snapshots") {
  FakePlatform platform;
  mqtt::MqttPayloadStorage storage{};
  mqtt::MqttTelemetry telemetry{platform, storage, identity()};
  CHECK(telemetry.apply_configuration(enabled_configuration(), 0U));
  core::StationSnapshot snapshot = station_snapshot();
  telemetry.service(&snapshot, true, 0U, kValidUtc);
  platform.events.push_back({.id = mqtt::PlatformEventId::connected});
  telemetry.service(&snapshot, true, 1U, kValidUtc);
  CHECK_EQ(platform.publications.size(), 2U);
  if (platform.publications.size() != 2U) {
    return;
  }

  platform.events.push_back({.id = mqtt::PlatformEventId::disconnected});
  telemetry.service(&snapshot, true, 2U, kValidUtc);
  CHECK_EQ(platform.stop_count, 1U);
  CHECK_EQ(telemetry.diagnostics().state, mqtt::PublisherState::fault);
  CHECK_EQ(telemetry.diagnostics().last_error, mqtt::PlatformStatus::unavailable);
  snapshot = station_snapshot(20U);
  telemetry.service(&snapshot, true, 10'001U, kValidUtc);
  CHECK_EQ(platform.start_count, 1U);
  telemetry.service(&snapshot, true, 10'002U, kValidUtc);
  CHECK_EQ(platform.start_count, 2U);
  CHECK_EQ(telemetry.diagnostics().state, mqtt::PublisherState::fault);
  CHECK_EQ(platform.publications.size(), 2U);

  platform.events.push_back({.id = mqtt::PlatformEventId::connected});
  telemetry.service(&snapshot, true, 10'003U, kValidUtc);
  CHECK_EQ(platform.publications.size(), 4U);
  if (platform.publications.size() != 4U) {
    return;
  }
  CHECK_EQ(platform.publications[2], "online");
  CHECK(platform.publications[3].find("\"generation\":20") != std::string::npos);
}

TEST_CASE("MQTT-008 transport events count one loss of an established session") {
  FakePlatform platform;
  mqtt::MqttPayloadStorage storage{};
  mqtt::MqttTelemetry telemetry{platform, storage, identity()};
  CHECK(telemetry.apply_configuration(enabled_configuration(), 0U));
  const core::StationSnapshot snapshot = station_snapshot();
  telemetry.service(&snapshot, true, 0U, kValidUtc);

  platform.events.push_back({.id = mqtt::PlatformEventId::connected});
  telemetry.service(&snapshot, true, 1U, kValidUtc);
  CHECK_EQ(telemetry.diagnostics().connection_count, 1U);

  platform.events.push_back({.id = mqtt::PlatformEventId::error, .detail = 0x8004U});
  platform.events.push_back({.id = mqtt::PlatformEventId::disconnected});
  telemetry.service(&snapshot, true, 2U, kValidUtc);
  CHECK_EQ(telemetry.diagnostics().disconnect_count, 1U);
  CHECK_FALSE(telemetry.diagnostics().session_usable);
  CHECK_EQ(telemetry.diagnostics().last_error, mqtt::PlatformStatus::command_failed);
  CHECK_EQ(telemetry.diagnostics().last_error_detail, 0x8004U);
  CHECK_EQ(telemetry.diagnostics().state, mqtt::PublisherState::fault);

  // MQTT-001: handing off another async attempt must not hide the outage or its reason.
  telemetry.service(&snapshot, true, 10'002U, kValidUtc);
  CHECK_EQ(platform.start_count, 2U);
  CHECK_EQ(telemetry.diagnostics().state, mqtt::PublisherState::fault);
  CHECK_EQ(telemetry.diagnostics().last_error_detail, 0x8004U);
  CHECK_EQ(telemetry.diagnostics().last_error, mqtt::PlatformStatus::command_failed);
  telemetry.service(&snapshot, true, 10'003U, kValidUtc);
  CHECK_EQ(telemetry.diagnostics().state, mqtt::PublisherState::fault);
  platform.events.push_back({.id = mqtt::PlatformEventId::connected});
  telemetry.service(&snapshot, true, 10'004U, kValidUtc);
  CHECK_EQ(telemetry.diagnostics().state, mqtt::PublisherState::connected);
  CHECK_EQ(telemetry.diagnostics().last_error, mqtt::PlatformStatus::ok);
  CHECK_EQ(telemetry.diagnostics().last_error_detail, 0U);
}

TEST_CASE("MQTT-001 MQTT-006 asynchronous publication never reports acceptance as completion") {
  FakePlatform platform;
  platform.state_result.status = mqtt::PlatformStatus::pending;
  mqtt::MqttPayloadStorage storage{};
  mqtt::MqttTelemetry telemetry{platform, storage, identity()};
  CHECK(telemetry.apply_configuration(enabled_configuration(), 0U));
  auto snapshot = station_snapshot();
  telemetry.service(&snapshot, true, 0U, kValidUtc);
  platform.events.push_back({.id = mqtt::PlatformEventId::connected});
  telemetry.service(&snapshot, true, 1U, kValidUtc);
  CHECK_EQ(telemetry.diagnostics().last_published_generation, 0U);
  snapshot.generation = 8U;
  telemetry.service(&snapshot, true, 90'000U, kValidUtc);
  CHECK_EQ(platform.publications.size(), 2U);
  platform.events.push_back({.id = mqtt::PlatformEventId::state_published});
  telemetry.service(&snapshot, true, 90'001U, kValidUtc);
  CHECK_EQ(telemetry.diagnostics().last_published_generation, 7U);
  CHECK_EQ(telemetry.diagnostics().last_publish_ms, 90'001U);
  telemetry.service(&snapshot, true, 150'001U, kValidUtc);
  CHECK_EQ(platform.publications.size(), 3U);
  CHECK(platform.publications.back().find("\"generation\":8") != std::string::npos);
}

TEST_CASE(
    "MQTT-001 pending work is invalidated on network loss and publishes only latest after "
    "reconnect") {
  FakePlatform platform;
  platform.state_result.status = mqtt::PlatformStatus::pending;
  mqtt::MqttPayloadStorage storage{};
  mqtt::MqttTelemetry telemetry{platform, storage, identity()};
  CHECK(telemetry.apply_configuration(enabled_configuration(), 0U));
  auto snapshot = station_snapshot();
  telemetry.service(&snapshot, true, 0U, kValidUtc);
  platform.events.push_back({.id = mqtt::PlatformEventId::connected});
  telemetry.service(&snapshot, true, 1U, kValidUtc);
  telemetry.service(&snapshot, false, 2U, kValidUtc);
  CHECK_EQ(platform.stop_count, 1U);
  CHECK_FALSE(platform.graceful_stop);
  platform.events.push_back({.id = mqtt::PlatformEventId::state_published});
  telemetry.service(&snapshot, false, 3U, kValidUtc);
  CHECK_EQ(telemetry.diagnostics().last_published_generation, 0U);
  snapshot.generation = 10U;
  telemetry.service(&snapshot, true, 4U, kValidUtc);
  platform.events.push_back({.id = mqtt::PlatformEventId::connected});
  telemetry.service(&snapshot, true, 5U, kValidUtc);
  CHECK(platform.publications.back().find("\"generation\":10") != std::string::npos);
}

TEST_CASE("MQTT-006 busy transport retries without a fault or stale backlog") {
  FakePlatform platform;
  platform.state_result.status = mqtt::PlatformStatus::busy;
  mqtt::MqttPayloadStorage storage{};
  mqtt::MqttTelemetry telemetry{platform, storage, identity()};
  CHECK(telemetry.apply_configuration(enabled_configuration(), 0U));
  auto snapshot = station_snapshot();
  telemetry.service(&snapshot, true, 0U, kValidUtc);
  platform.events.push_back({.id = mqtt::PlatformEventId::connected});
  telemetry.service(&snapshot, true, 1U, kValidUtc);
  CHECK_EQ(telemetry.diagnostics().publication_failure_count, 0U);
  CHECK_EQ(telemetry.diagnostics().last_published_generation, 0U);
  platform.state_result = {};
  snapshot.generation = 12U;
  telemetry.service(&snapshot, true, 101U, kValidUtc);
  CHECK_EQ(telemetry.diagnostics().last_published_generation, 12U);
}

TEST_CASE("MQTT-001 TIME-002 wait for valid UTC and publish only the latest local generation") {
  FakePlatform platform;
  mqtt::MqttPayloadStorage storage{};
  mqtt::MqttTelemetry telemetry{platform, storage, identity()};
  CHECK(telemetry.apply_configuration(enabled_configuration(), 0U));
  auto snapshot = station_snapshot();
  telemetry.service(&snapshot, false, 0U, {});
  CHECK_EQ(telemetry.diagnostics().state, mqtt::PublisherState::waiting_for_network);

  for (std::uint64_t generation = 1U; generation <= 3U; ++generation) {
    snapshot.generation = generation;
    telemetry.service(&snapshot, true, generation * 60'000U, {});
  }
  CHECK_EQ(platform.start_count, 0U);
  CHECK(platform.publications.empty());
  CHECK_EQ(telemetry.diagnostics().state, mqtt::PublisherState::waiting_for_time);

  telemetry.service(&snapshot, true, 180'001U, kValidUtc);
  CHECK_EQ(platform.start_count, 1U);
  CHECK(platform.publications.empty());
  snapshot.generation = 4U;
  platform.events.push_back({.id = mqtt::PlatformEventId::connected});
  telemetry.service(&snapshot, true, 180'002U, kValidUtc);
  CHECK_EQ(platform.publications.size(), 2U);
  if (platform.publications.size() != 2U) {
    return;
  }
  CHECK_EQ(platform.publications.front(), "online");
  CHECK(platform.publications.back().find("\"generation\":4") != std::string::npos);
  CHECK(platform.publications.back().find("\"published_at_utc\":1800000000") != std::string::npos);

  telemetry.service(&snapshot, true, 180'003U, {});
  CHECK_EQ(platform.stop_count, 1U);
  CHECK_FALSE(telemetry.diagnostics().session_usable);
  CHECK_EQ(telemetry.diagnostics().state, mqtt::PublisherState::waiting_for_time);
  telemetry.service(&snapshot, true, 280'000U, {});
  CHECK_EQ(platform.start_count, 1U);
  CHECK_EQ(platform.publications.size(), 2U);
}

}  // namespace
