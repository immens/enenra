# ENG-BUILD-COMPOSITION-01

Completed: 2026-08-25

Scope: engineering/build policy and the accepted fixed product composition described by `DEC-130`.

## Outcome

Network, history, Web, RGB, diagnostics, configuration, inventory, and station composition are now mandatory
parts of the product source graph. Only sensor-driver families and the temporary SSD1306 projection retain
functional Kconfig inclusion flags. HMAC-backed project NVS remains an independent security profile rather
than a product-module selector. The `no-sensors` profile therefore keeps the product shell while excluding
all five maintained sensor drivers and the OLED.

`./tools/clean.sh` provides one guarded repository cleanup entry point. It delegates recognized ESP-IDF build
trees to the pinned `idf.py fullclean`, uses a narrowly enumerated fallback only for interrupted configure
trees without a CMake cache, invokes CMake clean targets for host builds, and removes reproducibly generated
Web output. `./tools/check.sh full` starts with this cleanup and validates the project from generated-output
absence through host, static, Web, and fresh target-profile checks.

The clean build exposed and fixed three previously cached assumptions: a zero-endpoint `no-sensors` profile
could not instantiate its array, the disabled OLED still compiled one target source, and a mandatory Web
component declared its source glob before ESP-IDF component registration. These paths now work from an empty
build tree.

## ESP-IDF process-list constraint

On macOS under the sandbox, ESP-IDF Component Manager calls `psutil.pids()` while finding its CMake
parent process; the sandbox denies the underlying `sysctl()` process-list query. This is neither project
behavior nor a missing Python dependency. Clean ESP-IDF configure/build commands therefore use narrowly
scoped host execution. The repository does not patch the installed ESP-IDF environment, disable Component
Manager, or add a firmware workaround. The change has zero flash, RAM, CPU, and target-runtime cost; its only
cost is granting the build process permission to inspect the host process list.

## Evidence

- `./tools/check.sh full` passed from clean build trees: 22 normal and 22 sanitized host executables,
  formatting/context/shell/whitespace checks, Clang-Tidy over 54 translation units, protected-storage target,
  reproducible Web assets, and fresh default/no-sensors target graphs.
- Default image: 1,000,336 bytes; protected-storage image: 1,009,424 bytes; no-sensors image: 925,264 bytes.
- The sensor-driver/OLED dependency-closure delta is 75,072 bytes. Default derived capacity remains five
  providers, five instances, six endpoints, 21 sources, three inputs, and five inventory devices.
- No firmware was flashed and no eFuse changed.
