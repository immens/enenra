#include "sntp_dns.h"

#include <strings.h>

#include <array>
#include <atomic>
#include <string_view>

#include "lwip/apps/sntp.h"

namespace {
// lwIP issues one lookup at a time. Its resolver can still own callbacks from
// earlier profiles. Only the TCP/IP task accesses the contents of these slots.
struct Lookup {
  dns_found_callback found{};
  void* argument{};
};
// Leave space to attempt a literal or cached address even with a full DNS table.
std::array<Lookup, DNS_TABLE_SIZE + 1> lookups{};
std::atomic<Lookup*> active{};
std::string_view failing_name;

void resolved(const char* hostname, const ip_addr_t* address, void* argument) {
  auto* slot = static_cast<Lookup*>(argument);
  const auto pending = *slot;
  *slot = {};
  // A failed lookup can immediately start the next server, so release first.
  // During deinit lwIP may already be stopped before the station clears active.
  if (active.compare_exchange_strong(slot, nullptr) && sntp_enabled() != 0) {
    // dns_call_found still owns this entry until the callback returns.
    failing_name = address == nullptr ? std::string_view{hostname} : std::string_view{};
    pending.found(hostname, address, pending.argument);
    failing_name = {};
  }
}
}  // namespace

void enenra::station::invalidate_sntp_lookup() noexcept { active.store(nullptr); }

extern "C" err_t enenra_sntp_resolve(const char* hostname, ip_addr_t* address,
                                     dns_found_callback found, void* argument) {
  if (!failing_name.empty()) {
    // lwIP strips the final dot before storing the queried name. Do not join
    // the same failing lookup from its callback. Let SNTP schedule its retry.
    std::string_view next{hostname};
    if (next.ends_with('.')) {
      next.remove_suffix(1);
    }
    if (next.size() == failing_name.size() &&
        strncasecmp(hostname, failing_name.data(), failing_name.size()) == 0) {
      return ERR_VAL;
    }
  }
  for (auto& slot : lookups) {
    if (slot.found != nullptr) {
      continue;
    }
    const auto result = dns_gethostbyname(hostname, address, resolved, &slot);
    if (result == ERR_INPROGRESS) {
      slot = {found, argument};
      active.store(&slot);
    }
    return result;
  }
  return ERR_MEM;
}
