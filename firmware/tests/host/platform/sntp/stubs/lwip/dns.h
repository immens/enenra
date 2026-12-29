#pragma once

using ip_addr_t = int;
using err_t = int;
using dns_found_callback = void (*)(const char*, const ip_addr_t*, void*);

inline constexpr int DNS_TABLE_SIZE = 2;
inline constexpr err_t ERR_OK = 0;
inline constexpr err_t ERR_MEM = -1;
inline constexpr err_t ERR_INPROGRESS = -5;
inline constexpr err_t ERR_VAL = -6;
err_t dns_gethostbyname(const char*, ip_addr_t*, dns_found_callback, void*);
