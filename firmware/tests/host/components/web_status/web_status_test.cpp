#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>

#include "enenra/auth/owner_auth.h"
#include "enenra/network/network_configuration.h"
#include "enenra/presentation/rgb_status.h"
#include "enenra/web/configuration_api.h"
#include "enenra/web/owner_password_api.h"
#include "enenra/web/platform_diagnostics_api.h"
#include "enenra/web/status_api.h"
#include "enenra/web/system_health_api.h"

namespace {

namespace core = enenra::core;
namespace auth = enenra::auth;
namespace history = enenra::history;
namespace network = enenra::network;
namespace presentation = enenra::presentation;
namespace web = enenra::web;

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
    const std::size_t offset, history::TrendBucket& output) noexcept {
  return static_cast<history::TrendHistoryService*>(context)->read_bucket(snapshot_value, offset,
                                                                          output);
}

[[nodiscard]] web::TrendHistoryReader reader(history::TrendHistoryService& service) noexcept {
  return {.context = &service, .snapshot = direct_snapshot, .read_bucket = direct_read};
}

[[nodiscard]] bool register_complete_configuration(core::ConfigurationRegistry& registry) noexcept {
  return presentation::register_rgb_configuration(registry) ==
             core::ConfigurationRegistryStatus::ok &&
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
      case core::SettingId::indicator_brightness_level:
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
           "\"age_ms\":null,\"attention\":null,\"devices\":[],\"metrics\":[]}");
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
  health.last_success_ms = 900U;
  health.last_error = core::operation_error(core::OperationStatus::nack,
                                            core::OperationContext::measurement, 0x108U);
  health.consecutive_errors = 1U;
  CHECK(model.devices.push_back({.identity = identity, .health = health}));
  CHECK(model.canonical_metrics.push_back(temperature(23.5F, 950U)));

  Capture capture;
  CHECK_EQ(web::stream_station_json(&model, 1'050U, sink(capture)), web::WebStatusApiStatus::ok);
  CHECK(capture.body.find("\"state\":\"ready\",\"generation\":42") != std::string::npos);
  CHECK(capture.body.find("\"overall\":{\"available\":true,\"level\":\"fair\"") !=
        std::string::npos);
  CHECK(capture.body.find("\"action\":\"cool_room\"") != std::string::npos);
  CHECK(capture.body.find("Test \\\"Lab\\\"") != std::string::npos);
  CHECK(capture.body.find("Line\\nBreak") != std::string::npos);
  CHECK(capture.body.find("\"state\":\"degraded\"") != std::string::npos);
  CHECK(capture.body.find("\"status\":\"nack\"") != std::string::npos);
  CHECK(capture.body.find("\"id\":\"temperature\",\"value\":23.5,\"unit\":\"degC\"") !=
        std::string::npos);
  CHECK(capture.body.find("\"age_ms\":100") != std::string::npos);
  CHECK(capture.body.find("\"quality\":\"degraded\",\"reason\":"
                          "\"accuracy_not_guaranteed\"") != std::string::npos);
  CHECK(capture.chunk_count > 1U);
  CHECK_LE(capture.maximum_chunk, web::kWebJsonChunkBytes);
}

TEST_CASE("entity tags are fixed and compare without hidden compatibility parsing") {
  const web::WebEntityTag station = web::station_entity_tag(42U);
  const web::WebEntityTag trend = web::history_entity_tag(99U);
  const web::WebEntityTag configuration = web::configuration_entity_tag(7U);
  const web::WebEntityTag system = web::system_health_entity_tag(3U);
  CHECK_EQ(station.view(), "\"station-42\"");
  CHECK_EQ(trend.view(), "\"history-99\"");
  CHECK_EQ(configuration.view(), "\"config-7\"");
  CHECK_EQ(system.view(), "\"system-3\"");
  CHECK(web::entity_tag_matches("\"station-42\"", station));
  CHECK(web::entity_tag_matches("\"config-7\"", configuration));
  CHECK_FALSE(web::entity_tag_matches("W/\"station-42\"", station));
  CHECK_FALSE(web::entity_tag_matches("\"station-41\"", station));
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

TEST_CASE("platform diagnostics JSON is complete, bounded, and secret-free") {
  core::PlatformDiagnosticsSnapshot snapshot{};
  CHECK(snapshot.build.project.assign("enenra"));
  CHECK(snapshot.build.version.assign("0.1.0-dev"));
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
  };
  snapshot.features = {
      .sensor_driver_capacity = 5U,
      .sensor_station = true,
      .network = true,
      .trend_history = true,
      .web_status = true,
      .rgb_output = true,
      .ssd1306_output = false,
      .protected_storage = false,
  };

  Capture capture;
  CHECK_EQ(web::stream_platform_diagnostics_json(snapshot, sink(capture)),
           web::WebStatusApiStatus::ok);
  CHECK(capture.body.find("\"uptime_ms\":123456") != std::string::npos);
  CHECK(capture.body.find("\"version\":\"0.1.0-dev\"") != std::string::npos);
  CHECK(capture.body.find("\"reset\":{\"reason\":\"brownout\",\"code\":9}") != std::string::npos);
  CHECK(capture.body.find("\"headroom_status\":\"healthy\"") != std::string::npos);
  CHECK(capture.body.find("\"used_percent\":25") != std::string::npos);
  CHECK(capture.body.find("\"psram\":{\"present\":false") != std::string::npos);
  CHECK(capture.body.find("\"station_loop\":{\"available\":true") != std::string::npos);
  CHECK(capture.body.find("\"cycle_wall_share_percent\":6.67") != std::string::npos);
  CHECK(capture.body.find("\"station_task_stack\":{\"available\":true") != std::string::npos);
  CHECK(capture.body.find("\"minimum_free_bytes\":4096") != std::string::npos);
  CHECK(capture.body.find("\"sensor_driver_capacity\":5") != std::string::npos);
  CHECK(capture.body.find("passphrase") == std::string::npos);
  CHECK_LE(capture.maximum_chunk, web::kWebJsonChunkBytes);

  Capture rejecting;
  rejecting.accepted_chunks = 0U;
  CHECK_EQ(web::stream_platform_diagnostics_json(snapshot, sink(rejecting)),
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
  Capture capture;
  CHECK_EQ(web::stream_configuration_json(registry, &configuration, sink(capture)),
           web::WebConfigurationApiStatus::ok);
  CHECK(capture.body.find("\"state\":\"ready\",\"revision\":7") != std::string::npos);
  CHECK(capture.body.find("\"key\":\"indicator.brightness_level\"") != std::string::npos);
  CHECK(capture.body.find("\"options\":[\"off\",\"dim\",\"normal\",\"bright\"]") !=
        std::string::npos);
  CHECK(capture.body.find("\"active\":\"bright\",\"default\":\"bright\"") != std::string::npos);
  CHECK(capture.body.find("Home \\\"Lab\\\"") != std::string::npos);
  CHECK(capture.body.find("\"key\":\"network.station.passphrase\"") != std::string::npos);
  CHECK(capture.body.find("\"active\":null,\"default\":null,\"configured\":true") !=
        std::string::npos);
  CHECK(capture.body.find("not-returned") == std::string::npos);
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

  Capture capture;
  CHECK_EQ(web::stream_configuration_json(registry, &defaults, sink(capture)),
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
  Capture invalid;
  CHECK_EQ(web::stream_configuration_json(registry, &malformed, sink(invalid)),
           web::WebConfigurationApiStatus::invalid_snapshot);
  CHECK(invalid.body.empty());

  const core::ConfigurationSnapshot configuration = configured_snapshot(registry);
  Capture rejecting;
  rejecting.accepted_chunks = 0U;
  CHECK_EQ(web::stream_configuration_json(registry, &configuration, sink(rejecting)),
           web::WebConfigurationApiStatus::write_failed);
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

  std::string missing_remove_body = "{}";
  web::ParsedOwnerPasswordRequest remove{};
  CHECK_EQ(web::parse_owner_password_request(web::OwnerPasswordTransaction::remove,
                                             mutable_bytes(missing_remove_body), remove),
           web::OwnerPasswordParseStatus::ok);
  CHECK(remove.current_password.empty());
  CHECK(remove.new_password.empty());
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
  CHECK_EQ(parse(web::OwnerPasswordTransaction::remove,
                 R"({"current_password":"12345678","new_password":"abcdefgh"})"),
           web::OwnerPasswordParseStatus::invalid_schema);

  std::string oversized = "{\"new_password\":\"";
  oversized.append(auth::kMaximumOwnerPasswordBytes + 1U, 'a');
  oversized.append("\"}");
  CHECK_EQ(parse(web::OwnerPasswordTransaction::create, oversized),
           web::OwnerPasswordParseStatus::decoded_value_too_long);
}

TEST_CASE("owner password mutation guard enforces non-simple same-origin JSON") {
  const web::WebMutationMetadata valid{
      .post_method = true,
      .content_type = "application/json; charset=UTF-8",
      .request_header = "1",
      .host = "enenra-1234ab.local",
      .origin = "http://ENENRA-1234AB.local",
  };
  CHECK_EQ(web::validate_web_mutation(valid), web::WebMutationGuardStatus::ok);

  auto invalid = valid;
  invalid.post_method = false;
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

  std::string wrong_remove_body = R"({"current_password":"wrong-password"})";
  web::ParsedOwnerPasswordRequest wrong_remove{};
  CHECK_EQ(web::parse_owner_password_request(web::OwnerPasswordTransaction::remove,
                                             mutable_bytes(wrong_remove_body), wrong_remove),
           web::OwnerPasswordParseStatus::ok);
  CHECK_EQ(web::execute_owner_password_transaction(service, web::OwnerPasswordTransaction::remove,
                                                   wrong_remove, 500U)
               .status,
           web::OwnerPasswordHttpStatus::authentication_failed);
  CHECK_EQ(web::execute_owner_password_transaction(service, web::OwnerPasswordTransaction::remove,
                                                   wrong_remove, 600U)
               .status,
           web::OwnerPasswordHttpStatus::authentication_failed);
  CHECK_EQ(web::execute_owner_password_transaction(service, web::OwnerPasswordTransaction::remove,
                                                   wrong_remove, 700U)
               .status,
           web::OwnerPasswordHttpStatus::authentication_failed);
  const std::size_t derives_before_throttle = crypto.derive_calls;
  const web::OwnerPasswordHttpResult throttled = web::execute_owner_password_transaction(
      service, web::OwnerPasswordTransaction::remove, wrong_remove, 701U);
  CHECK_EQ(throttled.status, web::OwnerPasswordHttpStatus::too_many_requests);
  CHECK_EQ(throttled.retry_after_seconds, 1U);
  CHECK_EQ(crypto.derive_calls, derives_before_throttle);

  std::string remove_body = R"({"current_password":"second-password"})";
  web::ParsedOwnerPasswordRequest remove{};
  CHECK_EQ(web::parse_owner_password_request(web::OwnerPasswordTransaction::remove,
                                             mutable_bytes(remove_body), remove),
           web::OwnerPasswordParseStatus::ok);
  CHECK_EQ(web::execute_owner_password_transaction(service, web::OwnerPasswordTransaction::remove,
                                                   remove, 1'701U)
               .status,
           web::OwnerPasswordHttpStatus::ok);
  CHECK_EQ(auth::owner_credential_health(service.snapshot(1'701U)).authority,
           core::AuthenticationAuthorityState::open);

  const std::size_t scrubs_before = crypto.scrub_calls;
  service.scrub_plaintext(mutable_bytes(remove_body));
  CHECK_EQ(crypto.scrub_calls, scrubs_before + 1U);
  CHECK(std::all_of(remove_body.begin(), remove_body.end(),
                    [](const char value) { return value == '\0'; }));
}

TEST_CASE("history JSON streams all buckets with fixed metadata and explicit gaps") {
  history::TrendHistoryService service;
  CHECK_EQ(service.ingest(history_model(0U)), history::TrendHistoryStatus::ok);
  CHECK_EQ(service.ingest(history_model(history::kTrendBucketDurationMs, false)),
           history::TrendHistoryStatus::ok);
  for (std::size_t number = 2U; number < history::kTrendBucketCapacity; ++number) {
    const core::MonotonicTimeMs timestamp = number * history::kTrendBucketDurationMs;
    CHECK_EQ(service.ingest(history_model(timestamp)), history::TrendHistoryStatus::ok);
  }

  Capture capture;
  CHECK_EQ(web::stream_history_json(reader(service), sink(capture)), web::WebStatusApiStatus::ok);
  CHECK(capture.body.find("\"bucket_duration_ms\":300000") != std::string::npos);
  CHECK(capture.body.find("\"bucket_count\":288") != std::string::npos);
  CHECK(capture.body.find("\"wall_time\":null") != std::string::npos);
  CHECK(capture.body.find("\"id\":\"carbon_dioxide\",\"unit\":\"ppm\"") != std::string::npos);
  CHECK(capture.body.find("\"id\":\"atmospheric_pressure\",\"unit\":\"hPa\"") != std::string::npos);
  CHECK(capture.body.find("\"values\":[null,null,null,null,null,null,null]") != std::string::npos);
  CHECK(capture.body.find("\"mean\":20,\"min\":20,\"max\":20,\"count\":1") != std::string::npos);
  CHECK(capture.chunk_count > 100U);
  CHECK_LE(capture.maximum_chunk, web::kWebJsonChunkBytes);
}

TEST_CASE("history serializer propagates snapshot expiry and bounded sink failure") {
  struct ExpiringReader {
    history::TrendHistoryService service;
    std::size_t reads{};
  } expiring;
  CHECK_EQ(expiring.service.ingest(history_model(0U)), history::TrendHistoryStatus::ok);

  const auto expiring_snapshot = [](void* const context,
                                    history::TrendHistorySnapshot& output) noexcept {
    output = static_cast<ExpiringReader*>(context)->service.snapshot();
    return true;
  };
  const auto expiring_read = [](void* const context,
                                const history::TrendHistorySnapshot& snapshot_value,
                                const std::size_t offset, history::TrendBucket& output) noexcept {
    auto& state = *static_cast<ExpiringReader*>(context);
    ++state.reads;
    if (state.reads == 1U) {
      return history::TrendHistoryStatus::snapshot_expired;
    }
    return state.service.read_bucket(snapshot_value, offset, output);
  };
  Capture capture;
  CHECK_EQ(web::stream_history_json(
               {.context = &expiring, .snapshot = expiring_snapshot, .read_bucket = expiring_read},
               sink(capture)),
           web::WebStatusApiStatus::history_snapshot_expired);

  Capture rejecting;
  rejecting.accepted_chunks = 0U;
  CHECK_EQ(web::stream_station_json(nullptr, 0U, sink(rejecting)),
           web::WebStatusApiStatus::write_failed);
}
