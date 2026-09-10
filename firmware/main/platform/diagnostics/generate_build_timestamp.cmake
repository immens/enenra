if(NOT DEFINED OUTPUT_FILE OR OUTPUT_FILE STREQUAL "")
    message(FATAL_ERROR "OUTPUT_FILE is required")
endif()

string(TIMESTAMP build_date_utc "%Y-%m-%d" UTC)
string(TIMESTAMP build_time_utc "%H:%M:%SZ" UTC)
get_filename_component(output_directory "${OUTPUT_FILE}" DIRECTORY)
file(MAKE_DIRECTORY "${output_directory}")
file(WRITE "${OUTPUT_FILE}"
"#pragma once

namespace enenra::platform::build_identity {
inline constexpr char kDateUtc[] = \"${build_date_utc}\";
inline constexpr char kTimeUtc[] = \"${build_time_utc}\";
}  // namespace enenra::platform::build_identity
")
