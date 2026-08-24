#!/usr/bin/env bash

set -euo pipefail

readonly project_root="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)"
readonly mode="${1:-quick}"

usage() {
    cat <<'EOF'
Usage: ./tools/check.sh [quick|full]

  quick   Host tests, formatting, embedded/context policy, shell syntax, and diff checks.
  full    Quick checks plus ASan/UBSan, Clang-Tidy, reproducible Web assets, and cached/fresh target validation.
EOF
}

if [[ $# -gt 1 ]]; then
    usage >&2
    exit 2
fi

run_shell_syntax_check() {
    shell_files=()
    while IFS= read -r file; do
        shell_files+=("${file}")
    done < <(find "${project_root}/tools" -maxdepth 1 -type f -name '*.sh' -print | sort)

    if [[ ${#shell_files[@]} -eq 0 ]]; then
        echo "No repository shell scripts found." >&2
        return 1
    fi

    bash -n "${shell_files[@]}"
}

run_quick() {
    "${project_root}/tools/check-host.sh" normal
    "${project_root}/tools/check-format.sh"
    "${project_root}/tools/check-embedded.sh"
    "${project_root}/tools/check-context.sh"
    run_shell_syntax_check
    git -C "${project_root}" diff --check
}

case "${mode}" in
    quick)
        run_quick
        ;;
    full)
        run_quick
        "${project_root}/tools/check-host.sh" sanitized
        "${project_root}/tools/check-static.sh"
        "${project_root}/tools/check-web-assets.sh"
        "${project_root}/tools/check-build-profiles.sh"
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

echo "Repository checks passed (${mode})."
