#!/usr/bin/env bash

set -euo pipefail

project_root="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)"
readonly project_root
source "${project_root}/tools/require-ripgrep.sh"
mode="quick"
verbose=false
metrics=false
clean_requested=false
mode_was_set=false
check_log=""
preserve_check_log=false
stage_count=0
total_stage_ms=0
gate_started_ms=0

usage() {
    cat <<'EOF'
Usage: ./tools/check.sh [quick|full] [--clean] [--verbose] [--metrics]

  quick   Host tests, formatting, embedded/context policy and diff checks.
  full    Add tool tests, portability, shell syntax, ASan/UBSan, Clang-Tidy, reproducible Web assets, an incremental
          ordinary target build, and fingerprint-selected profile validation.
  --clean Clean maintained outputs and force fresh target/profile validation. Valid only with full.
  --verbose
          Stream native child-process output. By default, successful stages produce one line; a failed
          stage prints a bounded tail and preserves its complete temporary log.
  --metrics
          Add per-stage and total elapsed time.
EOF
}

for argument in "$@"; do
    case "${argument}" in
        quick | full)
            if [[ "${mode_was_set}" == true ]]; then
                usage >&2
                exit 2
            fi
            mode="${argument}"
            mode_was_set=true
            ;;
        --verbose)
            verbose=true
            ;;
        --metrics)
            metrics=true
            ;;
        --clean)
            clean_requested=true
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
done

if [[ "${clean_requested}" == true && "${mode}" != full ]]; then
    echo "--clean is valid only with the full gate." >&2
    exit 2
fi

monotonic_ms() {
    python3 -c 'import time; print(time.monotonic_ns() // 1000000)'
}

if [[ "${metrics}" == true ]]; then
    gate_started_ms="$(monotonic_ms)"
fi

cleanup() {
    if [[ -n "${check_log}" && "${preserve_check_log}" == false ]]; then
        rm -f -- "${check_log}"
    fi
}
trap cleanup EXIT

run_step() {
    local label="$1" status=0 started_ms=0 elapsed_ms timing=""
    shift
    if [[ "${metrics}" == true ]]; then
        started_ms="$(monotonic_ms)"
    fi
    if [[ "${verbose}" == true ]]; then
        echo "==> ${label}"
        "$@" || status=$?
    else
        if [[ -z "${check_log}" ]]; then
            check_log="$(mktemp "${TMPDIR:-/tmp}/enenra-check.XXXXXX")"
        fi
        printf '%-42s' "${label}"
        {
            printf 'stage: %s\ncommand:' "${label}"
            printf ' %q' "$@"
            printf '\n\n'
            "$@" || status=$?
        } > "${check_log}" 2>&1
    fi
    if [[ "${metrics}" == true ]]; then
        elapsed_ms=$(( $(monotonic_ms) - started_ms ))
        stage_count=$((stage_count + 1))
        total_stage_ms=$((total_stage_ms + elapsed_ms))
        timing=" ${elapsed_ms}ms"
    fi
    if [[ "${status}" == 0 ]]; then
        echo "PASS${timing}"
        if [[ "${verbose}" == false && "${label}" == "Context policy" ]]; then
            awk '/^Context warning:/' "${check_log}"
        elif [[ "${verbose}" == false && "${metrics}" == true && "${label}" == "Clang-Tidy" ]]; then
            tail -n 1 "${check_log}"
        fi
        return 0
    fi
    echo "FAIL (${status})${timing}" >&2
    if [[ "${verbose}" == false ]]; then
        preserve_check_log=true
        echo "--- Last 120 lines of ${label} ---" >&2
        tail -n 120 "${check_log}" >&2
        echo "--- Complete log: ${check_log} ---" >&2
    fi
    return "${status}"
}

run_shell_syntax_check() {
    local file
    local -a shell_files=()
    while IFS= read -r file; do
        shell_files+=("${file}")
    done < <(find "${project_root}/tools" -maxdepth 1 -type f -name '*.sh' -print | sort)

    if [[ ${#shell_files[@]} -eq 0 ]]; then
        echo "No repository shell scripts found." >&2
        return 1
    fi

    for file in "${shell_files[@]}"; do
        bash -n "${file}" || return 1
    done
}

if [[ "${clean_requested}" == true ]]; then
    run_step "Generated-output cleanup" "${project_root}/tools/clean.sh"
fi

run_step "Host tests" "${project_root}/tools/check-host.sh" normal
run_step "Formatting" "${project_root}/tools/check-format.sh"
run_step "Embedded policy" "${project_root}/tools/check-embedded.sh"
run_step "Context policy" "${project_root}/tools/check-context.sh"
run_step "Patch whitespace" git -C "${project_root}" diff --check
run_step "Staged whitespace" git -C "${project_root}" diff --cached --check

if [[ "${mode}" == full ]]; then
    run_step "Tool portability" python3 "${project_root}/tools/check-tool-portability.py"
    run_step "Python tool tests" python3 -m unittest discover -s "${project_root}/tools/tests" -p 'test_*.py'
    run_step "Shell syntax" run_shell_syntax_check
    run_step "Sanitized host tests" "${project_root}/tools/check-host.sh" sanitized
    run_step "Clang-Tidy" "${project_root}/tools/check-static.sh"
    run_step "Reproducible Web assets" "${project_root}/tools/check-web-assets.sh"
    run_step "Ordinary target" "${project_root}/tools/idf.sh" build
    if [[ "${clean_requested}" == true ]]; then
        run_step "Protected-storage target" "${project_root}/tools/check-protected-target.sh" clean
        run_step "Driver target profiles" "${project_root}/tools/check-build-profiles.sh" measure
    else
        run_step "Protected-storage target" "${project_root}/tools/check-protected-target.sh" auto
        run_step "Driver target profiles" "${project_root}/tools/check-build-profiles.sh" built
    fi
fi

if [[ "${mode}" == full && "${verbose}" == false ]]; then
    printf 'Images: default=%s B, protected-storage=%s B, no-sensors=%s B\n' \
        "$(wc -c < "${project_root}/firmware/build/enenra.bin" | tr -d ' ')" \
        "$(wc -c < "${project_root}/build-profile-protected-storage/enenra.bin" | tr -d ' ')" \
        "$(wc -c < "${project_root}/build-profile-no-sensors/enenra.bin" | tr -d ' ')"
fi
if [[ "${metrics}" == true ]]; then
    gate_elapsed_ms=$(( $(monotonic_ms) - gate_started_ms ))
    printf 'Metrics: stages=%d stage_elapsed=%dms gate_elapsed=%dms\n' \
        "${stage_count}" "${total_stage_ms}" "${gate_elapsed_ms}"
fi
echo "Repository checks passed (${mode})."
