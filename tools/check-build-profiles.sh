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

assert_diagnostic_baud() {
    local config="$1"
    local symbol
    for symbol in CONFIG_ESP_CONSOLE_UART_BAUDRATE CONFIG_ESPTOOLPY_MONITOR_BAUD; do
        if ! rg -q "^${symbol}=576000$" "${config}"; then
            echo "${config} does not fix ${symbol} at 576000." >&2
            exit 1
        fi
    done
}

assert_partition_profile() {
    local config="$1"
    if ! rg -q '^CONFIG_PARTITION_TABLE_CUSTOM=y$' "${config}" ||
        ! rg -q '^CONFIG_PARTITION_TABLE_FILENAME="partitions.csv"$' "${config}"; then
        echo "${config} does not select the maintained custom partition table." >&2
        exit 1
    fi
}

for build_directory in "${default_build_directory}" "${no_sensors_build_directory}"; do
    if [[ -f "${build_directory}/CMakeCache.txt" ]]; then
        "${project_root}/tools/idf.sh" -B "${build_directory}" fullclean
    fi
    rm -f -- "${build_directory}/sdkconfig" "${build_directory}/sdkconfig.old"
done

"${project_root}/tools/idf.sh" -B "${default_build_directory}" \
    -D "SDKCONFIG=${default_config}" \
    -D "SDKCONFIG_DEFAULTS=${default_defaults}" \
    reconfigure

if ! rg -q '^CONFIG_AQI_SENSOR_STATION=y$' "${default_config}"; then
    echo "The default profile did not derive CONFIG_AQI_SENSOR_STATION." >&2
    exit 1
fi
assert_diagnostic_baud "${default_config}"
assert_partition_profile "${default_config}"

"${project_root}/tools/idf.sh" -B "${default_build_directory}" build

"${project_root}/tools/idf.sh" -B "${no_sensors_build_directory}" \
    -D "SDKCONFIG=${no_sensors_config}" \
    -D "SDKCONFIG_DEFAULTS=${no_sensors_defaults}" \
    reconfigure

if rg -q '^CONFIG_AQI_SENSOR_STATION=y$' "${no_sensors_config}"; then
    echo "The no-sensors profile unexpectedly enables CONFIG_AQI_SENSOR_STATION." >&2
    exit 1
fi
assert_diagnostic_baud "${no_sensors_config}"
assert_partition_profile "${no_sensors_config}"

"${project_root}/tools/idf.sh" -B "${no_sensors_build_directory}" build

python3 "${project_root}/tools/check-driver-integration.py" \
    --default-config "${default_config}" \
    --no-sensors-config "${no_sensors_config}" \
    --default-build-ninja "${default_build_directory}/build.ninja" \
    --no-sensors-build-ninja "${no_sensors_build_directory}/build.ninja"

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
