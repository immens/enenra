#pragma once

/// @file
/// @brief Private lwIP SNTP resolver for the single station time client.

#include "lwip/dns.h"

extern "C" err_t enenra_sntp_resolve(const char* hostname, ip_addr_t* address,
                                     dns_found_callback found, void* argument);

namespace enenra::station {
/// Called after synchronous SNTP shutdown and before reusing its server slots.
void invalidate_sntp_lookup() noexcept;
}  // namespace enenra::station
