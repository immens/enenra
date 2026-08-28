#pragma once

/// @file
/// @brief Build-pinned IANA identifier to POSIX rule lookup.

#include <cstddef>
#include <string_view>

namespace enenra::time {

inline constexpr std::size_t kMaximumTimeZoneNameBytes = 64U;

struct TimeZoneLookup {
  bool found{};
  std::string_view iana_name;
  std::string_view posix_rule;
};

/// Performs an allocation-free binary lookup in the generated const catalogue.
[[nodiscard]] TimeZoneLookup lookup_time_zone(std::string_view iana_name) noexcept;
[[nodiscard]] std::string_view time_zone_catalog_version() noexcept;
[[nodiscard]] std::size_t time_zone_catalog_size() noexcept;
/// Returns one sorted catalogue name, or an empty view when index is out of range.
[[nodiscard]] std::string_view time_zone_catalog_name(std::size_t index) noexcept;

}  // namespace enenra::time
