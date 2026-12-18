#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <string_view>

#include "enenra/core/host_address.h"
#include "enenra/network/network_configuration.h"
#include "enenra/network/network_configuration_transaction.h"
#include "enenra/network/network_profile.h"
#include "enenra/network/network_runtime.h"
#include "enenra/network/network_transition.h"

namespace {

TEST_CASE("NET-005 SNTP starts once on usable IP and rearms only before the first reply") {
  using enenra::network::SntpFirstReply;
  using Action = SntpFirstReply::Action;
  using Link = enenra::network::NetworkStationState;
  using Sync = enenra::network::SntpSynchronizationState;
  SntpFirstReply window;
  CHECK_EQ(window.service(Link::connecting, Sync::synchronizing, 0), Action::none);
  CHECK_EQ(window.service(Link::connected, Sync::inactive, 100), Action::none);
  CHECK_EQ(window.service(Link::connected, Sync::synchronizing, 1000), Action::start);
  CHECK_EQ(window.service(Link::connected, Sync::synchronizing, 1500), Action::none);
  CHECK_EQ(window.service(Link::reconnect_wait, Sync::synchronizing, 2000), Action::none);
  CHECK_EQ(window.service(Link::connected, Sync::synchronizing, 3000), Action::none);
  CHECK_EQ(window.service(Link::connected, Sync::synchronizing, 62999), Action::none);
  CHECK_EQ(window.service(Link::connected, Sync::synchronizing, 63000), Action::timeout);
  CHECK_EQ(window.service(Link::connected, Sync::failed, 63001), Action::none);
  CHECK_EQ(window.service(Link::connected, Sync::synchronized, 64000), Action::none);
  CHECK_EQ(window.service(Link::reconnect_wait, Sync::synchronized, 65000), Action::none);
  CHECK_EQ(window.service(Link::connected, Sync::synchronized, 66000), Action::none);
  window = {};
  CHECK_EQ(window.service(Link::connected, Sync::synchronizing, 67000), Action::start);
}

TEST_CASE("TIME-002 checks the decoded SNTP era before writing and reports failed writes") {
  using enenra::network::apply_sntp_candidate;
  int writes = 0;
  auto write = [&](std::int64_t seconds, std::int64_t us) {
    ++writes;
    CHECK_EQ(seconds, 946'684'801);
    CHECK_EQ(us, 12);
    return true;
  };
  CHECK_FALSE(apply_sntp_candidate(946'684'799, 999'999, 1, write));
  CHECK_FALSE(apply_sntp_candidate(4'233'462'144, 0, 0, write));
  CHECK_FALSE(apply_sntp_candidate(4'233'462'143, 999'999, 1, write));
  CHECK_FALSE(apply_sntp_candidate(946'684'800, -1, 0, write));
  CHECK_FALSE(apply_sntp_candidate(946'684'800, 1'000'000, 0, write));
  CHECK_EQ(writes, 0);
  CHECK(apply_sntp_candidate(946'684'800, 999'999, 13, write));
  CHECK_FALSE(apply_sntp_candidate(4'233'462'143, 999'999, 0, [&](auto, auto) {
    ++writes;
    return false;
  }));
  CHECK_EQ(writes, 2);
}

using enenra::network::CandidateFailure;
using enenra::network::CandidateStartStatus;
using enenra::network::CaptiveAccessConfiguration;
using enenra::network::CaptiveNetworkTransition;
using enenra::network::CaptiveTransitionState;
using enenra::network::DeviceNetworkNames;
using enenra::network::INetworkEntropy;
using enenra::network::INetworkPlatform;
using enenra::network::IpAssignmentMode;
using enenra::network::Ipv4Address;
using enenra::network::NetworkConfigurationChange;
using enenra::network::NetworkConfigurationOperationState;
using enenra::network::NetworkConfigurationOperationStatus;
using enenra::network::NetworkConfigurationStartStatus;
using enenra::network::NetworkConfigurationStatus;
using enenra::network::NetworkConfigurationTransaction;
using enenra::network::NetworkPlatformDiagnostics;
using enenra::network::NetworkPlatformEvent;
using enenra::network::NetworkPlatformEventId;
using enenra::network::NetworkPlatformFailure;
using enenra::network::NetworkPlatformResult;
using enenra::network::NetworkPlatformStatus;
using enenra::network::NetworkProfileStatus;
using enenra::network::NetworkRuntime;
using enenra::network::NetworkRuntimeStatus;
using enenra::network::NetworkStationState;
using enenra::network::SntpServerName;
using enenra::network::SntpSourceTier;
using enenra::network::StationNetworkConfiguration;
using enenra::network::StationNetworkProfile;

using namespace enenra::core;

class FakeConfigurationStorage final : public IConfigurationStorage {
 public:
  [[nodiscard]] ConfigurationStorageReadResult read(
      const std::span<std::uint8_t> output) noexcept override {
    if (!present) {
      return {.status = ConfigurationStorageStatus::not_found};
    }
    if (size > output.size()) {
      return {.status = ConfigurationStorageStatus::capacity_exceeded, .size = size};
    }
    std::copy_n(bytes.begin(), size, output.begin());
    return {.status = ConfigurationStorageStatus::ok, .size = size};
  }

  [[nodiscard]] ConfigurationStorageResult write(
      const std::span<const std::uint8_t> input) noexcept override {
    ++write_count;
    if (fail_writes || input.size() > bytes.size()) {
      return {.status = ConfigurationStorageStatus::io_error};
    }
    std::copy(input.begin(), input.end(), bytes.begin());
    size = input.size();
    present = true;
    return {.status = ConfigurationStorageStatus::ok};
  }

  std::array<std::uint8_t, kConfigurationBlobCapacity> bytes{};
  std::size_t size{};
  std::size_t write_count{};
  bool present{};
  bool fail_writes{};
};

class NetworkConfigurationApplier final : public IConfigurationApplier {
 public:
  [[nodiscard]] bool apply(const ConfigurationSnapshot& snapshot) noexcept override {
    ++apply_count;
    if (fail_on_apply_count != 0U && apply_count == fail_on_apply_count) {
      return false;
    }
    return enenra::network::read_network_configuration(snapshot, applied) ==
           NetworkConfigurationStatus::ok;
  }

  StationNetworkConfiguration applied{};
  std::size_t apply_count{};
  std::size_t fail_on_apply_count{};
};

class FakeNetworkEntropy final : public INetworkEntropy {
 public:
  [[nodiscard]] bool random_u32(std::uint32_t& value) noexcept override {
    if (fail || position >= values.size()) {
      return false;
    }
    value = values[position++];
    return true;
  }

  std::array<std::uint32_t, 8> values{};
  std::size_t position{};
  bool fail{};
};

class FakeNetworkPlatform final : public INetworkPlatform {
 public:
  [[nodiscard]] NetworkPlatformResult initialize(
      const DeviceNetworkNames& value) noexcept override {
    ++initialize_count;
    names = value;
    return command_result;
  }

  [[nodiscard]] NetworkPlatformResult start_captive(
      const CaptiveAccessConfiguration& value) noexcept override {
    ++start_captive_count;
    station_stops_at_captive_start = stop_station_count;
    captive = value;
    return captive_start_result.succeeded() ? command_result : captive_start_result;
  }

  [[nodiscard]] NetworkPlatformResult stop_captive() noexcept override {
    ++stop_captive_count;
    return command_result;
  }

  [[nodiscard]] NetworkPlatformResult start_station(const StationNetworkConfiguration& value,
                                                    const bool keep,
                                                    const std::uint32_t attempt) noexcept override {
    ++start_station_count;
    if (waiting_for_station_stop) {
      return {.status = NetworkPlatformStatus::waiting_for_station_stop};
    }
    station_attempt = attempt;
    station = value;
    keep_captive = keep;
    if (fail_next_start_station) {
      fail_next_start_station = false;
      return next_start_station_result;
    }
    return command_result;
  }

  [[nodiscard]] NetworkPlatformResult stop_station() noexcept override {
    ++stop_station_count;
    return command_result;
  }

  [[nodiscard]] NetworkPlatformResult connect_station() noexcept override {
    ++connect_station_count;
    return command_result;
  }

  [[nodiscard]] bool poll_event(NetworkPlatformEvent& event) noexcept override {
    if (event_read == event_count) {
      return false;
    }
    event = events[event_read++];
    return true;
  }

  [[nodiscard]] NetworkPlatformDiagnostics diagnostics() const noexcept override {
    return {.dropped_event_count = dropped_event_count};
  }

  void push_event(NetworkPlatformEvent event) {
    if (event_count < events.size()) {
      event.station_attempt = station_attempt;
      events[event_count++] = event;
    }
  }

  std::array<NetworkPlatformEvent, 16> events{};
  std::size_t event_count{};
  std::size_t event_read{};
  DeviceNetworkNames names{};
  CaptiveAccessConfiguration captive{};
  StationNetworkConfiguration station{};
  NetworkPlatformResult command_result{};
  NetworkPlatformResult captive_start_result{};
  NetworkPlatformResult next_start_station_result{};
  std::size_t initialize_count{};
  std::size_t start_captive_count{};
  std::size_t stop_captive_count{};
  std::size_t start_station_count{};
  std::size_t stop_station_count{};
  std::size_t station_stops_at_captive_start{};
  std::size_t connect_station_count{};
  std::uint32_t dropped_event_count{};
  std::uint32_t station_attempt{};
  bool fail_next_start_station{};
  bool waiting_for_station_stop{};
  bool keep_captive{};
};

[[nodiscard]] StationNetworkProfile valid_static_profile() {
  StationNetworkProfile profile{};
  profile.assignment = IpAssignmentMode::static_ipv4;
  profile.static_ipv4.address = Ipv4Address::from_octets(192, 168, 10, 42);
  profile.static_ipv4.prefix_length = 24;
  profile.static_ipv4.gateway = {
      .value = Ipv4Address::from_octets(192, 168, 10, 1),
      .present = true,
  };
  static_cast<void>(
      profile.static_ipv4.dns_servers.push_back(Ipv4Address::from_octets(192, 168, 10, 1)));
  return profile;
}

[[nodiscard]] StationNetworkConfiguration configured_station(
    const std::string_view ssid = "lab", const std::string_view passphrase = "test-password") {
  StationNetworkConfiguration configuration{};
  static_cast<void>(configuration.credentials.ssid.assign(ssid));
  static_cast<void>(configuration.credentials.passphrase.assign(passphrase));
  return configuration;
}

[[nodiscard]] SntpServerName sntp_name(const std::string_view text) {
  SntpServerName output{};
  static_cast<void>(output.assign(text));
  return output;
}

[[nodiscard]] std::span<const std::uint8_t> text_bytes(const std::string_view text) {
  return {reinterpret_cast<const std::uint8_t*>(text.data()), text.size()};
}

[[nodiscard]] bool initialize_network_configuration(ConfigurationRegistry& registry,
                                                    ConfigurationService& service) {
  return enenra::network::register_network_configuration(registry) ==
             ConfigurationRegistryStatus::ok &&
         service.initialize() == ConfigurationInitializeStatus::ready_defaults_persisted;
}

[[nodiscard]] bool apply_credentials(ConfigurationService& service,
                                     const StationNetworkConfiguration& configuration) {
  const std::array updates{
      SettingUpdate{.id = SettingId::network_station_ssid,
                    .value = text_bytes(configuration.credentials.ssid.view())},
      SettingUpdate{.id = SettingId::network_station_passphrase,
                    .value = text_bytes(configuration.credentials.passphrase.view())},
  };
  return service.update(updates) == ConfigurationTransactionStatus::applied;
}

[[nodiscard]] std::array<char, enenra::network::kMaximumSntpServerLength> maximum_sntp_name() {
  std::array<char, enenra::network::kMaximumSntpServerLength> result{};
  std::size_t position{};
  for (const std::size_t label_size : std::array<std::size_t, 4>{63U, 63U, 63U, 61U}) {
    std::fill_n(result.begin() + position, label_size, 'a');
    position += label_size;
    if (position < result.size()) {
      result[position++] = '.';
    }
  }
  return result;
}

}  // namespace

TEST_CASE("network configuration defaults are unconfigured DHCP with redacted secret") {
  ConfigurationRegistry registry;
  CHECK_EQ(enenra::network::register_network_configuration(registry),
           ConfigurationRegistryStatus::ok);
  CHECK_EQ(registry.descriptors().size(), 4U);

  ConfigurationSnapshot defaults;
  CHECK_EQ(registry.defaults(defaults), ConfigurationValidationStatus::ok);
  CHECK_EQ(registry.validate(defaults), ConfigurationValidationStatus::ok);
  StationNetworkConfiguration decoded;
  CHECK_EQ(enenra::network::read_network_configuration(defaults, decoded),
           NetworkConfigurationStatus::ok);
  CHECK_FALSE(decoded.credentials.configured());
  CHECK_FALSE(decoded.credentials.hidden);
  CHECK_EQ(decoded.profile.assignment, IpAssignmentMode::dhcp);
  CHECK(decoded.profile.explicit_sntp_servers.empty());

  const ConfigurationClientReadResult secret =
      read_configuration_for_client(registry, defaults, SettingId::network_station_passphrase);
  CHECK_EQ(secret.status, ConfigurationClientReadStatus::secret_unconfigured);
  CHECK(secret.value.empty());
}

TEST_CASE("complete station credentials and profile transact and reload as one generation") {
  ConfigurationRegistry registry;
  CHECK_EQ(enenra::network::register_network_configuration(registry),
           ConfigurationRegistryStatus::ok);
  FakeConfigurationStorage storage;
  ConfigurationRepository repository(registry, storage);
  NetworkConfigurationApplier applier;
  ConfigurationService service(registry, repository, applier);
  CHECK_EQ(service.initialize(), ConfigurationInitializeStatus::ready_defaults_persisted);

  StationNetworkProfile profile = valid_static_profile();
  static_cast<void>(profile.explicit_sntp_servers.push_back(sntp_name("time.example.local")));
  std::array<std::uint8_t, enenra::network::kMaximumEncodedStationProfileSize> encoded_profile{};
  std::size_t encoded_size{};
  CHECK_EQ(enenra::network::encode_station_network_profile(profile, encoded_profile, encoded_size),
           NetworkConfigurationStatus::ok);
  const std::string_view ssid = "Enenra lab";
  const std::string_view passphrase = "correct horse battery staple";
  constexpr std::array<std::uint8_t, 1> hidden{1U};
  const std::array updates{
      SettingUpdate{.id = SettingId::network_station_ssid, .value = text_bytes(ssid)},
      SettingUpdate{.id = SettingId::network_station_passphrase, .value = text_bytes(passphrase)},
      SettingUpdate{.id = SettingId::network_station_hidden, .value = hidden},
      SettingUpdate{.id = SettingId::network_station_profile,
                    .value = std::span<const std::uint8_t>{encoded_profile.data(), encoded_size}},
  };
  CHECK_EQ(service.update(updates), ConfigurationTransactionStatus::applied);
  CHECK_EQ(service.current()->generation, 2U);
  CHECK_EQ(applier.applied.credentials.ssid.view(), ssid);
  CHECK_EQ(applier.applied.credentials.passphrase.view(), passphrase);
  CHECK(applier.applied.credentials.hidden);
  CHECK_EQ(applier.applied.profile.static_ipv4.address, Ipv4Address::from_octets(192, 168, 10, 42));

  const ConfigurationClientReadResult public_ssid =
      read_configuration_for_client(registry, *service.current(), SettingId::network_station_ssid);
  const ConfigurationClientReadResult public_secret = read_configuration_for_client(
      registry, *service.current(), SettingId::network_station_passphrase);
  CHECK_EQ(public_ssid.status, ConfigurationClientReadStatus::value);
  CHECK_EQ(std::string_view{reinterpret_cast<const char*>(public_ssid.value.data()),
                            public_ssid.value.size()},
           ssid);
  CHECK_EQ(public_secret.status, ConfigurationClientReadStatus::secret_configured);
  CHECK(public_secret.value.empty());

  ConfigurationRepository reloaded_repository(registry, storage);
  NetworkConfigurationApplier reloaded_applier;
  ConfigurationService reloaded(registry, reloaded_repository, reloaded_applier);
  CHECK_EQ(reloaded.initialize(), ConfigurationInitializeStatus::ready_stored);
  CHECK_EQ(reloaded.current()->generation, 2U);
  CHECK_EQ(reloaded_applier.applied.credentials.passphrase.view(), passphrase);
}

TEST_CASE("partial invalid and malformed UTF-8 credentials never reach an applier") {
  ConfigurationRegistry registry;
  CHECK_EQ(enenra::network::register_network_configuration(registry),
           ConfigurationRegistryStatus::ok);
  FakeConfigurationStorage storage;
  ConfigurationRepository repository(registry, storage);
  NetworkConfigurationApplier applier;
  ConfigurationService service(registry, repository, applier);
  CHECK_EQ(service.initialize(), ConfigurationInitializeStatus::ready_defaults_persisted);
  CHECK_EQ(applier.apply_count, 1U);

  const std::string_view ssid = "network";
  const SettingUpdate partial{.id = SettingId::network_station_ssid, .value = text_bytes(ssid)};
  CHECK_EQ(service.update({&partial, 1U}), ConfigurationTransactionStatus::invalid_update);
  constexpr std::array<std::uint8_t, 2> malformed_utf8{0xC0U, 0xAFU};
  const SettingUpdate malformed{.id = SettingId::network_station_ssid, .value = malformed_utf8};
  CHECK_EQ(service.update({&malformed, 1U}), ConfigurationTransactionStatus::invalid_update);
  const std::string_view short_passphrase = "short";
  const std::array short_credentials{
      SettingUpdate{.id = SettingId::network_station_ssid, .value = text_bytes(ssid)},
      SettingUpdate{.id = SettingId::network_station_passphrase,
                    .value = text_bytes(short_passphrase)},
  };
  CHECK_EQ(service.update(short_credentials), ConfigurationTransactionStatus::invalid_update);
  constexpr std::array<std::uint8_t, 1> hidden{1U};
  const SettingUpdate hidden_without_credentials{
      .id = SettingId::network_station_hidden,
      .value = hidden,
  };
  CHECK_EQ(service.update({&hidden_without_credentials, 1U}),
           ConfigurationTransactionStatus::invalid_update);
  CHECK_EQ(applier.apply_count, 1U);
  CHECK_EQ(storage.write_count, 1U);
}

TEST_CASE("a variable network generation rolls back after persistence failure") {
  ConfigurationRegistry registry;
  CHECK_EQ(enenra::network::register_network_configuration(registry),
           ConfigurationRegistryStatus::ok);
  FakeConfigurationStorage storage;
  ConfigurationRepository repository(registry, storage);
  NetworkConfigurationApplier applier;
  ConfigurationService service(registry, repository, applier);
  CHECK_EQ(service.initialize(), ConfigurationInitializeStatus::ready_defaults_persisted);

  const std::string_view initial_ssid = "initial network";
  const std::string_view initial_passphrase = "initial password";
  const std::array initial_updates{
      SettingUpdate{.id = SettingId::network_station_ssid, .value = text_bytes(initial_ssid)},
      SettingUpdate{.id = SettingId::network_station_passphrase,
                    .value = text_bytes(initial_passphrase)},
  };
  CHECK_EQ(service.update(initial_updates), ConfigurationTransactionStatus::applied);
  CHECK_EQ(applier.applied.credentials.ssid.view(), initial_ssid);

  storage.fail_writes = true;
  const std::string_view replacement_ssid = "replacement network";
  const SettingUpdate replacement{.id = SettingId::network_station_ssid,
                                  .value = text_bytes(replacement_ssid)};
  CHECK_EQ(service.update({&replacement, 1U}),
           ConfigurationTransactionStatus::persistence_failed_rolled_back);
  CHECK_EQ(applier.applied.credentials.ssid.view(), initial_ssid);
  CHECK_EQ(service.current()->generation, 2U);
}

TEST_CASE("a failed configuration read blocks the network trial before radio work") {
  ConfigurationRegistry registry;
  CHECK_EQ(enenra::network::register_network_configuration(registry),
           ConfigurationRegistryStatus::ok);
  FakeConfigurationStorage storage;
  storage.present = true;
  storage.size = storage.bytes.size() + 1U;
  ConfigurationRepository repository(registry, storage);
  NetworkConfigurationApplier applier;
  ConfigurationService configuration(registry, repository, applier);
  CHECK_EQ(configuration.initialize(), ConfigurationInitializeStatus::ready_safe_defaults);

  FakeNetworkPlatform platform;
  FakeNetworkEntropy entropy;
  entropy.values[0] = 42U;
  NetworkRuntime runtime(platform, entropy);
  CHECK_EQ(runtime.initialize({}, 0x010203U).status, NetworkRuntimeStatus::ok);
  NetworkConfigurationTransaction transaction(runtime, configuration);
  const auto candidate = configured_station("replacement", "replacement-password");
  CHECK_EQ(transaction.start(candidate, {.expected_generation = 0U, .now_ms = 1'000U}).status,
           enenra::network::NetworkConfigurationStartStatus::configuration_unavailable);
  CHECK_EQ(platform.start_station_count, 0U);
  CHECK_EQ(storage.write_count, 0U);
}

TEST_CASE("network transaction rejects invalid stale and concurrent starts before persistence") {
  ConfigurationRegistry registry;
  FakeConfigurationStorage storage;
  ConfigurationRepository repository(registry, storage);
  NetworkConfigurationApplier applier;
  ConfigurationService configuration(registry, repository, applier);
  CHECK(initialize_network_configuration(registry, configuration));

  FakeNetworkPlatform platform;
  FakeNetworkEntropy entropy;
  entropy.values[0] = 42U;
  NetworkRuntime runtime(platform, entropy);
  CHECK_EQ(runtime.initialize({}, 0x010203U).status, NetworkRuntimeStatus::ok);
  NetworkConfigurationTransaction transaction(runtime, configuration);
  CHECK(sizeof(NetworkConfigurationTransaction) <= 1'024U);

  StationNetworkConfiguration invalid{};
  static_cast<void>(invalid.credentials.ssid.assign("incomplete"));
  CHECK_EQ(transaction.start(invalid, {.expected_generation = 1U, .now_ms = 1'000U}).status,
           NetworkConfigurationStartStatus::invalid_candidate);
  CHECK_EQ(
      transaction.start(configured_station(), {.expected_generation = 2U, .now_ms = 1'000U}).status,
      NetworkConfigurationStartStatus::stale_generation);
  CHECK_EQ(platform.start_station_count, 0U);
  CHECK_EQ(storage.write_count, 1U);

  const auto started =
      transaction.start(configured_station(), {.expected_generation = 1U, .now_ms = 1'000U});
  CHECK(started.started());
  CHECK_EQ(started.operation_id, 1U);
  CHECK_EQ(transaction.snapshot().state, NetworkConfigurationOperationState::trial);
  CHECK_EQ(
      transaction.start(configured_station("other"), {.expected_generation = 1U, .now_ms = 1'001U})
          .status,
      NetworkConfigurationStartStatus::busy);
  CHECK_EQ(platform.start_station_count, 1U);
  CHECK_EQ(storage.write_count, 1U);
}

TEST_CASE(
    "network transaction reports an immediate runtime rejection without starting an operation") {
  ConfigurationRegistry registry;
  FakeConfigurationStorage storage;
  ConfigurationRepository repository(registry, storage);
  NetworkConfigurationApplier applier;
  ConfigurationService configuration(registry, repository, applier);
  CHECK(initialize_network_configuration(registry, configuration));

  FakeNetworkPlatform platform;
  FakeNetworkEntropy entropy;
  entropy.values[0] = 42U;
  NetworkRuntime runtime(platform, entropy);
  CHECK_EQ(runtime.initialize({}, 0x010203U).status, NetworkRuntimeStatus::ok);
  platform.fail_next_start_station = true;
  platform.next_start_station_result = {
      .status = NetworkPlatformStatus::command_failed,
      .detail = 0xCAFEU,
  };
  NetworkConfigurationTransaction transaction(runtime, configuration);

  const auto result =
      transaction.start(configured_station(), {.expected_generation = 1U, .now_ms = 1'000U});
  CHECK_EQ(result.status, NetworkConfigurationStartStatus::runtime_rejected);
  CHECK_EQ(result.runtime_status, NetworkRuntimeStatus::platform_error);
  CHECK_EQ(result.platform_failure, NetworkPlatformFailure::platform_error);
  CHECK_EQ(result.detail, 0xCAFEU);
  CHECK_EQ(result.operation_id, 0U);
  CHECK_EQ(transaction.snapshot().state, NetworkConfigurationOperationState::idle);
  CHECK_EQ(runtime.snapshot().captive_state, CaptiveTransitionState::captive_available);
  CHECK_EQ(storage.write_count, 1U);
}

TEST_CASE("an unconfigured IP and time profile commits without a station trial") {
  ConfigurationRegistry registry;
  FakeConfigurationStorage storage;
  ConfigurationRepository repository(registry, storage);
  NetworkConfigurationApplier applier;
  ConfigurationService configuration(registry, repository, applier);
  CHECK(initialize_network_configuration(registry, configuration));

  FakeNetworkPlatform platform;
  FakeNetworkEntropy entropy;
  entropy.values[0] = 42U;
  NetworkRuntime runtime(platform, entropy);
  CHECK_EQ(runtime.initialize({}, 0x010203U).status, NetworkRuntimeStatus::ok);
  NetworkConfigurationTransaction transaction(runtime, configuration);
  StationNetworkConfiguration candidate{};
  candidate.profile = valid_static_profile();

  const auto started = transaction.start(
      candidate,
      {.expected_generation = 1U, .now_ms = 1'000U, .change = NetworkConfigurationChange::profile});
  CHECK(started.started());
  CHECK_EQ(transaction.snapshot().state, NetworkConfigurationOperationState::committing);
  CHECK_EQ(platform.start_station_count, 0U);

  transaction.service(1'001U);
  CHECK_EQ(transaction.snapshot().state, NetworkConfigurationOperationState::succeeded);
  CHECK_EQ(transaction.snapshot().status, NetworkConfigurationOperationStatus::succeeded);
  CHECK_EQ(configuration.current()->generation, 2U);
  CHECK_EQ(runtime.snapshot().captive_state, CaptiveTransitionState::captive_available);

  StationNetworkConfiguration committed{};
  CHECK_EQ(enenra::network::read_network_configuration(*configuration.current(), committed),
           NetworkConfigurationStatus::ok);
  CHECK_FALSE(committed.credentials.configured());
  CHECK_EQ(committed.profile.assignment, IpAssignmentMode::static_ipv4);
}

TEST_CASE("network transaction retains the generation after rejection and timeout") {
  ConfigurationRegistry registry;
  FakeConfigurationStorage storage;
  ConfigurationRepository repository(registry, storage);
  NetworkConfigurationApplier applier;
  ConfigurationService configuration(registry, repository, applier);
  CHECK(initialize_network_configuration(registry, configuration));

  FakeNetworkPlatform platform;
  FakeNetworkEntropy entropy;
  entropy.values[0] = 42U;
  NetworkRuntime runtime(platform, entropy);
  CHECK_EQ(runtime.initialize({}, 0x010203U).status, NetworkRuntimeStatus::ok);
  NetworkConfigurationTransaction transaction(runtime, configuration);
  CHECK(transaction.start(configured_station(), {.expected_generation = 1U, .now_ms = 1'000U})
            .started());

  platform.push_event({.id = NetworkPlatformEventId::station_disconnected,
                       .failure = NetworkPlatformFailure::authentication_rejected,
                       .detail = 202U});
  runtime.service(2'000U);
  transaction.service(2'000U);
  CHECK_EQ(transaction.snapshot().state, NetworkConfigurationOperationState::failed);
  CHECK_EQ(transaction.snapshot().status, NetworkConfigurationOperationStatus::trial_failed);
  CHECK_EQ(transaction.snapshot().platform_failure,
           NetworkPlatformFailure::authentication_rejected);
  CHECK_EQ(transaction.snapshot().detail, 202U);
  CHECK_EQ(configuration.current()->generation, 1U);
  CHECK_EQ(storage.write_count, 1U);

  CHECK(transaction.start(configured_station(), {.expected_generation = 1U, .now_ms = 10'000U})
            .started());
  runtime.service(40'000U);
  transaction.service(40'000U);
  CHECK_EQ(transaction.snapshot().state, NetworkConfigurationOperationState::failed);
  CHECK_EQ(transaction.snapshot().status, NetworkConfigurationOperationStatus::trial_failed);
  CHECK_EQ(transaction.snapshot().platform_failure, NetworkPlatformFailure::timed_out);
  CHECK_EQ(configuration.current()->generation, 1U);
  CHECK_EQ(storage.write_count, 1U);
}

TEST_CASE("usable IP commits exactly one complete network generation before handover") {
  ConfigurationRegistry registry;
  FakeConfigurationStorage storage;
  ConfigurationRepository repository(registry, storage);
  NetworkConfigurationApplier applier;
  ConfigurationService configuration(registry, repository, applier);
  CHECK(initialize_network_configuration(registry, configuration));

  FakeNetworkPlatform platform;
  FakeNetworkEntropy entropy;
  entropy.values[0] = 42U;
  NetworkRuntime runtime(platform, entropy);
  CHECK_EQ(runtime.initialize({}, 0x010203U).status, NetworkRuntimeStatus::ok);
  NetworkConfigurationTransaction transaction(runtime, configuration);
  StationNetworkConfiguration candidate = configured_station("new-network", "new-network-password");
  candidate.credentials.hidden = true;
  candidate.profile = valid_static_profile();
  CHECK(transaction.start(candidate, {.expected_generation = 1U, .now_ms = 1'000U}).started());

  platform.push_event({.id = NetworkPlatformEventId::station_usable_ip});
  runtime.service(2'000U);
  transaction.service(2'000U);
  CHECK_EQ(transaction.snapshot().state, NetworkConfigurationOperationState::committing);
  CHECK_EQ(configuration.current()->generation, 1U);
  CHECK_EQ(storage.write_count, 1U);

  transaction.service(2'100U);
  CHECK_EQ(transaction.snapshot().state, NetworkConfigurationOperationState::succeeded);
  CHECK_EQ(transaction.snapshot().status, NetworkConfigurationOperationStatus::succeeded);
  CHECK_EQ(transaction.snapshot().resulting_generation, 2U);
  CHECK(transaction.snapshot().configuration_status_available);
  CHECK_EQ(transaction.snapshot().configuration_status, ConfigurationTransactionStatus::applied);
  CHECK_EQ(configuration.current()->generation, 2U);
  CHECK_EQ(storage.write_count, 2U);
  CHECK_EQ(runtime.snapshot().captive_state, CaptiveTransitionState::successful_handover);

  StationNetworkConfiguration committed;
  CHECK_EQ(enenra::network::read_network_configuration(*configuration.current(), committed),
           NetworkConfigurationStatus::ok);
  CHECK_EQ(committed.credentials.ssid.view(), std::string_view{"new-network"});
  CHECK_EQ(committed.credentials.passphrase.view(), std::string_view{"new-network-password"});
  CHECK(committed.credentials.hidden);
  CHECK_EQ(committed.profile.assignment, IpAssignmentMode::static_ipv4);

  transaction.service(10'000U);
  CHECK_EQ(storage.write_count, 2U);
}

TEST_CASE("only the candidate's timely IP can persist a replacement for the same SSID") {
  ConfigurationRegistry registry;
  FakeConfigurationStorage storage;
  ConfigurationRepository repository(registry, storage);
  NetworkConfigurationApplier applier;
  ConfigurationService configuration(registry, repository, applier);
  CHECK(initialize_network_configuration(registry, configuration));
  const auto accepted = configured_station("same-network", "accepted-password");
  CHECK(apply_credentials(configuration, accepted));
  FakeNetworkPlatform platform;
  FakeNetworkEntropy entropy;
  NetworkRuntime runtime(platform, entropy);
  CHECK(runtime.initialize(accepted, 0x010203U).succeeded());
  NetworkConfigurationTransaction transaction(runtime, configuration);
  const auto candidate = configured_station("same-network", "replacement-password");
  const auto generation = configuration.current()->generation;
  const auto writes = storage.write_count;
  // Same millisecond as the new request: the observation time alone cannot identify a profile.
  platform.push_event({.id = NetworkPlatformEventId::station_usable_ip, .observed_ms = 1'000U});
  CHECK(transaction.start(candidate, {.expected_generation = generation, .now_ms = 1'000U})
            .started());
  runtime.service(1'050U);
  transaction.service(1'050U);
  CHECK_EQ(transaction.snapshot().state, NetworkConfigurationOperationState::trial);
  CHECK_EQ(runtime.snapshot().station_state, NetworkStationState::connecting);
  bool should_commit = false;
  MonotonicTimeMs observed_ms{};
  SUBCASE("candidate IP observed one millisecond before expiry but drained late") {
    observed_ms = 30'999U;
    should_commit = true;
  }
  SUBCASE("candidate IP observed at expiry") { observed_ms = 31'000U; }
  SUBCASE("candidate IP observed after expiry") { observed_ms = 31'050U; }
  platform.push_event(
      {.id = NetworkPlatformEventId::station_usable_ip, .observed_ms = observed_ms});
  runtime.service(31'050U);
  transaction.service(31'050U);
  transaction.service(31'100U);
  transaction.service(31'150U);
  CHECK_EQ(transaction.snapshot().state, should_commit
                                             ? NetworkConfigurationOperationState::succeeded
                                             : NetworkConfigurationOperationState::failed);
  CHECK_EQ(configuration.current()->generation, generation + (should_commit ? 1U : 0U));
  CHECK_EQ(storage.write_count, writes + (should_commit ? 1U : 0U));
  StationNetworkConfiguration stored{};
  CHECK_EQ(enenra::network::read_network_configuration(*configuration.current(), stored),
           NetworkConfigurationStatus::ok);
  CHECK_EQ(stored.credentials.passphrase.view(),
           (should_commit ? candidate : accepted).credentials.passphrase.view());
  CHECK_EQ(platform.station.credentials.passphrase.view(), stored.credentials.passphrase.view());
  CHECK_EQ(platform.start_captive_count, 0U);
  if (!should_commit) {
    CHECK_EQ(runtime.snapshot().last_failure, NetworkPlatformFailure::timed_out);
  }
}

TEST_CASE("profile replacement waits for the old station to stop while captive stays available") {
  FakeNetworkPlatform platform;
  FakeNetworkEntropy entropy;
  NetworkRuntime runtime(platform, entropy);
  const auto accepted = configured_station("same-network", "accepted-password");
  const auto candidate = configured_station("same-network", "replacement-password");
  CHECK(runtime.initialize(accepted, 0x010203U).succeeded());
  CHECK(runtime.activate_captive(100U).succeeded());
  platform.waiting_for_station_stop = true;
  CHECK(runtime.begin_candidate(candidate, 1'000U).succeeded());
  platform.push_event({.id = NetworkPlatformEventId::station_disconnected,
                       .failure = NetworkPlatformFailure::authentication_rejected,
                       .observed_ms = 1'100U});
  platform.push_event({.id = NetworkPlatformEventId::station_usable_ip, .observed_ms = 1'100U});
  platform.push_event({.id = NetworkPlatformEventId::captive_client_joined});
  runtime.service(1'150U);
  CHECK_EQ(runtime.snapshot().captive_state, CaptiveTransitionState::candidate_connecting);
  CHECK(runtime.diagnostics().station_configured);
  CHECK_FALSE(runtime.diagnostics().configured_station_offline());
  CHECK_EQ(runtime.snapshot().captive_client_count, 1U);
  CHECK_EQ(platform.station.credentials.passphrase.view(), accepted.credentials.passphrase.view());

  SUBCASE("a delayed stop still permits a fresh candidate association") {
    platform.waiting_for_station_stop = false;
    runtime.service(1'200U);
    CHECK_EQ(platform.station.credentials.passphrase.view(),
             candidate.credentials.passphrase.view());
    CHECK_FALSE(runtime.snapshot().candidate_ready_to_commit);
    platform.push_event({.id = NetworkPlatformEventId::station_usable_ip, .observed_ms = 1'300U});
    runtime.service(1'350U);
    CHECK(runtime.snapshot().candidate_ready_to_commit);
    CHECK(runtime.complete_candidate(true, 1'350U).succeeded());
    CHECK_EQ(runtime.snapshot().captive_state, CaptiveTransitionState::successful_handover);
  }
  SUBCASE("a stop completed after timeout resumes only the accepted profile") {
    runtime.service(31'000U);
    CHECK_EQ(runtime.snapshot().last_failure, NetworkPlatformFailure::timed_out);
    platform.waiting_for_station_stop = false;
    runtime.service(31'050U);
    CHECK_EQ(runtime.snapshot().captive_state, CaptiveTransitionState::captive_available);
    CHECK_EQ(platform.station.credentials.passphrase.view(),
             accepted.credentials.passphrase.view());
  }
  SUBCASE("a deferred command failure restores the accepted profile") {
    platform.waiting_for_station_stop = false;
    platform.fail_next_start_station = true;
    platform.next_start_station_result = {.status = NetworkPlatformStatus::command_failed,
                                          .detail = 7U};
    runtime.service(1'200U);
    CHECK_EQ(runtime.snapshot().last_failure, NetworkPlatformFailure::platform_error);
    CHECK_EQ(runtime.snapshot().last_platform_detail, 7U);
    CHECK_EQ(runtime.snapshot().captive_state, CaptiveTransitionState::captive_available);
    CHECK_EQ(platform.station.credentials.passphrase.view(),
             accepted.credentials.passphrase.view());
  }
  CHECK_EQ(platform.connect_station_count, 0U);
  CHECK_EQ(platform.stop_captive_count, 0U);
}

TEST_CASE("LAN-origin candidate commits without starting a captive handover") {
  ConfigurationRegistry registry;
  FakeConfigurationStorage storage;
  ConfigurationRepository repository(registry, storage);
  NetworkConfigurationApplier applier;
  ConfigurationService configuration(registry, repository, applier);
  CHECK(initialize_network_configuration(registry, configuration));
  const StationNetworkConfiguration accepted = configured_station("accepted", "accepted-password");
  CHECK(apply_credentials(configuration, accepted));

  StationNetworkConfiguration active{};
  CHECK_EQ(enenra::network::read_network_configuration(*configuration.current(), active),
           NetworkConfigurationStatus::ok);
  FakeNetworkPlatform platform;
  FakeNetworkEntropy entropy;
  NetworkRuntime runtime(platform, entropy);
  CHECK_EQ(runtime.initialize(active, 0x010203U).status, NetworkRuntimeStatus::ok);
  NetworkConfigurationTransaction transaction(runtime, configuration);
  const StationNetworkConfiguration candidate =
      configured_station("replacement", "replacement-password");
  CHECK(transaction
            .start(candidate,
                   {.expected_generation = configuration.current()->generation, .now_ms = 1'000U})
            .started());
  CHECK_FALSE(platform.keep_captive);
  CHECK_EQ(platform.start_captive_count, 0U);

  platform.push_event({.id = NetworkPlatformEventId::station_usable_ip});
  runtime.service(2'000U);
  transaction.service(2'000U);
  transaction.service(2'100U);

  CHECK_EQ(transaction.snapshot().state, NetworkConfigurationOperationState::succeeded);
  CHECK_EQ(runtime.snapshot().captive_state, CaptiveTransitionState::inactive);
  CHECK_EQ(runtime.snapshot().next_action_ms, std::numeric_limits<MonotonicTimeMs>::max());
  CHECK_EQ(platform.stop_captive_count, 0U);
  CHECK_EQ(platform.start_captive_count, 0U);
}

TEST_CASE("persistence failure restores the previously accepted profile and generation") {
  ConfigurationRegistry registry;
  FakeConfigurationStorage storage;
  ConfigurationRepository repository(registry, storage);
  NetworkConfigurationApplier applier;
  ConfigurationService configuration(registry, repository, applier);
  CHECK(initialize_network_configuration(registry, configuration));
  const StationNetworkConfiguration accepted = configured_station("accepted", "accepted-password");
  CHECK(apply_credentials(configuration, accepted));

  StationNetworkConfiguration active;
  CHECK_EQ(enenra::network::read_network_configuration(*configuration.current(), active),
           NetworkConfigurationStatus::ok);
  FakeNetworkPlatform platform;
  FakeNetworkEntropy entropy;
  entropy.values[0] = 42U;
  NetworkRuntime runtime(platform, entropy);
  CHECK_EQ(runtime.initialize(active, 0x010203U).status, NetworkRuntimeStatus::ok);
  CHECK_EQ(runtime.activate_captive(100U).status, NetworkRuntimeStatus::ok);
  NetworkConfigurationTransaction transaction(runtime, configuration);
  CHECK(transaction
            .start(configured_station("replacement", "replacement-password"),
                   {.expected_generation = 2U, .now_ms = 1'000U})
            .started());
  storage.fail_writes = true;
  platform.push_event({.id = NetworkPlatformEventId::station_usable_ip});
  runtime.service(2'000U);
  transaction.service(2'000U);
  transaction.service(2'100U);

  CHECK_EQ(transaction.snapshot().state, NetworkConfigurationOperationState::failed);
  CHECK_EQ(transaction.snapshot().status,
           NetworkConfigurationOperationStatus::persistence_failed_rolled_back);
  CHECK_EQ(transaction.snapshot().configuration_status,
           ConfigurationTransactionStatus::persistence_failed_rolled_back);
  CHECK_EQ(configuration.current()->generation, 2U);
  CHECK_EQ(applier.applied.credentials.ssid.view(), std::string_view{"accepted"});
  CHECK_EQ(platform.station.credentials.ssid.view(), std::string_view{"accepted"});
  CHECK_EQ(runtime.snapshot().captive_state, CaptiveTransitionState::captive_available);
  CHECK_EQ(runtime.snapshot().last_failure, NetworkPlatformFailure::commit_failed);
}

TEST_CASE("network transaction distinguishes apply rollback and runtime-restore failures") {
  SUBCASE("configuration apply failure") {
    ConfigurationRegistry registry;
    FakeConfigurationStorage storage;
    ConfigurationRepository repository(registry, storage);
    NetworkConfigurationApplier applier;
    ConfigurationService configuration(registry, repository, applier);
    CHECK(initialize_network_configuration(registry, configuration));
    applier.fail_on_apply_count = 2U;
    FakeNetworkPlatform platform;
    FakeNetworkEntropy entropy;
    entropy.values[0] = 42U;
    NetworkRuntime runtime(platform, entropy);
    CHECK_EQ(runtime.initialize({}, 0x010203U).status, NetworkRuntimeStatus::ok);
    NetworkConfigurationTransaction transaction(runtime, configuration);
    CHECK(transaction.start(configured_station(), {.expected_generation = 1U, .now_ms = 1'000U})
              .started());
    platform.push_event({.id = NetworkPlatformEventId::station_usable_ip});
    runtime.service(2'000U);
    transaction.service(2'000U);
    transaction.service(2'100U);
    CHECK_EQ(transaction.snapshot().status,
             NetworkConfigurationOperationStatus::configuration_apply_failed);
    CHECK_EQ(configuration.current()->generation, 1U);
  }

  SUBCASE("configuration rollback failure") {
    ConfigurationRegistry registry;
    FakeConfigurationStorage storage;
    ConfigurationRepository repository(registry, storage);
    NetworkConfigurationApplier applier;
    ConfigurationService configuration(registry, repository, applier);
    CHECK(initialize_network_configuration(registry, configuration));
    storage.fail_writes = true;
    applier.fail_on_apply_count = 3U;
    FakeNetworkPlatform platform;
    FakeNetworkEntropy entropy;
    entropy.values[0] = 42U;
    NetworkRuntime runtime(platform, entropy);
    CHECK_EQ(runtime.initialize({}, 0x010203U).status, NetworkRuntimeStatus::ok);
    NetworkConfigurationTransaction transaction(runtime, configuration);
    CHECK(transaction.start(configured_station(), {.expected_generation = 1U, .now_ms = 1'000U})
              .started());
    platform.push_event({.id = NetworkPlatformEventId::station_usable_ip});
    runtime.service(2'000U);
    transaction.service(2'000U);
    transaction.service(2'100U);
    CHECK_EQ(transaction.snapshot().status, NetworkConfigurationOperationStatus::rollback_failed);
    CHECK_EQ(configuration.current()->generation, 1U);
  }

  SUBCASE("accepted runtime profile restore failure") {
    ConfigurationRegistry registry;
    FakeConfigurationStorage storage;
    ConfigurationRepository repository(registry, storage);
    NetworkConfigurationApplier applier;
    ConfigurationService configuration(registry, repository, applier);
    CHECK(initialize_network_configuration(registry, configuration));
    const StationNetworkConfiguration accepted =
        configured_station("accepted", "accepted-password");
    CHECK(apply_credentials(configuration, accepted));
    FakeNetworkPlatform platform;
    FakeNetworkEntropy entropy;
    entropy.values[0] = 42U;
    NetworkRuntime runtime(platform, entropy);
    CHECK_EQ(runtime.initialize(accepted, 0x010203U).status, NetworkRuntimeStatus::ok);
    CHECK_EQ(runtime.activate_captive(100U).status, NetworkRuntimeStatus::ok);
    NetworkConfigurationTransaction transaction(runtime, configuration);
    CHECK(transaction
              .start(configured_station("new", "new-password"),
                     {.expected_generation = 2U, .now_ms = 1'000U})
              .started());
    storage.fail_writes = true;
    platform.push_event({.id = NetworkPlatformEventId::station_usable_ip});
    runtime.service(2'000U);
    transaction.service(2'000U);
    platform.fail_next_start_station = true;
    platform.next_start_station_result = {
        .status = NetworkPlatformStatus::command_failed,
        .detail = 0x1234U,
    };
    transaction.service(2'100U);
    CHECK_EQ(transaction.snapshot().status,
             NetworkConfigurationOperationStatus::runtime_restore_failed);
    CHECK_EQ(transaction.snapshot().runtime_status, NetworkRuntimeStatus::platform_error);
    CHECK_EQ(transaction.snapshot().detail, 0x1234U);
    CHECK_EQ(configuration.current()->generation, 2U);
  }
}

TEST_CASE("a concurrent committed generation aborts a ready network candidate") {
  ConfigurationRegistry registry;
  FakeConfigurationStorage storage;
  ConfigurationRepository repository(registry, storage);
  NetworkConfigurationApplier applier;
  ConfigurationService configuration(registry, repository, applier);
  CHECK(initialize_network_configuration(registry, configuration));
  FakeNetworkPlatform platform;
  FakeNetworkEntropy entropy;
  entropy.values[0] = 42U;
  NetworkRuntime runtime(platform, entropy);
  CHECK_EQ(runtime.initialize({}, 0x010203U).status, NetworkRuntimeStatus::ok);
  NetworkConfigurationTransaction transaction(runtime, configuration);
  CHECK(transaction.start(configured_station(), {.expected_generation = 1U, .now_ms = 1'000U})
            .started());
  platform.push_event({.id = NetworkPlatformEventId::station_usable_ip});
  runtime.service(2'000U);
  transaction.service(2'000U);
  CHECK_EQ(transaction.snapshot().state, NetworkConfigurationOperationState::committing);

  std::array<std::uint8_t, enenra::network::kMaximumEncodedStationProfileSize> profile{};
  std::size_t profile_size{};
  CHECK_EQ(enenra::network::encode_station_network_profile({}, profile, profile_size),
           NetworkConfigurationStatus::ok);
  const SettingUpdate concurrent{
      .id = SettingId::network_station_profile,
      .value = std::span<const std::uint8_t>{profile.data(), profile_size},
  };
  CHECK_EQ(configuration.update({&concurrent, 1U}), ConfigurationTransactionStatus::applied);
  CHECK_EQ(configuration.current()->generation, 2U);

  transaction.service(2'100U);
  CHECK_EQ(transaction.snapshot().state, NetworkConfigurationOperationState::failed);
  CHECK_EQ(transaction.snapshot().status, NetworkConfigurationOperationStatus::stale_generation);
  CHECK_EQ(configuration.current()->generation, 2U);
  CHECK_EQ(runtime.snapshot().captive_state, CaptiveTransitionState::captive_available);
}

TEST_CASE("station profile preserves version 1 bytes and never publishes a partial length") {
  constexpr std::array<std::uint8_t, 18> saved{1,   1,  192, 168, 10,  42,  24, 1, 192,
                                               168, 10, 1,   1,   192, 168, 10, 1, 0};
  StationNetworkProfile profile{};
  CHECK_EQ(enenra::network::decode_station_network_profile(saved, profile),
           NetworkConfigurationStatus::ok);
  std::array<std::uint8_t, saved.size()> bytes{};
  std::size_t size{};
  CHECK_EQ(enenra::network::encode_station_network_profile(valid_static_profile(), bytes, size),
           NetworkConfigurationStatus::ok);
  CHECK_EQ(size, saved.size());
  CHECK(bytes == saved);
  CHECK_EQ(enenra::network::encode_station_network_profile(
               profile, std::span{bytes}.first(bytes.size() - 1U), size),
           NetworkConfigurationStatus::capacity_exceeded);
  CHECK_EQ(size, 0U);
}

TEST_CASE("maximum accepted station profile has an exact build-derived bound") {
  StationNetworkProfile profile = valid_static_profile();
  static_cast<void>(
      profile.static_ipv4.dns_servers.push_back(Ipv4Address::from_octets(1, 1, 1, 1)));
  const auto maximum_name = maximum_sntp_name();
  const std::string_view server{maximum_name.data(), maximum_name.size()};
  for (std::size_t index = 0U; index < enenra::network::kMaximumSntpServerCount; ++index) {
    static_cast<void>(profile.explicit_sntp_servers.push_back(sntp_name(server)));
  }

  std::array<std::uint8_t, enenra::network::kMaximumEncodedStationProfileSize> encoded{};
  std::size_t encoded_size{};
  CHECK_EQ(enenra::network::encode_station_network_profile(profile, encoded, encoded_size),
           NetworkConfigurationStatus::ok);
  CHECK_EQ(encoded_size, enenra::network::kMaximumEncodedStationProfileSize);
  StationNetworkProfile decoded;
  CHECK_EQ(enenra::network::decode_station_network_profile({encoded.data(), encoded_size}, decoded),
           NetworkConfigurationStatus::ok);
  CHECK_EQ(decoded.static_ipv4.dns_servers.size(), 2U);
  CHECK_EQ(decoded.explicit_sntp_servers.size(), 3U);
  CHECK_EQ(decoded.explicit_sntp_servers[2].view(), server);
}

TEST_CASE("DHCP is valid by default and ignores inactive static fields") {
  StationNetworkProfile profile{};
  profile.static_ipv4.address = Ipv4Address::from_octets(255, 255, 255, 255);
  profile.static_ipv4.prefix_length = 32;

  CHECK_EQ(enenra::network::validate_network_profile(profile), NetworkProfileStatus::ok);
}

TEST_CASE("static IPv4 validates the host subnet gateway and DNS generation") {
  StationNetworkProfile profile = valid_static_profile();
  CHECK_EQ(enenra::network::validate_network_profile(profile), NetworkProfileStatus::ok);

  profile.static_ipv4.prefix_length = 0;
  CHECK_EQ(enenra::network::validate_network_profile(profile),
           NetworkProfileStatus::invalid_prefix_length);
  profile = valid_static_profile();
  profile.static_ipv4.address = Ipv4Address::from_octets(192, 168, 10, 0);
  CHECK_EQ(enenra::network::validate_network_profile(profile),
           NetworkProfileStatus::invalid_static_address);
  profile = valid_static_profile();
  profile.static_ipv4.address = Ipv4Address::from_octets(192, 168, 10, 255);
  CHECK_EQ(enenra::network::validate_network_profile(profile),
           NetworkProfileStatus::invalid_static_address);
  profile = valid_static_profile();
  profile.static_ipv4.gateway.value = Ipv4Address::from_octets(192, 168, 11, 1);
  CHECK_EQ(enenra::network::validate_network_profile(profile),
           NetworkProfileStatus::invalid_gateway);
  profile = valid_static_profile();
  profile.static_ipv4.dns_servers.clear();
  static_cast<void>(
      profile.static_ipv4.dns_servers.push_back(Ipv4Address::from_octets(224, 0, 0, 1)));
  CHECK_EQ(enenra::network::validate_network_profile(profile),
           NetworkProfileStatus::invalid_dns_server);
}

TEST_CASE("numeric endpoints use decimal IPv4 before resolver handoff") {
  enenra::core::HostAddress host{};
  constexpr std::string_view padded{"192.168.001.010"};
  CHECK(enenra::core::parse_host_address(padded, host));
  CHECK_EQ(host.normalized(padded), "192.168.1.10");
  enenra::network::Ipv4Address address{};
  CHECK(enenra::network::parse_ipv4_address(padded, address));
  CHECK_EQ(address.octets, host.octets);
  CHECK(enenra::network::validate_sntp_server_name(padded));
  CHECK(enenra::network::validate_sntp_server_name("0.pool.ntp.org"));
  CHECK(enenra::network::validate_sntp_server_name("0x10.example"));
  for (auto invalid :
       {"999.999.999.999", "1.2.3", "1..2.3", "127.1", "1.2.3.4.", "0xC0.168.1.1", "0Xc0a80101"}) {
    CHECK_FALSE(enenra::network::validate_sntp_server_name(invalid));
  }
}

TEST_CASE("SNTP endpoints are bounded hostnames or unicast IPv4 literals") {
  StationNetworkProfile profile{};
  static_cast<void>(profile.explicit_sntp_servers.push_back(sntp_name("time.example.local")));
  static_cast<void>(profile.explicit_sntp_servers.push_back(sntp_name("192.168.10.2")));
  CHECK_EQ(enenra::network::validate_network_profile(profile), NetworkProfileStatus::ok);

  profile.explicit_sntp_servers.clear();
  static_cast<void>(profile.explicit_sntp_servers.push_back(sntp_name("bad_name.local")));
  CHECK_EQ(enenra::network::validate_network_profile(profile),
           NetworkProfileStatus::invalid_sntp_server);
}

TEST_CASE("SNTP selection never falls through a populated higher policy tier") {
  StationNetworkProfile profile{};
  auto selection = enenra::network::select_sntp_servers(profile);
  CHECK_EQ(selection.tier, SntpSourceTier::firmware_default);
  CHECK(selection.configured_servers.empty());
  CHECK_EQ(selection.default_server, std::string_view{"pool.ntp.org"});

  static_cast<void>(profile.explicit_sntp_servers.push_back(sntp_name("time.example.local")));
  selection = enenra::network::select_sntp_servers(profile);
  CHECK_EQ(selection.tier, SntpSourceTier::explicit_configuration);
  CHECK_EQ(selection.configured_servers.size(), 1U);
  CHECK(selection.default_server.empty());

  profile.explicit_sntp_servers.clear();
  profile.assignment = IpAssignmentMode::static_ipv4;
  selection = enenra::network::select_sntp_servers(profile);
  CHECK_EQ(selection.tier, SntpSourceTier::firmware_default);
  CHECK(selection.configured_servers.empty());
  CHECK_EQ(selection.default_server, std::string_view{"pool.ntp.org"});
}

TEST_CASE("device names use the stable lowercase low-MAC suffix") {
  const auto names = enenra::network::make_device_network_names(0x42A1B2C3U);
  CHECK_EQ(names.hostname.view(), std::string_view{"enenra-a1b2c3"});
  CHECK_EQ(names.mdns_name.view(), std::string_view{"enenra-a1b2c3.local"});
}

TEST_CASE("ordinary reconnect delay reaches and holds the thirty-second ceiling") {
  constexpr std::array expected{0U,      1'000U,  2'000U,  4'000U, 8'000U,
                                16'000U, 30'000U, 30'000U, 30'000U};
  for (std::size_t attempt = 0U; attempt < expected.size(); ++attempt) {
    CHECK_EQ(enenra::network::reconnect_delay_ms(attempt), expected[attempt]);
  }
}

TEST_CASE("invalid captive candidate fails before a trial deadline exists") {
  CaptiveNetworkTransition transition{};
  transition.activate();
  StationNetworkProfile invalid = valid_static_profile();
  invalid.static_ipv4.prefix_length = 32;

  CHECK_EQ(transition.begin_candidate(invalid, 1'000), CandidateStartStatus::invalid_profile);
  CHECK_EQ(transition.state(), CaptiveTransitionState::captive_available);
  CHECK_EQ(transition.last_failure(), CandidateFailure::invalid_profile);
  CHECK(transition.captive_required());
  CHECK_FALSE(transition.service(1'000'000));
}

TEST_CASE(
    "candidate rejection is immediate and an inconclusive trial times out in thirty seconds") {
  CaptiveNetworkTransition transition{};
  transition.activate();
  const StationNetworkProfile profile{};
  CHECK_EQ(transition.begin_candidate(profile, 5'000), CandidateStartStatus::started);
  CHECK_EQ(transition.next_action_ms(), 35'000U);
  CHECK(transition.platform_rejected(CandidateFailure::authentication_rejected));
  CHECK_EQ(transition.state(), CaptiveTransitionState::captive_available);
  CHECK_EQ(transition.last_failure(), CandidateFailure::authentication_rejected);

  CHECK_EQ(transition.begin_candidate(profile, 10'000), CandidateStartStatus::started);
  CHECK_FALSE(transition.service(39'999));
  CHECK(transition.service(40'000));
  CHECK_EQ(transition.state(), CaptiveTransitionState::captive_available);
  CHECK_EQ(transition.last_failure(), CandidateFailure::timed_out);
}

TEST_CASE("usable IP begins the separate successful handover grace period") {
  CaptiveNetworkTransition transition{};
  transition.activate();
  const StationNetworkProfile profile{};
  CHECK_EQ(transition.begin_candidate(profile, 1'000), CandidateStartStatus::started);
  CHECK(transition.candidate_has_usable_ip(2'000));
  CHECK_EQ(transition.state(), CaptiveTransitionState::candidate_usable_ip);
  CHECK_FALSE(transition.service(500'000));
  CHECK(transition.candidate_committed(2'000));
  CHECK_EQ(transition.state(), CaptiveTransitionState::successful_handover);
  CHECK_EQ(transition.next_action_ms(), 122'000U);
  CHECK_FALSE(transition.service(121'999));
  CHECK(transition.service(122'000));
  CHECK_EQ(transition.state(), CaptiveTransitionState::closed);
  CHECK_FALSE(transition.captive_required());
}

TEST_CASE("ordinary station candidate completes without captive handover") {
  CaptiveNetworkTransition transition{};
  const StationNetworkProfile profile{};
  CHECK_EQ(transition.begin_candidate(profile, 1'000U), CandidateStartStatus::started);
  CHECK_FALSE(transition.captive_required());
  CHECK(transition.candidate_has_usable_ip(2'000U));
  CHECK(transition.candidate_committed(3'000U));
  CHECK_EQ(transition.state(), CaptiveTransitionState::inactive);
  CHECK_FALSE(transition.captive_required());
  CHECK_FALSE(transition.service(500'000U));
}

TEST_CASE("captive access derives an uppercase identity and fixed-width unbiased decimal code") {
  FakeNetworkEntropy entropy;
  entropy.values[0] = 7U;
  CaptiveAccessConfiguration configuration{};
  CHECK_EQ(enenra::network::make_captive_access_configuration(0x42A1B2C3U, entropy, configuration),
           enenra::network::CaptiveConfigurationStatus::ok);
  CHECK_EQ(configuration.ssid.view(), std::string_view{"Enenra-A1B2C3"});
  CHECK_EQ(configuration.passphrase.view(), std::string_view{"00000007"});
  CHECK_EQ(configuration.maximum_clients, 2U);

  entropy.position = 0U;
  entropy.values[0] = 4'294'967'295U;
  entropy.values[1] = 42U;
  CHECK_EQ(enenra::network::make_captive_access_configuration(0U, entropy, configuration),
           enenra::network::CaptiveConfigurationStatus::ok);
  CHECK_EQ(configuration.passphrase.view(), std::string_view{"00000042"});
  CHECK_EQ(entropy.position, 2U);
}

TEST_CASE("runtime starts captive access only when the accepted profile is unconfigured") {
  CHECK(sizeof(NetworkRuntime) <= 2'048U);
  FakeNetworkPlatform platform;
  FakeNetworkEntropy entropy;
  entropy.values[0] = 1234U;
  NetworkRuntime runtime(platform, entropy);
  const StationNetworkConfiguration unconfigured{};

  CHECK_EQ(runtime.initialize(unconfigured, 0xABCDEFU).status, NetworkRuntimeStatus::ok);
  CHECK_EQ(platform.initialize_count, 1U);
  CHECK_EQ(platform.start_captive_count, 1U);
  CHECK_EQ(platform.start_station_count, 0U);
  const CaptiveAccessConfiguration* captive = runtime.captive_configuration();
  CHECK(captive != nullptr);
  if (captive != nullptr) {
    CHECK_EQ(captive->ssid.view(), std::string_view{"Enenra-ABCDEF"});
  }
  const auto& bootstrap = runtime.bootstrap_presentation();
  CHECK(bootstrap.applicable());
  CHECK_EQ(bootstrap.state, CaptiveTransitionState::captive_available);
  CHECK(bootstrap.access != nullptr);
  if (bootstrap.access != nullptr) {
    CHECK_EQ(bootstrap.access->ssid.view(), std::string_view{"Enenra-ABCDEF"});
    CHECK_EQ(bootstrap.access->passphrase.view(), std::string_view{"00001234"});
  }
  CHECK_EQ(bootstrap.last_failure, NetworkPlatformFailure::none);
  CHECK_EQ(runtime.snapshot().captive_state, CaptiveTransitionState::captive_available);
  CHECK_EQ(runtime.snapshot().station_state, NetworkStationState::disabled);

  FakeNetworkPlatform configured_platform;
  FakeNetworkEntropy configured_entropy;
  NetworkRuntime configured_runtime(configured_platform, configured_entropy);
  const StationNetworkConfiguration accepted = configured_station();
  CHECK_EQ(configured_runtime.initialize(accepted, 0x123456U).status, NetworkRuntimeStatus::ok);
  CHECK_EQ(configured_platform.start_station_count, 1U);
  CHECK_EQ(configured_platform.start_captive_count, 0U);
  CHECK_EQ(configured_runtime.snapshot().station_state, NetworkStationState::connecting);
}

TEST_CASE("runtime diagnostics expose public identity and clear stale station addressing") {
  FakeNetworkPlatform platform;
  FakeNetworkEntropy entropy;
  NetworkRuntime runtime(platform, entropy);
  StationNetworkConfiguration accepted =
      configured_station("diagnostic-network", "never-exposed-password");
  accepted.profile.assignment = IpAssignmentMode::dhcp;

  CHECK_EQ(runtime.initialize(accepted, 0xA1B2C3U).status, NetworkRuntimeStatus::ok);
  auto diagnostics = runtime.diagnostics();
  CHECK(diagnostics.station_configured);
  CHECK(diagnostics.configured_station_offline());
  CHECK_EQ(diagnostics.accepted_ssid.view(), std::string_view{"diagnostic-network"});
  CHECK_EQ(diagnostics.device_names.hostname.view(), std::string_view{"enenra-a1b2c3"});
  CHECK_EQ(diagnostics.device_names.mdns_name.view(), std::string_view{"enenra-a1b2c3.local"});
  CHECK_EQ(diagnostics.assignment, IpAssignmentMode::dhcp);
  CHECK_FALSE(diagnostics.station_ipv4.present);
  CHECK_FALSE(diagnostics.captive_access_active);
  CHECK_FALSE(diagnostics.candidate_active);

  platform.push_event(
      {.id = NetworkPlatformEventId::station_usable_ip,
       .station_ipv4 = {.value = Ipv4Address::from_octets(192U, 0U, 2U, 42U), .present = true}});
  runtime.service(1'000U);
  diagnostics = runtime.diagnostics();
  CHECK_EQ(diagnostics.runtime.station_state, NetworkStationState::connected);
  CHECK_FALSE(diagnostics.configured_station_offline());
  CHECK(diagnostics.station_ipv4.present);
  CHECK_EQ(diagnostics.station_ipv4.value, Ipv4Address::from_octets(192U, 0U, 2U, 42U));

  platform.push_event({.id = NetworkPlatformEventId::station_disconnected,
                       .failure = NetworkPlatformFailure::authentication_rejected,
                       .detail = 202U});
  runtime.service(2'000U);
  diagnostics = runtime.diagnostics();
  CHECK_FALSE(diagnostics.station_ipv4.present);
  CHECK_EQ(diagnostics.runtime.last_failure, NetworkPlatformFailure::authentication_rejected);
  CHECK_EQ(diagnostics.runtime.last_platform_detail, 202U);
  CHECK(diagnostics.configured_station_offline());
  diagnostics.runtime.station_state = NetworkStationState::disabled;
  CHECK_FALSE(diagnostics.configured_station_offline());

  FakeNetworkPlatform captive_platform;
  FakeNetworkEntropy captive_entropy;
  captive_entropy.values[0] = 42U;
  NetworkRuntime captive_runtime(captive_platform, captive_entropy);
  CHECK_EQ(captive_runtime.initialize({}, 0x102030U).status, NetworkRuntimeStatus::ok);
  const auto captive = captive_runtime.diagnostics();
  CHECK_FALSE(captive.station_configured);
  CHECK_FALSE(captive.configured_station_offline());
  CHECK(captive.accepted_ssid.empty());
  CHECK(captive.captive_access_active);
  CHECK_EQ(captive.runtime.captive_state, CaptiveTransitionState::captive_available);
}

TEST_CASE("candidate needs an explicit commit before the successful handover can close captive") {
  FakeNetworkPlatform platform;
  FakeNetworkEntropy entropy;
  entropy.values[0] = 1U;
  NetworkRuntime runtime(platform, entropy);
  CHECK_EQ(runtime.initialize({}, 0x010203U).status, NetworkRuntimeStatus::ok);
  const StationNetworkConfiguration candidate = configured_station("new-network", "new-password");
  CHECK_EQ(runtime.begin_candidate(candidate, 1'000U).status, NetworkRuntimeStatus::ok);
  CHECK(platform.keep_captive);

  platform.push_event({.id = NetworkPlatformEventId::station_usable_ip});
  runtime.service(2'000U);
  CHECK(runtime.snapshot().candidate_ready_to_commit);
  const StationNetworkConfiguration* pending = runtime.candidate_configuration();
  CHECK(pending != nullptr);
  if (pending != nullptr) {
    CHECK_EQ(pending->credentials.ssid.view(), std::string_view{"new-network"});
  }
  runtime.service(500'000U);
  CHECK_EQ(platform.stop_captive_count, 0U);

  CHECK_EQ(runtime.complete_candidate(true, 500'000U).status, NetworkRuntimeStatus::ok);
  CHECK_EQ(runtime.snapshot().captive_state, CaptiveTransitionState::successful_handover);
  runtime.service(619'999U);
  CHECK_EQ(platform.stop_captive_count, 0U);
  runtime.service(620'000U);
  CHECK_EQ(platform.stop_captive_count, 1U);
  CHECK_EQ(runtime.snapshot().captive_state, CaptiveTransitionState::closed);
  CHECK_FALSE(runtime.bootstrap_presentation().applicable());
  CHECK(runtime.captive_configuration() == nullptr);
}

TEST_CASE("failed handover stop keeps captive access reported and retryable") {
  FakeNetworkPlatform platform;
  FakeNetworkEntropy entropy;
  entropy.values[0] = 1U;
  NetworkRuntime runtime(platform, entropy);
  CHECK_EQ(runtime.initialize({}, 0x010203U).status, NetworkRuntimeStatus::ok);
  CHECK_EQ(runtime.begin_candidate(configured_station(), 1'000U).status, NetworkRuntimeStatus::ok);

  platform.push_event({.id = NetworkPlatformEventId::station_usable_ip});
  runtime.service(2'000U);
  CHECK_EQ(runtime.complete_candidate(true, 3'000U).status, NetworkRuntimeStatus::ok);

  platform.command_result = {
      .status = NetworkPlatformStatus::command_failed,
      .detail = 0x5678U,
  };
  runtime.service(123'000U);
  CHECK_EQ(platform.stop_captive_count, 1U);
  CHECK_EQ(runtime.snapshot().captive_state, CaptiveTransitionState::captive_available);
  CHECK_EQ(runtime.snapshot().last_failure, NetworkPlatformFailure::platform_error);
  CHECK_EQ(runtime.snapshot().last_platform_detail, 0x5678U);
  CHECK(runtime.captive_configuration() != nullptr);
  CHECK(runtime.bootstrap_presentation().applicable());

  platform.command_result = {};
  CHECK_EQ(runtime.confirmed_stop_captive().status, NetworkRuntimeStatus::ok);
  CHECK_EQ(platform.stop_captive_count, 2U);
  CHECK_EQ(runtime.snapshot().captive_state, CaptiveTransitionState::closed);
  CHECK(runtime.captive_configuration() == nullptr);
  CHECK_FALSE(runtime.bootstrap_presentation().applicable());
}

TEST_CASE("confirmed local recovery keeps the saved station and rotates the setup password") {
  FakeNetworkPlatform platform;
  FakeNetworkEntropy entropy;
  entropy.values = {1234567U, 7654321U};
  NetworkRuntime runtime(platform, entropy);
  const auto accepted = configured_station("accepted", "accepted-password");
  CHECK(runtime.initialize(accepted, 0x102030U).succeeded());
  platform.push_event({.id = NetworkPlatformEventId::station_disconnected,
                       .failure = NetworkPlatformFailure::disconnected});
  runtime.service(100U);
  CHECK_EQ(platform.start_captive_count, 0U);

  SUBCASE("activation succeeds even when the previous network is unavailable") {
    CHECK(runtime.activate_captive(200U).succeeded());
    CHECK_EQ(platform.station_stops_at_captive_start, 1U);
    CHECK_EQ(platform.start_station_count, 2U);
    CHECK(platform.keep_captive);
    CHECK_EQ(platform.station.credentials.passphrase.view(),
             accepted.credentials.passphrase.view());
    CHECK(runtime.bootstrap_presentation().applicable());
    CHECK_EQ(platform.captive.ssid.view(), std::string_view{"Enenra-102030"});
    CHECK_EQ(platform.captive.passphrase.view(), std::string_view{"01234567"});
    CHECK_EQ(runtime.activate_captive(300U).status, NetworkRuntimeStatus::invalid_state);
    CHECK(runtime.confirmed_stop_captive().succeeded());
    CHECK_FALSE(runtime.bootstrap_presentation().applicable());
    CHECK(runtime.activate_captive(400U).succeeded());
    CHECK_EQ(platform.captive.passphrase.view(), std::string_view{"07654321"});
  }
  SUBCASE("an AP error restarts the accepted station without claiming setup is available") {
    platform.captive_start_result = {.status = NetworkPlatformStatus::command_failed,
                                     .detail = 0x42U};
    CHECK_EQ(runtime.activate_captive(200U).detail, 0x42U);
    CHECK_EQ(platform.station_stops_at_captive_start, 1U);
    CHECK_EQ(platform.start_station_count, 2U);
    CHECK_FALSE(platform.keep_captive);
    CHECK_EQ(platform.station.credentials.ssid.view(), accepted.credentials.ssid.view());
    CHECK_FALSE(runtime.bootstrap_presentation().applicable());
  }
}

TEST_CASE("candidate rejection and timeout restore the previously accepted station") {
  FakeNetworkPlatform platform;
  FakeNetworkEntropy entropy;
  entropy.values[0] = 10U;
  NetworkRuntime runtime(platform, entropy);
  const StationNetworkConfiguration accepted = configured_station("accepted", "accepted-password");
  CHECK_EQ(runtime.initialize(accepted, 0x102030U).status, NetworkRuntimeStatus::ok);
  CHECK_EQ(runtime.activate_captive(100U).status, NetworkRuntimeStatus::ok);
  const StationNetworkConfiguration candidate = configured_station("rejected", "rejected-password");
  CHECK_EQ(runtime.begin_candidate(candidate, 1'000U).status, NetworkRuntimeStatus::ok);

  platform.push_event({.id = NetworkPlatformEventId::station_disconnected,
                       .failure = NetworkPlatformFailure::authentication_rejected,
                       .detail = 202U});
  runtime.service(2'000U);
  CHECK_EQ(runtime.snapshot().captive_state, CaptiveTransitionState::captive_available);
  CHECK_EQ(runtime.snapshot().last_failure, NetworkPlatformFailure::authentication_rejected);
  CHECK(runtime.bootstrap_presentation().applicable());
  CHECK_EQ(runtime.bootstrap_presentation().last_failure,
           NetworkPlatformFailure::authentication_rejected);
  CHECK_EQ(platform.station.credentials.ssid.view(), std::string_view{"accepted"});
  CHECK_EQ(platform.start_station_count, 4U);

  CHECK_EQ(runtime.begin_candidate(candidate, 10'000U).status, NetworkRuntimeStatus::ok);
  runtime.service(39'999U);
  CHECK_EQ(platform.start_station_count, 5U);
  runtime.service(40'000U);
  CHECK_EQ(runtime.snapshot().last_failure, NetworkPlatformFailure::timed_out);
  CHECK_EQ(runtime.bootstrap_presentation().last_failure, NetworkPlatformFailure::timed_out);
  CHECK_EQ(platform.start_station_count, 6U);
  CHECK_EQ(runtime.snapshot().captive_state, CaptiveTransitionState::captive_available);
}

TEST_CASE("ordinary LAN candidate trial restores the accepted station without starting captive") {
  FakeNetworkPlatform platform;
  FakeNetworkEntropy entropy;
  NetworkRuntime runtime(platform, entropy);
  const StationNetworkConfiguration accepted = configured_station("accepted", "accepted-password");
  const StationNetworkConfiguration candidate =
      configured_station("candidate", "candidate-password");
  CHECK_EQ(runtime.initialize(accepted, 0x102030U).status, NetworkRuntimeStatus::ok);
  CHECK_EQ(runtime.snapshot().captive_state, CaptiveTransitionState::inactive);

  CHECK_EQ(runtime.begin_candidate(candidate, 1'000U).status, NetworkRuntimeStatus::ok);
  CHECK_FALSE(platform.keep_captive);
  CHECK_EQ(platform.start_captive_count, 0U);
  CHECK_EQ(runtime.activate_captive(1'100U).status, NetworkRuntimeStatus::invalid_state);
  CHECK_EQ(platform.start_captive_count, 0U);
  platform.push_event({.id = NetworkPlatformEventId::station_disconnected,
                       .failure = NetworkPlatformFailure::authentication_rejected,
                       .detail = 202U});
  runtime.service(2'000U);

  CHECK_EQ(runtime.snapshot().captive_state, CaptiveTransitionState::inactive);
  CHECK_EQ(runtime.snapshot().last_failure, NetworkPlatformFailure::authentication_rejected);
  CHECK_EQ(platform.station.credentials.ssid.view(), std::string_view{"accepted"});
  CHECK_FALSE(platform.keep_captive);
  CHECK_EQ(platform.start_captive_count, 0U);
  CHECK_FALSE(runtime.bootstrap_presentation().applicable());
}

TEST_CASE("candidate command and persistence failures restore the previously accepted station") {
  FakeNetworkPlatform platform;
  FakeNetworkEntropy entropy;
  entropy.values[0] = 10U;
  NetworkRuntime runtime(platform, entropy);
  const StationNetworkConfiguration accepted = configured_station("accepted", "accepted-password");
  CHECK_EQ(runtime.initialize(accepted, 0x102030U).status, NetworkRuntimeStatus::ok);
  CHECK_EQ(runtime.activate_captive(100U).status, NetworkRuntimeStatus::ok);
  const StationNetworkConfiguration candidate =
      configured_station("candidate", "candidate-password");

  platform.fail_next_start_station = true;
  platform.next_start_station_result = {
      .status = NetworkPlatformStatus::command_failed,
      .detail = 0x1234U,
  };
  const auto command_failure = runtime.begin_candidate(candidate, 1'000U);
  CHECK_EQ(command_failure.status, NetworkRuntimeStatus::platform_error);
  CHECK_EQ(command_failure.detail, 0x1234U);
  CHECK_EQ(runtime.snapshot().captive_state, CaptiveTransitionState::captive_available);
  CHECK_EQ(platform.station.credentials.ssid.view(), std::string_view{"accepted"});
  CHECK_EQ(platform.start_station_count, 4U);

  CHECK_EQ(runtime.begin_candidate(candidate, 2'000U).status, NetworkRuntimeStatus::ok);
  platform.push_event({.id = NetworkPlatformEventId::station_usable_ip});
  runtime.service(3'000U);
  CHECK(runtime.snapshot().candidate_ready_to_commit);
  CHECK_EQ(runtime.complete_candidate(false, 4'000U).status, NetworkRuntimeStatus::ok);
  CHECK_EQ(runtime.snapshot().last_failure, NetworkPlatformFailure::commit_failed);
  CHECK_EQ(runtime.snapshot().captive_state, CaptiveTransitionState::captive_available);
  CHECK_EQ(platform.station.credentials.ssid.view(), std::string_view{"accepted"});
  CHECK_EQ(platform.start_station_count, 6U);
}

TEST_CASE("failed rollback start retries the accepted Wi-Fi profile with bounded backoff") {
  FakeNetworkPlatform platform;
  FakeNetworkEntropy entropy;
  NetworkRuntime runtime(platform, entropy);
  CHECK(runtime.initialize(configured_station("accepted", "accepted-password"), 0x010203U)
            .succeeded());
  CHECK(runtime.activate_captive(100U).succeeded());
  CHECK(runtime.begin_candidate(configured_station("candidate", "candidate-password"), 1'000U)
            .succeeded());

  platform.command_result = {.status = NetworkPlatformStatus::command_failed, .detail = 7U};
  runtime.service(31'000U);
  CHECK_EQ(runtime.snapshot().captive_state, CaptiveTransitionState::captive_available);
  CHECK_EQ(runtime.snapshot().station_state, NetworkStationState::reconnect_wait);
  CHECK_EQ(runtime.snapshot().next_action_ms, 32'000U);
  CHECK_EQ(runtime.snapshot().last_platform_detail, 7U);

  platform.command_result = {};
  const auto starts = platform.start_station_count;
  runtime.service(31'999U);
  CHECK_EQ(platform.start_station_count, starts);
  runtime.service(32'000U);
  CHECK_EQ(platform.start_station_count, starts + 1U);
  CHECK_EQ(platform.station.credentials.ssid.view(), std::string_view{"accepted"});
  CHECK(platform.keep_captive);
  CHECK_EQ(platform.connect_station_count, 0U);
  platform.push_event({.id = NetworkPlatformEventId::station_usable_ip});
  runtime.service(32'250U);
  CHECK_EQ(runtime.snapshot().station_state, NetworkStationState::connected);
  CHECK_EQ(runtime.snapshot().reconnect_attempt_count, 0U);
}

TEST_CASE("ordinary station loss follows the immediate then bounded reconnect schedule") {
  FakeNetworkPlatform platform;
  FakeNetworkEntropy entropy;
  NetworkRuntime runtime(platform, entropy);
  CHECK_EQ(runtime.initialize(configured_station(), 0x010101U).status, NetworkRuntimeStatus::ok);

  platform.push_event({.id = NetworkPlatformEventId::station_disconnected,
                       .failure = NetworkPlatformFailure::disconnected,
                       .detail = 200U});
  runtime.service(100U);
  CHECK_EQ(platform.connect_station_count, 1U);
  CHECK_EQ(runtime.snapshot().reconnect_attempt_count, 1U);
  CHECK_EQ(runtime.snapshot().station_state, NetworkStationState::connecting);

  platform.push_event({.id = NetworkPlatformEventId::station_disconnected,
                       .failure = NetworkPlatformFailure::disconnected,
                       .detail = 200U});
  runtime.service(101U);
  CHECK_EQ(runtime.snapshot().station_state, NetworkStationState::reconnect_wait);
  CHECK_EQ(runtime.snapshot().next_action_ms, 1'101U);
  runtime.service(1'100U);
  CHECK_EQ(platform.connect_station_count, 1U);
  runtime.service(1'101U);
  CHECK_EQ(platform.connect_station_count, 2U);
  CHECK_EQ(runtime.snapshot().reconnect_attempt_count, 2U);

  platform.push_event({.id = NetworkPlatformEventId::station_usable_ip});
  runtime.service(1'200U);
  CHECK_EQ(runtime.snapshot().station_state, NetworkStationState::connected);
  CHECK_EQ(runtime.snapshot().reconnect_attempt_count, 0U);
}

TEST_CASE("a transient initial start retries the complete accepted profile") {
  FakeNetworkPlatform platform;
  FakeNetworkEntropy entropy;
  NetworkRuntime runtime(platform, entropy);
  platform.fail_next_start_station = true;
  platform.next_start_station_result = {.status = NetworkPlatformStatus::command_failed,
                                        .detail = 7U};
  CHECK(runtime.initialize(configured_station(), 1U).succeeded());
  CHECK_EQ(runtime.snapshot().station_state, NetworkStationState::reconnect_wait);
  CHECK_EQ(runtime.snapshot().last_platform_detail, 7U);
  runtime.service(100U);
  CHECK_EQ(platform.start_station_count, 2U);
  CHECK_EQ(platform.connect_station_count, 0U);
  platform.push_event({.id = NetworkPlatformEventId::station_usable_ip});
  runtime.service(200U);
  CHECK_EQ(runtime.snapshot().station_state, NetworkStationState::connected);
}

TEST_CASE("platform command failure remains typed and does not claim a started interface") {
  FakeNetworkPlatform platform;
  platform.command_result = {
      .status = NetworkPlatformStatus::initialization_failed,
      .detail = 0x1234U,
  };
  FakeNetworkEntropy entropy;
  NetworkRuntime runtime(platform, entropy);
  const auto result = runtime.initialize(configured_station(), 0x010203U);
  CHECK_EQ(result.status, NetworkRuntimeStatus::platform_error);
  CHECK_EQ(result.detail, 0x1234U);
  CHECK_EQ(runtime.snapshot().station_state, NetworkStationState::fault);
  CHECK_EQ(platform.start_station_count, 0U);
}
