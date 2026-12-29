#include "sntp_dns.h"

#include <doctest/doctest.h>

#include "lwip/apps/sntp.h"

namespace {
struct Query {
  const char* name{};
  dns_found_callback callback{};
  void* argument{};

  void finish(const ip_addr_t* address) const { callback(name, address, argument); }
};

Query latest;
err_t result = ERR_INPROGRESS;
bool running = true;

struct Client {
  int sends{};
  int retries{};
  ip_addr_t address{};

  static void resolved(const char*, const ip_addr_t* address, void* context) {
    auto& client = *static_cast<Client*>(context);
    if (address != nullptr) {
      ++client.sends;
      client.address = *address;
    } else {
      ++client.retries;
    }
  }

  Query lookup(const char* name) {
    CHECK(enenra_sntp_resolve(name, &address, resolved, this) == ERR_INPROGRESS);
    return latest;
  }
};
}  // namespace

unsigned char sntp_enabled() { return running ? 1 : 0; }

err_t dns_gethostbyname(const char* name, ip_addr_t* address, dns_found_callback callback,
                        void* argument) {
  latest = {name, callback, argument};
  if (result == ERR_OK) {
    *address = 42;
  }
  return result;
}

TEST_CASE("NET-005 stale SNTP resolution cannot send or rotate the new profile") {
  Client client;
  const ip_addr_t previous = 1;
  const ip_addr_t current = 2;
  const auto old = client.lookup("old.test");
  running = false;
  SUBCASE("completion between lwIP stop and station cleanup") {
    old.finish(&previous);
    enenra::station::invalidate_sntp_lookup();
    running = true;
  }
  SUBCASE("client restarted before its first DNS lookup") {
    enenra::station::invalidate_sntp_lookup();
    running = true;
    old.finish(&previous);
  }
  SUBCASE("overlapping lookups including a return to the original name") {
    enenra::station::invalidate_sntp_lookup();
    running = true;
    const auto abandoned = client.lookup("new.test");
    enenra::station::invalidate_sntp_lookup();
    result = ERR_OK;
    CHECK(enenra_sntp_resolve("192.0.2.1", &client.address, Client::resolved, &client) == ERR_OK);
    CHECK(client.address == 42);
    result = ERR_INPROGRESS;
    abandoned.finish(nullptr);
    const auto active = client.lookup("old.test");
    old.finish(&previous);
    CHECK(client.sends == 0);
    active.finish(&current);
    CHECK(client.sends == 1);
    CHECK(client.address == current);
    CHECK(client.retries == 0);
    return;
  }
  CHECK(client.sends == 0);
  CHECK(client.retries == 0);
  client.lookup("active.test").finish(nullptr);
  CHECK(client.retries == 1);
  client.lookup("backup.test").finish(&current);
  CHECK(client.sends == 1);
  CHECK(client.address == current);
}

TEST_CASE("NET-005 fallback must not join its own failing DNS request") {
  struct Fallback {
    Client client{};
    const char* next = "CLOCK.test.";
    err_t status{};
  } fallback;
  const auto retry = [](const char*, const ip_addr_t*, void* arg) {
    auto& state = *static_cast<Fallback*>(arg);
    state.status =
        enenra_sntp_resolve(state.next, &state.client.address, Client::resolved, &state.client);
  };
  bool duplicate = true;
  SUBCASE("identical name uses the SDK retry timer") { fallback.next = "clock.test"; }
  SUBCASE("equivalent name uses the SDK retry timer") { fallback.next = "CLOCK.test."; }
  SUBCASE("a different server starts immediately") {
    fallback.next = "clock.test.example";
    duplicate = false;
  }
  CHECK(enenra_sntp_resolve("clock.test", &fallback.client.address, retry, &fallback) ==
        ERR_INPROGRESS);
  const auto first = latest;
  first.finish(nullptr);
  if (duplicate) {
    CHECK(fallback.status == ERR_VAL);
    fallback.client.lookup(fallback.next);
  } else {
    CHECK(fallback.status == ERR_INPROGRESS);
  }
  const ip_addr_t answer = 7;
  latest.finish(&answer);
  CHECK(fallback.client.address == answer);
}
