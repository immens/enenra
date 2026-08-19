# Host-test layout

Host tests follow production subsystem ownership without reproducing every source directory:

```text
tests/host/
  CMakeLists.txt          shared host libraries and compiler policy
  core/                   mandatory hardware-independent contracts and behavior
    pipeline/             aggregation and evaluator pipeline behavior
  drivers/<family>/       protocol and driver/provider behavior for one optional family
  support/                shared host-only test executable support
  third_party/            pinned host-only dependencies with licenses and update metadata
```

The closest subsystem `CMakeLists.txt` explicitly lists test executable entry points. Production source
files remain discovered by the root host build with `CONFIGURE_DEPENDS`; adding a production file must not
silently create a test or make an existing test disappear.

Keep a fake or helper beside the tests that own it. Create `tests/host/support/` only when more
than one subsystem reuses the same
contract-conformance fixture, and keep such support free
of ESP-IDF/FreeRTOS types and production-only behavior.

Tests exercise the same public contract used by production consumers. Do not expose private state-machine
types or methods merely to simplify a test; verify observable behavior through the public interface.

Tests use the pinned doctest copy under `third_party/` for named test cases and value-rich assertion
diagnostics. Use `CHECK` for independent observations so the no-exceptions profile can report all failures
in a test case. Keep third-party headers out of project formatting and analysis scopes; their recorded hash
and license are the integrity boundary. The test framework must never enter an ESP-IDF component dependency.

Run the suite from the repository root. Both profiles compile the same production sources and execute the
same CTest registrations:

```sh
./tools/check-host.sh normal
./tools/check-host.sh sanitized
```

The sanitized profile enables AddressSanitizer and UndefinedBehaviorSanitizer only for host targets; it
does not change the ESP32 firmware graph or image.
