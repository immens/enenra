#!/usr/bin/env bash

set -euo pipefail

readonly project_root="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)"
readonly firmware_root="${project_root}/firmware"
readonly mode="${1:-auto}"
readonly default_build_directory="${project_root}/build-profile-default"
readonly default_config="${default_build_directory}/sdkconfig"
readonly no_sensors_build_directory="${project_root}/build-profile-no-sensors"
readonly no_sensors_config="${no_sensors_build_directory}/sdkconfig"
readonly default_defaults="${firmware_root}/sdkconfig.defaults"
readonly no_sensors_defaults="${default_defaults};${firmware_root}/profiles/no-sensors.sdkconfig.defaults"
readonly profile_stamp_name=".enenra-profile-contract.sha256"

usage() {
    cat <<'EOF'
Usage: ./tools/check-build-profiles.sh [auto|measure]

  auto     Rebuild both profiles and report their exact delta only when profile-sensitive inputs changed.
           Otherwise build the default profile incrementally and reuse validated exclusion evidence.
  measure  Force clean paired profile builds and exact component/file resource attribution.
EOF
}

if [[ $# -gt 1 ]]; then
    usage >&2
    exit 2
fi

case "${mode}" in
    auto | measure) ;;
    -h | --help)
        usage
        exit 0
        ;;
    *)
        usage >&2
        exit 2
        ;;
esac

readonly components_report="$(mktemp "${TMPDIR:-/tmp}/enenra-size-components.XXXXXX.json")"
readonly files_report="$(mktemp "${TMPDIR:-/tmp}/enenra-size-files.XXXXXX.json")"

cleanup() {
    rm -f -- "${components_report}" "${files_report}"
}
trap cleanup EXIT

compute_profile_fingerprint() {
    local file
    local relative
    local -a inputs=()

    for file in \
        "${firmware_root}/CMakeLists.txt" \
        "${firmware_root}/sdkconfig.defaults" \
        "${firmware_root}/partitions.csv" \
        "${firmware_root}/main/station/sensor_station.cpp" \
        "${firmware_root}/main/station/station_profile.h" \
        "${project_root}/tools/check-build-profiles.sh" \
        "${project_root}/tools/check-driver-integration.py" \
        "${project_root}/tools/idf.sh"; do
        if [[ -f "${file}" ]]; then
            inputs+=("${file}")
        fi
    done

    while IFS= read -r file; do
        inputs+=("${file}")
    done < <(
        find "${firmware_root}/components" "${firmware_root}/drivers" "${firmware_root}/main" \
            "${firmware_root}/profiles" -type f \
            \( -name 'CMakeLists.txt' -o -name 'Kconfig*' -o -name '*.cmake' \
            -o -name '*.sdkconfig.defaults' \) -print | sort
    )

    {
        printf 'idf-version\n'
        "${project_root}/tools/idf.sh" --version
        printf 'profile-inputs\n'
        for file in "${inputs[@]}"; do
            relative="${file#"${project_root}/"}"
            printf '%s ' "${relative}"
            shasum -a 256 "${file}" | awk '{print $1}'
        done
    } | shasum -a 256 | awk '{print $1}'
}

profile_cache_valid() {
    local build_directory
    local recorded_fingerprint
    local required

    for build_directory in "${default_build_directory}" "${no_sensors_build_directory}"; do
        if [[ ! -f "${build_directory}/${profile_stamp_name}" ]]; then
            return 1
        fi
        IFS= read -r recorded_fingerprint < "${build_directory}/${profile_stamp_name}"
        if [[ "${recorded_fingerprint}" != "${profile_fingerprint}" ]]; then
            return 1
        fi
        for required in sdkconfig build.ninja enenra.map enenra.bin; do
            if [[ ! -f "${build_directory}/${required}" ]]; then
                return 1
            fi
        done
    done
}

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

assert_main_task_stack() {
    local config="$1"
    if ! rg -q '^CONFIG_ESP_MAIN_TASK_STACK_SIZE=8192$' "${config}"; then
        echo "${config} does not retain the measured 8192-byte station/main-task stack." >&2
        exit 1
    fi
}

assert_partition_profile() {
    local config="$1"
    if ! rg -q '^CONFIG_PARTITION_TABLE_CUSTOM=y$' "${config}" ||
        ! rg -q '^CONFIG_PARTITION_TABLE_FILENAME="partitions.csv"$' "${config}"; then
        echo "${config} does not select the maintained custom partition table." >&2
        exit 1
    fi
}

assert_profile_contract() {
    if ! rg -q '^CONFIG_ENENRA_SENSOR_STATION=y$' "${default_config}"; then
        echo "The default profile did not derive CONFIG_ENENRA_SENSOR_STATION." >&2
        exit 1
    fi
    if ! rg -q '^CONFIG_ENENRA_OUTPUT_RGB=y$' "${default_config}"; then
        echo "The default profile did not enable the RGB output." >&2
        exit 1
    fi
    if ! rg -q '^CONFIG_ENENRA_OUTPUT_SSD1306=y$' "${default_config}"; then
        echo "The default profile did not enable the temporary SSD1306 output." >&2
        exit 1
    fi
    if ! rg -q '^CONFIG_ENENRA_RGB_BRIGHTNESS_LEVEL=3$' "${default_config}"; then
        echo "The default profile did not retain the accepted bright RGB bench level." >&2
        exit 1
    fi
    if rg -q '^CONFIG_ENENRA_SENSOR_STATION=y$' "${no_sensors_config}"; then
        echo "The no-sensors profile unexpectedly enables CONFIG_ENENRA_SENSOR_STATION." >&2
        exit 1
    fi
    if rg -q '^CONFIG_ENENRA_OUTPUT_RGB=y$' "${no_sensors_config}"; then
        echo "The minimal no-sensors profile unexpectedly enables the RGB output." >&2
        exit 1
    fi
    if rg -q '^CONFIG_ENENRA_OUTPUT_SSD1306=y$' "${no_sensors_config}"; then
        echo "The minimal no-sensors profile unexpectedly enables the temporary SSD1306 output." >&2
        exit 1
    fi
    local connected_symbol
    for connected_symbol in ENENRA_SERVICE_NETWORK ENENRA_SERVICE_HISTORY ENENRA_SERVICE_WEB_STATUS; do
        if ! rg -q "^CONFIG_${connected_symbol}=y$" "${default_config}"; then
            echo "The default development profile did not enable CONFIG_${connected_symbol}." >&2
            exit 1
        fi
        if rg -q "^CONFIG_${connected_symbol}=y$" "${no_sensors_config}"; then
            echo "The minimal no-sensors profile unexpectedly enables CONFIG_${connected_symbol}." >&2
            exit 1
        fi
    done
    if rg -q '^CONFIG_ENENRA_STORAGE_HMAC_PROTECTION=y$' "${default_config}"; then
        echo "The ordinary development profile unexpectedly enables HMAC protection." >&2
        exit 1
    fi
    assert_diagnostic_baud "${default_config}"
    assert_diagnostic_baud "${no_sensors_config}"
    assert_main_task_stack "${default_config}"
    assert_main_task_stack "${no_sensors_config}"
    assert_partition_profile "${default_config}"
    assert_partition_profile "${no_sensors_config}"

    if ! rg -q 'components/rgb_status/rgb_status/rgb_led.cpp' \
        "${default_build_directory}/build.ninja"; then
        echo "The default graph does not compile the RGB adapter." >&2
        exit 1
    fi
    if rg -q 'components/rgb_status/rgb_status/(rgb_led|rgb_status)\.cpp' \
        "${no_sensors_build_directory}/build.ninja"; then
        echo "The minimal graph still compiles the disabled RGB implementation." >&2
        exit 1
    fi
    if ! rg -q 'components/ssd1306_summary/ssd1306_summary/ssd1306_summary\.cpp' \
        "${default_build_directory}/build.ninja" ||
        ! rg -q 'main/platform/ssd1306_u8g2\.cpp' "${default_build_directory}/build.ninja"; then
        echo "The default graph does not compile the temporary SSD1306 output." >&2
        exit 1
    fi
    if rg -q 'components/ssd1306_summary/ssd1306_summary/ssd1306_summary\.cpp|platform/ssd1306_u8g2\.cpp' \
        "${no_sensors_build_directory}/build.ninja"; then
        echo "The minimal graph still compiles the disabled SSD1306 implementation." >&2
        exit 1
    fi
    if rg -q 'u8g2_[A-Za-z0-9_]+' "${no_sensors_build_directory}/enenra.map"; then
        echo "The minimal image still links U8g2 symbols." >&2
        exit 1
    fi
    if ! rg -q 'components/network_service/network_service/network_runtime\.cpp' \
        "${default_build_directory}/build.ninja" ||
        ! rg -q 'components/network_service/network_service/captive_dns\.cpp' \
        "${default_build_directory}/build.ninja" ||
        ! rg -q 'components/ssd1306_summary/ssd1306_bootstrap/ssd1306_bootstrap\.cpp' \
        "${default_build_directory}/build.ninja" ||
        ! rg -q 'main/platform/network/captive_dns_responder\.cpp' \
        "${default_build_directory}/build.ninja" ||
        ! rg -q 'main/platform/network/esp_wifi_platform\.cpp' \
        "${default_build_directory}/build.ninja"; then
        echo "The default development graph does not compile network runtime, captive DNS, bootstrap, and adapter." >&2
        exit 1
    fi
    if rg -q 'components/network_service/network_service/(captive_dns|network_(configuration|profile|runtime|transition))\.cpp|components/ssd1306_summary/ssd1306_bootstrap/ssd1306_bootstrap\.cpp|main/platform/network/(captive_dns_responder|esp_wifi_platform)\.cpp' \
        "${no_sensors_build_directory}/build.ninja"; then
        echo "The minimal graph still compiles the disabled network policy or bootstrap projection." >&2
        exit 1
    fi
    if ! rg -q 'esp_wifi_init|esp_netif_init|esp_netif_sntp_init|mdns_init' \
        "${default_build_directory}/enenra.map"; then
        echo "The default development image does not link the Wi-Fi/IP/discovery dependency closure." >&2
        exit 1
    fi
    if ! rg -q '_ZN6enenra7network14NetworkRuntime10initialize' \
        "${default_build_directory}/enenra.map" ||
        ! rg -q '_ZN6enenra7station15EspWifiPlatform10initialize' \
        "${default_build_directory}/enenra.map"; then
        echo "The default development image does not compose the network runtime and target adapter." >&2
        exit 1
    fi
    if rg -q 'esp_wifi_init|esp_netif_init|esp_netif_sntp_init|mdns_init' \
        "${no_sensors_build_directory}/enenra.map"; then
        echo "The minimal image still links the disabled Wi-Fi/IP/discovery dependency closure." >&2
        exit 1
    fi
    if rg -q '_ZN6enenra7network14NetworkRuntime10initialize|_ZN6enenra7station15EspWifiPlatform10initialize' \
        "${no_sensors_build_directory}/enenra.map"; then
        echo "The minimal image still composes the disabled network runtime or target adapter." >&2
        exit 1
    fi
    if ! rg -q 'components/trend_history/trend_history/trend_history\.cpp' \
        "${default_build_directory}/build.ninja" ||
        ! rg -q '_ZN6enenra7history19TrendHistoryService' \
        "${default_build_directory}/enenra.map"; then
        echo "The default development graph does not compile and link trend history." >&2
        exit 1
    fi
    if rg -q 'components/trend_history/trend_history/trend_history\.cpp' \
        "${no_sensors_build_directory}/build.ninja" ||
        rg -q '_ZN6enenra7history19TrendHistoryService' \
        "${no_sensors_build_directory}/enenra.map"; then
        echo "The minimal image still contains disabled trend history." >&2
        exit 1
    fi
    if ! rg -q 'components/web_status/web_status/status_api\.cpp' \
        "${default_build_directory}/build.ninja" ||
        ! rg -q 'main/platform/web/web_status_http\.cpp' "${default_build_directory}/build.ninja" ||
        ! rg -q 'build-web-assets/web_assets\.cpp' "${default_build_directory}/build.ninja" ||
        ! rg -q 'httpd_start|httpd_register_err_handler|stream_station_json|_ZN6enenra3web19start_status_server' \
        "${default_build_directory}/enenra.map"; then
        echo "The default development graph does not compile and link the Web status/HTTP captive graph." >&2
        exit 1
    fi
    if rg -q 'components/web_status/web_status/status_api\.cpp|main/platform/web/web_status_http\.cpp|build-web-assets/web_assets\.cpp' \
        "${no_sensors_build_directory}/build.ninja" ||
        rg -q 'httpd_start|httpd_register_err_handler|stream_station_json|_ZN6enenra3web19start_status_server' \
        "${no_sensors_build_directory}/enenra.map"; then
        echo "The minimal image still contains the disabled Web status/HTTP graph." >&2
        exit 1
    fi

    python3 "${project_root}/tools/check-driver-integration.py" \
        --default-config "${default_config}" \
        --no-sensors-config "${no_sensors_config}" \
        --default-build-ninja "${default_build_directory}/build.ninja" \
        --no-sensors-build-ninja "${no_sensors_build_directory}/build.ninja"
}

clean_and_build_profiles() {
    local build_directory

    for build_directory in "${default_build_directory}" "${no_sensors_build_directory}"; do
        if [[ -f "${build_directory}/CMakeCache.txt" ]]; then
            "${project_root}/tools/idf.sh" -B "${build_directory}" fullclean
        fi
        rm -f -- "${build_directory}/sdkconfig" "${build_directory}/sdkconfig.old" \
            "${build_directory}/${profile_stamp_name}"
    done

    "${project_root}/tools/idf.sh" -B "${default_build_directory}" \
        -D "SDKCONFIG=${default_config}" \
        -D "SDKCONFIG_DEFAULTS=${default_defaults}" \
        reconfigure
    "${project_root}/tools/idf.sh" -B "${default_build_directory}" build

    "${project_root}/tools/idf.sh" -B "${no_sensors_build_directory}" \
        -D "SDKCONFIG=${no_sensors_config}" \
        -D "SDKCONFIG_DEFAULTS=${no_sensors_defaults}" \
        reconfigure
    "${project_root}/tools/idf.sh" -B "${no_sensors_build_directory}" build
}

report_profile_size() {
    "${project_root}/tools/idf.sh" -B "${default_build_directory}" size-components \
        --format json2 \
        --diff "${no_sensors_build_directory}/enenra.map" \
        --output-file "${components_report}"
    "${project_root}/tools/idf.sh" -B "${default_build_directory}" size-files \
        --format json2 \
        --diff "${no_sensors_build_directory}/enenra.map" \
        --output-file "${files_report}"
    python3 "${project_root}/tools/report-size.py" \
        --enabled-bin "${default_build_directory}/enenra.bin" \
        --disabled-bin "${no_sensors_build_directory}/enenra.bin" \
        --build-directory "${default_build_directory}" \
        --components "${components_report}" \
        --files "${files_report}"
}

readonly profile_fingerprint="$(compute_profile_fingerprint)"
fresh_profiles=false

if [[ "${mode}" == "measure" ]] || ! profile_cache_valid; then
    fresh_profiles=true
    echo "Profile-sensitive inputs changed or exact measurement was requested; rebuilding both profiles."
    clean_and_build_profiles
else
    echo "Profile contract unchanged; building the default profile incrementally."
    "${project_root}/tools/idf.sh" -B "${default_build_directory}" build
fi

assert_profile_contract

if [[ "${fresh_profiles}" == true ]]; then
    report_profile_size
    printf '%s\n' "${profile_fingerprint}" > "${default_build_directory}/${profile_stamp_name}"
    printf '%s\n' "${profile_fingerprint}" > "${no_sensors_build_directory}/${profile_stamp_name}"
else
    echo "Paired resource attribution reused; run './tools/check-build-profiles.sh measure' to refresh it."
fi

echo "Optional-component build-profile checks passed (${mode})."
