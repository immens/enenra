#include "platform/posix_wall_clock_platform.h"

#include <algorithm>
#include <array>
#include <cerrno>
#include <cstdlib>
#include <ctime>

namespace enenra::station {

time::TimePlatformResult PosixWallClockPlatform::apply_time_zone(
    const std::string_view posix_rule) noexcept {
  std::array<char, 96U> terminated{};
  if (posix_rule.empty() || posix_rule.size() >= terminated.size()) {
    return {.ok = false, .detail = EINVAL};
  }
  std::copy(posix_rule.begin(), posix_rule.end(), terminated.begin());
  errno = 0;
  if (setenv("TZ", terminated.data(), 1) != 0) {
    return {.ok = false, .detail = static_cast<std::uint32_t>(errno)};
  }
  tzset();
  return {.ok = true, .detail = 0U};
}

}  // namespace enenra::station
