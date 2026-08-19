#!/usr/bin/env bash

set -euo pipefail

readonly project_root="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)"
readonly default_build_directory="${project_root}/build-profile-default"
readonly default_config="${default_build_directory}/sdkconfig"
readonly no_sensors_build_directory="${project_root}/build-profile-no-sensors"
readonly no_sensors_config="${no_sensors_build_directory}/sdkconfig"
readonly default_defaults="${project_root}/sdkconfig.defaults"
readonly no_sensors_defaults="${default_defaults};${project_root}/profiles/no-sensors.sdkconfig.defaults"
readonly components_report="$(mktemp "${TMPDIR:-/tmp}/aqi-size-components.XXXXXX.json")"
readonly files_report="$(mktemp "${TMPDIR:-/tmp}/aqi-size-files.XXXXXX.json")"

cleanup() {
    rm -f -- "${components_report}" "${files_report}"
}
trap cleanup EXIT

for build_directory in "${default_build_directory}" "${no_sensors_build_directory}"; do
    if [[ -f "${build_directory}/CMakeCache.txt" ]]; then
        "${project_root}/tools/idf.sh" -B "${build_directory}" fullclean
    fi
done

"${project_root}/tools/idf.sh" -B "${default_build_directory}" \
    -D "SDKCONFIG=${default_config}" \
    -D "SDKCONFIG_DEFAULTS=${default_defaults}" \
    reconfigure

if ! rg -q '^CONFIG_AQI_DRIVER_SCD41=y$' "${default_config}"; then
    echo "The default profile does not enable CONFIG_AQI_DRIVER_SCD41." >&2
    exit 1
fi

"${project_root}/tools/idf.sh" -B "${default_build_directory}" build

"${project_root}/tools/idf.sh" -B "${no_sensors_build_directory}" \
    -D "SDKCONFIG=${no_sensors_config}" \
    -D "SDKCONFIG_DEFAULTS=${no_sensors_defaults}" \
    reconfigure

if rg -q '^CONFIG_AQI_DRIVER_SCD41=y$' "${no_sensors_config}"; then
    echo "The no-sensors profile unexpectedly enables CONFIG_AQI_DRIVER_SCD41." >&2
    exit 1
fi

"${project_root}/tools/idf.sh" -B "${no_sensors_build_directory}" build

if ! rg -q 'scd41_driver\.cpp|scd41_station\.cpp|scd4x_protocol\.cpp' \
    "${default_build_directory}/build.ninja"; then
    echo "The default target graph does not contain the enabled SCD41 sources." >&2
    exit 1
fi

if rg -q 'scd41_driver\.cpp|scd41_station\.cpp|scd4x_protocol\.cpp' \
    "${no_sensors_build_directory}/build.ninja"; then
    echo "SCD41 sources remain in the no-sensors target graph." >&2
    exit 1
fi

"${project_root}/tools/idf.sh" -B "${default_build_directory}" size-components \
    --format json2 \
    --diff "${no_sensors_build_directory}/esp32_aqi_station.map" \
    --output-file "${components_report}"
"${project_root}/tools/idf.sh" -B "${default_build_directory}" size-files \
    --format json2 \
    --diff "${no_sensors_build_directory}/esp32_aqi_station.map" \
    --output-file "${files_report}"
python3 "${project_root}/tools/report-size.py" \
    --enabled-bin "${default_build_directory}/esp32_aqi_station.bin" \
    --disabled-bin "${no_sensors_build_directory}/esp32_aqi_station.bin" \
    --build-directory "${default_build_directory}" \
    --components "${components_report}" \
    --files "${files_report}"
echo "Optional-component build-profile checks passed."
