#!/usr/bin/env bash

set -euo pipefail

project_root="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)"
readonly project_root
source "${project_root}/tools/require-ripgrep.sh"
readonly web_root="${project_root}/firmware/web"
readonly first_root="$(mktemp -d "${TMPDIR:-/tmp}/enenra-web-first.XXXXXX")"
readonly second_root="$(mktemp -d "${TMPDIR:-/tmp}/enenra-web-second.XXXXXX")"

cleanup() {
    rm -rf -- "${first_root}" "${second_root}"
}
trap cleanup EXIT

build_assets() {
    local output_root="$1"
    ENENRA_WEB_DIST="${output_root}/dist" \
        ENENRA_WEB_EMBED_CPP="${output_root}/web_assets.cpp" \
        npm run bundle >/dev/null
}

cd "${web_root}"
npm ci --ignore-scripts --no-audit --no-fund --prefer-offline
npm run check
node scripts/test-api-read.mjs
node scripts/test-web-observation.mjs
node scripts/test-history-metric-choices.mjs
build_assets "${first_root}"
node scripts/test-embedded-assets.mjs "${first_root}/dist"
build_assets "${second_root}"

cd "${project_root}/firmware/presentation/icons"
npm ci --ignore-scripts --no-audit --no-fund --prefer-offline
python3 "${project_root}/tools/generate-icons.py" --output "${first_root}/build-icons" --display
python3 "${project_root}/tools/generate-icons.py" --output "${second_root}/build-icons" --display

if ! cmp -s "${first_root}/web_assets.cpp" "${second_root}/web_assets.cpp" ||
    ! diff -qr "${first_root}/dist" "${second_root}/dist" >/dev/null ||
    ! diff -qr "${first_root}/build-design-tokens" "${second_root}/build-design-tokens" >/dev/null ||
    ! diff -qr "${first_root}/build-icons" "${second_root}/build-icons" >/dev/null; then
    echo "The pinned Web build did not produce byte-identical assets twice." >&2
    exit 1
fi

embedded_bytes="$(rg -o 'std::array<std::uint8_t, [0-9]+' \
    "${first_root}/web_assets.cpp" | awk '{sum += $2} END {print sum + 0}')"
echo "Web checks passed (byte-identical double build, embedded=${embedded_bytes} B)."
