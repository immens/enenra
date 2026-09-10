#!/usr/bin/env bash

set -euo pipefail

readonly project_root="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)"
readonly firmware_root="${project_root}/firmware"
readonly build_directory="${project_root}/build-profile-protected-storage"
readonly profile_config="${build_directory}/sdkconfig"
readonly profile_defaults="${firmware_root}/sdkconfig.defaults;${firmware_root}/sdkconfig.ordinary.defaults;${firmware_root}/profiles/protected-storage.sdkconfig.defaults"
readonly profile_stamp_name=".enenra-protected-contract.sha256"
readonly mode="${1:-auto}"

usage() {
    cat <<'EOF'
Usage: ./tools/check-protected-target.sh [auto|incremental|clean]

  auto         Rebuild only when protected-profile-sensitive inputs changed; otherwise reuse evidence.
  incremental  Force an incremental reconfigure and GCC build of the protected-storage profile.
  clean        Remove generated state first; use for release/sign-off or stale-profile diagnosis.
EOF
}

if [[ $# -gt 1 ]]; then
    usage >&2
    exit 2
fi

case "${mode}" in
    auto) ;;
    incremental) ;;
    clean)
        if [[ -f "${build_directory}/CMakeCache.txt" ]]; then
            "${project_root}/tools/idf.sh" -B "${build_directory}" fullclean
        fi
        rm -f -- "${profile_config}" "${profile_config}.old" \
            "${build_directory}/${profile_stamp_name}"
        ;;
    -h | --help)
        usage
        exit 0
        ;;
    *)
        usage >&2
        exit 2
        ;;
esac

compute_profile_fingerprint() {
    local file
    local idf_version
    local -a inputs=(
        "${firmware_root}/CMakeLists.txt"
        "${firmware_root}/dependencies.lock"
        "${firmware_root}/partitions.csv"
        "${firmware_root}/sdkconfig.defaults"
        "${firmware_root}/sdkconfig.ordinary.defaults"
        "${firmware_root}/profiles/protected-storage.sdkconfig.defaults"
        "${firmware_root}/main/platform/project_nvs_partition.cpp"
        "${firmware_root}/main/platform/diagnostics/platform_diagnostics.cpp"
        "${project_root}/tools/check-protected-target.sh"
        "${project_root}/tools/idf.sh"
    )

    while IFS= read -r file; do
        inputs+=("${file}")
    done < <(
        find "${firmware_root}/core" "${firmware_root}/shared" "${firmware_root}/services" \
            "${firmware_root}/presentation" "${firmware_root}/drivers" "${firmware_root}/main" \
            "${firmware_root}/profiles" -type f \
            \( -name 'CMakeLists.txt' -o -name 'Kconfig*' -o -name '*.cmake' \
            -o -name '*.sdkconfig.defaults' \) -print | sort
    )

    idf_version="$("${project_root}/tools/idf.sh" --version)"
    python3 - "${project_root}" "${idf_version}" "${inputs[@]}" <<'PY'
import hashlib
from pathlib import Path
import sys

project_root = Path(sys.argv[1])
idf_version = sys.argv[2]
inputs = (Path(value) for value in sys.argv[3:])
manifest = hashlib.sha256()
manifest.update(b"idf-version\n")
manifest.update(idf_version.encode("utf-8"))
manifest.update(b"\nprotected-profile-inputs\n")
for path in inputs:
    relative = path.relative_to(project_root).as_posix()
    digest = hashlib.sha256(path.read_bytes()).hexdigest()
    manifest.update(f"{relative} {digest}\n".encode("utf-8"))
print(manifest.hexdigest())
PY
}

profile_cache_valid() {
    local recorded_fingerprint
    local required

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
}

readonly profile_fingerprint="$(compute_profile_fingerprint)"
refresh_profile=true
if [[ "${mode}" == auto ]] && profile_cache_valid; then
    refresh_profile=false
fi

if [[ "${refresh_profile}" == true ]]; then
    rm -f -- "${profile_config}" "${profile_config}.old"
    "${project_root}/tools/idf.sh" -B "${build_directory}" \
        -D "SDKCONFIG=${profile_config}" \
        -D "SDKCONFIG_DEFAULTS=${profile_defaults}" \
        reconfigure
    "${project_root}/tools/idf.sh" -B "${build_directory}" build
else
    echo "Protected-storage contract unchanged; reusing validated target-profile evidence."
fi

if ! rg -q '^CONFIG_ENENRA_STORAGE_HMAC_PROTECTION=y$' "${profile_config}" ||
    ! rg -q '^CONFIG_ENENRA_STORAGE_HMAC_KEY_ID=0$' "${profile_config}"; then
    echo "The protected-storage profile did not compile the protected project-NVS path." >&2
    exit 1
fi
if ! rg -q '^CONFIG_BOOTLOADER_LOG_LEVEL_WARN=y$' "${profile_config}" ||
    ! rg -q '^CONFIG_LOG_DEFAULT_LEVEL_WARN=y$' "${profile_config}" ||
    ! rg -q '^CONFIG_LOG_MAXIMUM_EQUALS_DEFAULT=y$' "${profile_config}" ||
    ! rg -q '^CONFIG_LOG_TAG_LEVEL_IMPL_NONE=y$' "${profile_config}" ||
    rg -q '^CONFIG_LOG_DYNAMIC_LEVEL_CONTROL=y$' "${profile_config}"; then
    echo "The protected-storage profile does not retain the ordinary WARN-only logging contract." >&2
    exit 1
fi
for required in \
    CONFIG_BOOTLOADER_FACTORY_RESET=y \
    CONFIG_BOOTLOADER_NUM_PIN_FACTORY_RESET=8 \
    CONFIG_BOOTLOADER_FACTORY_RESET_PIN_LOW=y \
    'CONFIG_BOOTLOADER_DATA_FACTORY_RESET="enenra_data"' \
    CONFIG_BOOTLOADER_HOLD_TIME_GPIO=3; do
    if ! rg -q "^${required}$" "${profile_config}"; then
        echo "The protected-storage profile does not retain the factory-reset contract (${required})." >&2
        exit 1
    fi
done
if rg -q '^CONFIG_BOOTLOADER_FACTORY_RESET_PIN_HIGH=y$' "${profile_config}" ||
    rg -q '^CONFIG_BOOTLOADER_OTA_DATA_ERASE=y$' "${profile_config}"; then
    echo "The protected-storage profile enables an incompatible factory-reset level or OTA-data erase." >&2
    exit 1
fi
if rg -q '^CONFIG_NVS_ENCRYPTION=y$' "${profile_config}"; then
    echo "The project HMAC profile must not enable implicit/default NVS encryption." >&2
    exit 1
fi
if ! rg -q 'services/network_service/network_service/network_runtime\.cpp' \
    "${build_directory}/build.ninja" ||
    ! rg -q 'main/platform/network/esp_wifi_platform\.cpp' "${build_directory}/build.ninja"; then
    echo "The protected-storage target graph does not compile the network runtime and adapter." >&2
    exit 1
fi
if ! rg -q '^CONFIG_LWIP_SNTP_MAX_SERVERS=3$' "${profile_config}" ||
    rg -q '^CONFIG_LWIP_DHCP_GET_NTP_SRV=y$' "${profile_config}"; then
    echo "The protected-storage profile does not preserve the explicit/default-only SNTP policy." >&2
    exit 1
fi
if ! rg -q 'managed_components/espressif__mdns/.+\.c' "${build_directory}/build.ninja" ||
    ! rg -a -q 'esp_netif_sntp_init' "${build_directory}/esp-idf/network/libnetwork.a" ||
    ! rg -a -q 'mdns_hostname_set' "${build_directory}/esp-idf/network/libnetwork.a"; then
    echo "The protected-storage target graph does not compile mDNS and the SNTP target adapter." >&2
    exit 1
fi
if rg -q 'presentation/ssd1306_summary/[^ ]+\.cpp|main/platform/ssd1306_u8g2\.cpp' \
    "${build_directory}/build.ninja" ||
    rg -q 'u8g2_[A-Za-z0-9_]+' "${build_directory}/enenra.map"; then
    echo "The protected-storage target graph still contains the default-disabled SSD1306 output." >&2
    exit 1
fi
if ! rg -q 'services/trend_history/trend_history/trend_history\.cpp' \
    "${build_directory}/build.ninja" ||
    ! rg -q '_ZN6enenra7history19TrendHistoryService' "${build_directory}/enenra.map"; then
    echo "The protected-storage target graph does not compile and link trend history." >&2
    exit 1
fi
if ! rg -q 'presentation/web_status/web_status/status_api\.cpp' \
    "${build_directory}/build.ninja" ||
    ! rg -q 'presentation/web_status/web_status/platform_diagnostics_api\.cpp' \
        "${build_directory}/build.ninja" ||
    ! rg -q 'main/platform/diagnostics/platform_diagnostics\.cpp' \
        "${build_directory}/build.ninja" ||
    ! rg -q 'presentation/web_status/web_status/configuration_api\.cpp' \
        "${build_directory}/build.ninja" ||
    ! rg -q 'main/platform/web/web_status_http\.cpp' "${build_directory}/build.ninja" ||
    ! rg -q 'build-web-assets/web_assets\.cpp' "${build_directory}/build.ninja" ||
    ! rg -q 'httpd_start' "${build_directory}/enenra.map" ||
    ! rg -q 'stream_station_json' "${build_directory}/enenra.map" ||
    ! rg -q 'stream_platform_diagnostics_json' "${build_directory}/enenra.map" ||
    ! rg -q 'stream_configuration_json' "${build_directory}/enenra.map"; then
    echo "The protected-storage target graph does not compile and link the Web API, assets, and HTTP adapter." >&2
    exit 1
fi
if [[ ! -f "${project_root}/build-web-assets/web_assets.cpp" ]]; then
    echo "The protected-storage target graph did not generate the embedded Web assets." >&2
    exit 1
fi
if ! rg -q 'esp-idf/esp_wifi/libesp_wifi\.a' "${build_directory}/build.ninja" ||
    ! rg -q 'esp-idf/esp_netif/libesp_netif\.a' "${build_directory}/build.ninja"; then
    echo "The protected-storage target graph does not contain the expected Wi-Fi/IP dependencies." >&2
    exit 1
fi
if ! rg -q 'main/platform/project_nvs_partition\.cpp' "${build_directory}/build.ninja" ||
    ! rg -q 'nvs_sec_provider_register_hmac' "${build_directory}/enenra.map" ||
    ! rg -q 'nvs_flash_secure_init_partition' "${build_directory}/enenra.map"; then
    echo "The protected-storage target graph does not contain protected project-NVS initialization." >&2
    exit 1
fi

if [[ "${refresh_profile}" == true ]]; then
    printf '%s\n' "${profile_fingerprint}" > "${build_directory}/${profile_stamp_name}"
fi

image_bytes="$(wc -c < "${build_directory}/enenra.bin" | tr -d ' ')"
web_asset_bytes="$(rg -o 'std::array<std::uint8_t, [0-9]+' \
    "${project_root}/build-web-assets/web_assets.cpp" | awk '{sum += $2} END {print sum + 0}')"
echo "Protected-storage target profile passed (${mode}, refreshed=${refresh_profile}, image=${image_bytes} B, embedded_web=${web_asset_bytes} B)."
