# ENG-CHECK-OUTPUT-01

Completed: 2026-08-25

Scope: engineering workflow and host validation efficiency.

## Outcome

`./tools/check.sh quick` and `./tools/check.sh full` now emit one fixed-width result line per successful
stage rather than forwarding CMake, Ninja, CTest, npm, ESP-IDF, and Clang-Tidy progress. `--verbose`
restores native streaming when explicitly requested. A failed stage returns the original status, prints
only its last 120 log lines, and preserves the complete temporary log path for focused inspection.

Focused scripts remain the diagnostic surface, but the formerly exceptional `check-static.sh` is also
concise by default because the official parallel runner prints one complete command and warning count for
every translation unit. Its `--verbose` flag restores that stream and its failure path follows the same
bounded-tail/preserved-log contract.

Static analysis now uses the pinned Espressif LLVM toolchain's official `run-clang-tidy -j 0`; zero selects
all logical CPUs. A constrained host may set `ENENRA_CLANG_TIDY_JOBS` to a positive limit. The maintained
checks, warnings-as-errors policy, project header/source filters, and compilation database are unchanged.

## Cost and evidence

- Target cost: zero flash, RAM, CPU, or runtime change.
- Host cost: one temporary text log during each concise stage; successful logs are deleted and only a failed
  stage log is retained. Parallel analysis temporarily uses up to the host's logical CPU count.
- Focused Clang-Tidy processed 54 project translation units in about 11 seconds of analysis after configure,
  instead of the previous roughly two-minute sequential portion.
- The clean `./tools/check.sh full` passed with bounded output, including 22 normal and sanitized tests,
  all 54 Clang-Tidy units, protected-storage, reproducible Web assets, and fresh target profiles.
- Default/protected-storage/no-sensors images remain 1,000,336 / 1,009,424 / 925,264 bytes.
- The final concise focused Clang-Tidy command and `./tools/check.sh quick` passed. No firmware was flashed.
