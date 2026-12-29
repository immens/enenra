# Host-test layout

Host tests follow production subsystem ownership without reproducing every source directory:

```text
tests/host/
  CMakeLists.txt          shared host libraries and compiler policy
  core/                   mandatory hardware-independent contracts and behavior
    pipeline/             aggregation and evaluator pipeline behavior
  drivers/<family>/       protocol and driver/provider behavior for one optional family
  drivers/contract/       shared lifecycle and input checks across all sensor providers
  main/station/           station composition and source preferences
  platform/sntp/          delayed DNS resolution and time-server fallback with lwIP stubs
  platform/web_transport/ HTTP transport with host stubs
  presentation/           display, RGB, Web and MQTT projections
  services/               network, authorization, time, location, history and weather
  support/                shared host-only test executable support
  third_party/            pinned host-only dependencies with licenses and update metadata
```

Each subsystem's `CMakeLists.txt` lists its test executables. The root and subsystem builds
use `CONFIGURE_DEPENDS` for source directories and list individual adapter files explicitly.
Adding a production file must not silently create a test or remove one.

Keep a fake or helper beside the tests that own it. Move fixtures to `support/` only when
multiple subsystems share them. Keep shared support free of ESP-IDF/FreeRTOS types and
production-only behavior.

Tests exercise the same public contract used by production consumers. Do not expose private state-machine
types or methods merely to simplify a test; verify observable behavior through the public interface.

Tests use the pinned doctest copy under `third_party/` for named test cases and value-rich assertion
diagnostics. Use `CHECK` for independent observations so the no-exceptions profile can report all failures
in a test case. Keep third-party headers out of project formatting and analysis scopes; their recorded hash
and license are the integrity boundary. The test framework must never enter an ESP-IDF component dependency.

Run the suite from the repository root. Both profiles use the same test selection.
`weather_http_response_test` requires the HTTP parser at
`$IDF_PATH/components/http_parser/http_parser.c` during CMake configuration.

```sh
./tools/check-host.sh normal
./tools/check-host.sh sanitized
```

The sanitized profile enables AddressSanitizer and UndefinedBehaviorSanitizer only for host targets; it
does not change the ESP32 firmware graph or image.
