#!/usr/bin/env bash

set -euo pipefail

readonly project_root="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)"
readonly firmware_root="${project_root}/firmware"
readonly build_directory="${project_root}/build-profile-all-optional"
readonly profile_config="${build_directory}/sdkconfig"
readonly profile_defaults="${firmware_root}/sdkconfig.defaults;${firmware_root}/profiles/all-optional.sdkconfig.defaults"
readonly mode="${1:-incremental}"

usage() {
    cat <<'EOF'
Usage: ./tools/check-optional-target.sh [incremental|clean]

  incremental  Reconfigure and incrementally GCC-build the all-optional ESP32-S3 target profile.
  clean        Remove generated state first; use for release/sign-off or stale-profile diagnosis.
EOF
}

if [[ $# -gt 1 ]]; then
    usage >&2
    exit 2
fi

case "${mode}" in
    incremental) ;;
    clean)
        if [[ -f "${build_directory}/CMakeCache.txt" ]]; then
            "${project_root}/tools/idf.sh" -B "${build_directory}" fullclean
        fi
        rm -f -- "${profile_config}" "${profile_config}.old"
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

"${project_root}/tools/idf.sh" -B "${build_directory}" \
    -D "SDKCONFIG=${profile_config}" \
    -D "SDKCONFIG_DEFAULTS=${profile_defaults}" \
    reconfigure
"${project_root}/tools/idf.sh" -B "${build_directory}" build

if ! rg -q '^CONFIG_ENENRA_SERVICE_NETWORK=y$' "${profile_config}"; then
    echo "The all-optional profile did not enable the network service." >&2
    exit 1
fi
if ! rg -q '^CONFIG_ENENRA_STORAGE_HMAC_PROTECTION=y$' "${profile_config}" ||
    ! rg -q '^CONFIG_ENENRA_STORAGE_HMAC_KEY_ID=0$' "${profile_config}"; then
    echo "The all-optional profile did not compile the protected project-NVS path." >&2
    exit 1
fi
if rg -q '^CONFIG_NVS_ENCRYPTION=y$' "${profile_config}"; then
    echo "The project HMAC profile must not enable implicit/default NVS encryption." >&2
    exit 1
fi
if ! rg -q 'components/network_service/network_service/network_runtime\.cpp' \
    "${build_directory}/build.ninja" ||
    ! rg -q 'main/platform/network/esp_wifi_platform\.cpp' "${build_directory}/build.ninja"; then
    echo "The all-optional target graph does not compile the network runtime and adapter." >&2
    exit 1
fi
if ! rg -q 'components/ssd1306_summary/ssd1306_bootstrap/ssd1306_bootstrap\.cpp' \
    "${build_directory}/build.ninja"; then
    echo "The all-optional target graph does not compile the local bootstrap projection." >&2
    exit 1
fi
if ! rg -q 'esp-idf/esp_wifi/libesp_wifi\.a' "${build_directory}/build.ninja" ||
    ! rg -q 'esp-idf/esp_netif/libesp_netif\.a' "${build_directory}/build.ninja"; then
    echo "The all-optional target graph does not contain the expected Wi-Fi/IP dependencies." >&2
    exit 1
fi
if ! rg -q 'main/platform/project_nvs_partition\.cpp' "${build_directory}/build.ninja" ||
    ! rg -q 'nvs_sec_provider_register_hmac' "${build_directory}/enenra.map" ||
    ! rg -q 'nvs_flash_secure_init_partition' "${build_directory}/enenra.map"; then
    echo "The all-optional target graph does not contain protected project-NVS initialization." >&2
    exit 1
fi

image_bytes="$(wc -c < "${build_directory}/enenra.bin" | tr -d ' ')"
echo "All-optional target profile passed (${mode}, image=${image_bytes} B)."
