#include "enenra/time/system_time.h"

#include <cstdint>
#include <cstdlib>
#include <ctime>
#include <string>
#include <string_view>

#include "doctest/doctest.h"
#include "enenra/core/configuration.h"
#include "enenra/time/time_configuration.h"
#include "enenra/time/time_zone_catalog.h"

namespace {

class FakePlatform final : public enenra::time::IWallClockPlatform {
 public:
  [[nodiscard]] enenra::time::TimePlatformResult apply_time_zone(
      const std::string_view posix_rule) noexcept override {
    last_rule = posix_rule;
    ++apply_count;
    return next_result;
  }

  [[nodiscard]] enenra::time::TimePlatformResult set_utc_unix_seconds(
      const std::int64_t utc_unix_seconds) noexcept override {
    last_utc_unix_seconds = utc_unix_seconds;
    ++set_count;
    return next_set_result;
  }

  std::string_view last_rule;
  enenra::time::TimePlatformResult next_result{.ok = true};
  enenra::time::TimePlatformResult next_set_result{.ok = true};
  std::int64_t last_utc_unix_seconds{};
  std::uint32_t apply_count{};
  std::uint32_t set_count{};
};

}  // namespace

TEST_CASE("Havana skips the 2026 rollback and resumes the recurring rule in 2027") {
  using namespace enenra::time;
  const char* const previous = std::getenv("TZ");
  const std::string saved = previous == nullptr ? "" : previous;
  WallClockSnapshot clock{};
  std::tm calendar{};
  CHECK_FALSE(local_calendar(clock, calendar));
  clock.validity = WallClockValidity::valid;
  CHECK_FALSE(local_calendar(clock, calendar));
  for (const auto* zone : {"America/Havana", "Cuba", "Etc/UTC"}) {
    CHECK(clock.time_zone.assign(zone));
    CHECK_EQ(setenv("TZ", lookup_time_zone(zone).posix_rule.data(), 1), 0);
    tzset();
    const bool utc = clock.time_zone.view() == "Etc/UTC";
    for (const auto boundary : {1'793'509'200, 1'805'000'400, 1'825'563'600}) {
      clock.utc_unix_seconds = boundary - 1;
      CHECK(local_calendar(clock, calendar));
      CHECK_EQ(calendar.tm_hour, utc ? 4 : 0);
      CHECK_EQ(calendar.tm_min, 59);
      clock.utc_unix_seconds = boundary;
      CHECK(local_calendar(clock, calendar));
      CHECK_EQ(calendar.tm_hour, utc ? 5 : (boundary == 1'825'563'600 ? 0 : 1));
      CHECK_EQ(calendar.tm_min, 0);
    }
    clock.utc_unix_seconds = 1'797'483'600 - 3'601;
    CHECK(local_calendar(clock, calendar));
    CHECK_EQ(calendar.tm_mday, utc ? 17 : 16);
    CHECK_EQ(calendar.tm_hour, utc ? 3 : 23);
  }
  CHECK_EQ(previous == nullptr ? unsetenv("TZ") : setenv("TZ", saved.c_str(), 1), 0);
  tzset();
}

TEST_CASE("pinned catalogue resolves canonical names and backward aliases") {
  using enenra::time::lookup_time_zone;
  CHECK_EQ(enenra::time::time_zone_catalog_version(), "2026f");
  CHECK_EQ(enenra::time::time_zone_catalog_size(), 597U);
  CHECK_EQ(enenra::time::time_zone_catalog_name(0U), "Africa/Abidjan");
  CHECK_EQ(enenra::time::time_zone_catalog_name(596U), "Zulu");
  CHECK(enenra::time::time_zone_catalog_name(597U).empty());
  CHECK_EQ(lookup_time_zone("Etc/UTC").posix_rule, "UTC0");
  CHECK_EQ(lookup_time_zone("Europe/Moscow").posix_rule, "MSK-3");
  CHECK_EQ(lookup_time_zone("W-SU").posix_rule, "MSK-3");
  CHECK_EQ(lookup_time_zone("America/New_York").posix_rule, "EST5EDT,M3.2.0,M11.1.0");
  CHECK_EQ(lookup_time_zone("America/Inuvik").posix_rule, "CST6");
  CHECK_EQ(lookup_time_zone("America/Rainy_River").posix_rule, "EST5");
  CHECK_EQ(lookup_time_zone("America/Winnipeg").posix_rule, "EST5");
  CHECK_EQ(lookup_time_zone("Canada/Central").posix_rule, "EST5");
  CHECK_FALSE(lookup_time_zone("Europe/Unknown").found);
}

TEST_CASE("time-zone setting is bounded validated and defaults to UTC") {
  enenra::core::ConfigurationRegistry registry;
  CHECK_EQ(enenra::time::register_time_configuration(registry),
           enenra::core::ConfigurationRegistryStatus::ok);
  enenra::core::ConfigurationSnapshot snapshot;
  CHECK_EQ(registry.defaults(snapshot), enenra::core::ConfigurationValidationStatus::ok);
  enenra::time::TimeZoneName name;
  CHECK(enenra::time::read_configured_time_zone(snapshot, name));
  CHECK_EQ(name.view(), "Etc/UTC");

  snapshot.clear();
  constexpr std::string_view invalid{"Europe/Unknown"};
  CHECK(snapshot.append(enenra::core::SettingId::system_time_zone,
                        enenra::core::SettingValueType::utf8_text,
                        {reinterpret_cast<const std::uint8_t*>(invalid.data()), invalid.size()}));
  CHECK_EQ(registry.validate(snapshot), enenra::core::ConfigurationValidationStatus::invalid_value);
}

TEST_CASE("wall-clock state keeps valid time across a later synchronization failure") {
  FakePlatform platform;
  enenra::time::WallClockService service{platform};
  CHECK_EQ(service.apply_time_zone("Europe/Moscow"), enenra::time::TimeZoneApplyStatus::applied);
  CHECK_EQ(platform.last_rule, "MSK-3");
  CHECK_FALSE(service.observe_synchronization({
      .source = enenra::time::WallClockSource::none,
      .utc_unix_seconds = 100,
      .observed_ms = 10,
  }));
  CHECK(service.observe_synchronization({
      .source = enenra::time::WallClockSource::sntp,
      .utc_unix_seconds = 1'700'000'000,
      .observed_ms = 1'000,
  }));

  auto snapshot = service.snapshot(3'750);
  CHECK_EQ(snapshot.validity, enenra::time::WallClockValidity::valid);
  CHECK_EQ(snapshot.source, enenra::time::WallClockSource::sntp);
  CHECK_EQ(snapshot.utc_unix_seconds, 1'700'000'002);
  CHECK_EQ(snapshot.synchronization_age_ms, 2'750U);
  CHECK_EQ(snapshot.time_zone.view(), "Europe/Moscow");

  CHECK(service.observe_failure({
      .source = enenra::time::WallClockSource::sntp,
      .detail = 42U,
      .observed_ms = 4'000,
  }));
  snapshot = service.snapshot(4'500);
  CHECK_EQ(snapshot.validity, enenra::time::WallClockValidity::valid);
  CHECK_EQ(snapshot.last_result, enenra::time::WallClockSynchronizationResult::failed);
  CHECK_EQ(snapshot.last_detail, 42U);
  CHECK_EQ(snapshot.last_attempt_age_ms, 500U);
  CHECK_FALSE(service.observe_failure({
      .source = enenra::time::WallClockSource::sntp,
      .detail = 42U,
      .observed_ms = 5'000,
  }));
  CHECK_EQ(service.snapshot(5'500).last_attempt_age_ms, 500U);
}

TEST_CASE("platform failure does not replace the active time-zone name") {
  FakePlatform platform;
  enenra::time::WallClockService service{platform};
  CHECK_EQ(service.apply_time_zone("Etc/UTC"), enenra::time::TimeZoneApplyStatus::applied);
  platform.next_result = {.ok = false, .detail = 12U};
  CHECK_EQ(service.apply_time_zone("Europe/Moscow"),
           enenra::time::TimeZoneApplyStatus::platform_error);
  CHECK_EQ(service.snapshot(0).time_zone.view(), "Etc/UTC");
  CHECK_EQ(service.apply_time_zone("Not/AZone"),
           enenra::time::TimeZoneApplyStatus::unknown_identifier);
}

TEST_CASE("manual synchronization validates range and sets the platform clock") {
  FakePlatform platform;
  enenra::time::WallClockService service{platform};

  CHECK_EQ(service.synchronize_manual(enenra::time::kMinimumManualUtcUnixSeconds - 1, 10).status,
           enenra::time::ManualTimeSynchronizationStatus::invalid_time);
  CHECK_EQ(service.synchronize_manual(enenra::time::kMaximumManualUtcUnixSeconds + 1, 20).status,
           enenra::time::ManualTimeSynchronizationStatus::invalid_time);
  CHECK_EQ(platform.set_count, 0U);

  const auto applied =
      service.synchronize_manual(enenra::time::kMinimumManualUtcUnixSeconds, 1'000);
  CHECK_EQ(applied.status, enenra::time::ManualTimeSynchronizationStatus::applied);
  CHECK_EQ(platform.last_utc_unix_seconds, enenra::time::kMinimumManualUtcUnixSeconds);
  CHECK_EQ(platform.set_count, 1U);
  const auto snapshot = service.snapshot(3'500);
  CHECK_EQ(snapshot.validity, enenra::time::WallClockValidity::valid);
  CHECK_EQ(snapshot.source, enenra::time::WallClockSource::manual);
  CHECK_EQ(snapshot.utc_unix_seconds, enenra::time::kMinimumManualUtcUnixSeconds + 2);
}

TEST_CASE("manual platform failure preserves previously usable wall time") {
  FakePlatform platform;
  enenra::time::WallClockService service{platform};
  CHECK(service.observe_synchronization({
      .source = enenra::time::WallClockSource::sntp,
      .utc_unix_seconds = 1'700'000'000,
      .observed_ms = 100,
  }));
  platform.next_set_result = {.ok = false, .detail = 55U};

  const auto failed = service.synchronize_manual(1'800'000'000, 200);
  CHECK_EQ(failed.status, enenra::time::ManualTimeSynchronizationStatus::platform_error);
  CHECK_EQ(failed.detail, 55U);
  const auto snapshot = service.snapshot(300);
  CHECK_EQ(snapshot.validity, enenra::time::WallClockValidity::valid);
  CHECK_EQ(snapshot.source, enenra::time::WallClockSource::sntp);
  CHECK_EQ(snapshot.last_result, enenra::time::WallClockSynchronizationResult::failed);
  CHECK_EQ(snapshot.last_attempt_source, enenra::time::WallClockSource::manual);
  CHECK_EQ(snapshot.last_detail, 55U);
}

TEST_CASE(
    "TIME-002 TIME-004 new same-UTC synchronization reanchors but an exact duplicate does not") {
  FakePlatform platform;
  enenra::time::WallClockService service{platform};
  constexpr auto utc = enenra::time::kMinimumManualUtcUnixSeconds;
  CHECK_EQ(service.synchronize_manual(utc, 1'000U).status,
           enenra::time::ManualTimeSynchronizationStatus::applied);
  CHECK_EQ(service.snapshot(11'000U).utc_unix_seconds, utc + 10);
  CHECK_EQ(service.synchronize_manual(utc, 11'000U).status,
           enenra::time::ManualTimeSynchronizationStatus::applied);
  CHECK_EQ(service.snapshot(11'000U).utc_unix_seconds, utc);
  CHECK_EQ(service.snapshot(12'000U).utc_unix_seconds, utc + 1);
  const enenra::time::WallClockSynchronizationObservation observation{
      .source = enenra::time::WallClockSource::sntp,
      .utc_unix_seconds = utc,
      .observed_ms = 20'000U};
  CHECK(service.observe_synchronization(observation));
  CHECK_FALSE(service.observe_synchronization(observation));
  CHECK_EQ(service.snapshot(25'000U).utc_unix_seconds, utc + 5);
  CHECK(service.observe_synchronization(
      {.source = observation.source, .utc_unix_seconds = utc, .observed_ms = 25'000U}));
  CHECK_EQ(service.snapshot(25'000U).utc_unix_seconds, utc);
}
