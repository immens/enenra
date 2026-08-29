#pragma once

/// @file
/// @brief Complementary JSON codec for the structured evaluator-profile setting.

#include <cstdint>

#include "enenra/core/attention_profile.h"
#include "enenra/json/json.h"

namespace enenra::web {

enum class AttentionProfileJsonStatus : std::uint8_t {
  ok,
  malformed,
  invalid_schema,
  invalid_value,
  capacity_exceeded,
};

[[nodiscard]] AttentionProfileJsonStatus parse_attention_profile_json(
    json::Reader& reader, core::AttentionProfile& output) noexcept;
[[nodiscard]] bool append_attention_profile_json(json::Writer& writer,
                                                 const core::AttentionProfile& profile) noexcept;

}  // namespace enenra::web
