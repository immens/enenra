#include <doctest/doctest.h>

#include <string_view>

#include "aqi/core/build_identity.h"

TEST_CASE("host scaffold exposes the project identity") {
  static_assert(__cplusplus >= 202002L, "Project-owned host code requires C++20");

  constexpr std::string_view expected_name = "esp32-aqi-station";
  CHECK_EQ(aqi::core::project_name(), expected_name);
}
