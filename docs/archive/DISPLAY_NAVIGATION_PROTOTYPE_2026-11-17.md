# Read-only display navigation prototype

Task: `DISPLAY-NAVIGATION-PROTOTYPE-01`. Requirements: `PROD-011`/`012`,
`UI-021`/`023`/`026`/`032`/`037`/`041`; owner clarification: `DEC-200`.

## Scope and boundary

The prototype covers navigation. Main-screen artwork remains deferred. The physical display is a
viewing surface: settings remain in Web, and factory reset remains the existing physical procedure.
This task introduces no configuration, reset, network or maintenance operation. Other operational
controls require their own accepted scope.

The existing exact-resolution SDL workbench now accepts `--prototype`. Its separate host-only
`prototype_ui.*` tree provides three tabs (System, Network, Devices), native horizontal tab scrolling,
vertical page scrolling and explicit Back/Home actions. Home means the prototype's System overview;
the future entry point from the actual room summary is not selected here. Time, Services, Resources,
About and per-device measurements/diagnostics are read-only detail pages. The deployed main screen,
target composition and persistent schemas are unchanged.

Every fixture is synthetic, including SSID, reserved documentation address, hostname, clock, device list,
measurements and errors. The normal network surface contains no credential. Prototype states include
connected, reconnecting, unconfigured, captive-only, connection trial, AP+STA, authentication failure,
device failure, unreadable inventory and startup. There is no idle timeout/live refresh: these are design
examples rather than completed implementations of the live presentation contracts.

## Pre-implementation component assessment

- **Use:** pinned LVGL 9.5.0 stock tabview, buttons, labels and flex/scroll facilities. Inspected
  `src/widgets/tabview/lv_tabview.c` and `examples/widgets/tabview/`: native tab buttons and horizontal
  scroll snapping provide the needed navigation without a recognizer, widget framework or extra task.
- **Keep:** existing `espressif/esp_lvgl_port` 2.9.0. Reviewed its
  [Registry README](https://components.espressif.com/components/espressif/esp_lvgl_port/versions/2.9.0/readme)
  and pinned ESP-IDF v6.0.3 `examples/peripherals/lcd/spi_lcd_touch/main/lvgl_demo_ui.c`. The existing
  adapter already owns target scheduling/input; this host-only layout needs no additional port.
- No vendor source was copied and no dependency/license pin changed. Routine dependency review is due
  December 10, 2026, absent an earlier policy trigger.

## Cost and ownership

Fixed fixture/link arrays are owned by one simulator-lifetime object. Native LVGL owns its bounded widget
allocations. No target source includes this prototype: added target flash/RAM/tasks, network traffic and
NVS writes are zero. Native swiping uses the existing LVGL input/scroll machinery, without a separate
gesture recognizer or sensor work.

After the headless navigation walk the host allocator reported 33,112 incremental UI bytes and 38,584
total used bytes. These include host widget/cache behavior and are not a target RAM measurement. This
prototype replaces the main tree in the simulator; do not simply add both trees to the target's fixed
64 KiB pool. Target integration needs a page-lifetime/pool review and physical redraw/touch validation.

## Validation and limits

- `./tools/display-simulator.sh build`: passed using pinned LVGL and generated design tokens.
- Eighteen exact 320x480 captures passed native tab-button, detail, Back/Home, scroll-range, footer
  geometry, minimum button-size and horizontal-overflow assertions. Invalid page/scenario arguments
  return usage status 2. The ordinary summary fixture still renders without `--prototype`.
- Inspected normal System/Network/Devices, device detail, authentication failure, stale-device detail
  and Resources screenshots. Scroll indicators remain visible, long messages wrap, and fixed navigation
  remains outside the scrollable content.
- `./tools/check.sh quick --metrics`: all eight stages passed (38 host suites); 4.296 seconds and
  655 bytes captured. The simulator sources also passed pinned clang-format explicitly, because the
  ordinary formatting gate does not include that host-only subtree.
- `./tools/check-context.sh audit` and `git diff --check`: passed. Duplicate completed-task planning
  prose was replaced with existing evidence links to retain the combined live-context budget.
- Native desktop pointer inspection was blocked by macOS Computer Use permissions. Native event/scroll
  tests do not prove physical mouse drags, panel touch mapping or gesture responsiveness. Owner input
  review remains open. No target build, flashing, live station access or environment change occurred.

## Handoff

Owner follow-up (November 17): the simulator responds to mouse input and appears normal. This closes
the owner mouse-response check; it is not an explicit confirmation of swipe gestures, final artwork or
physical-panel touch/readability. The deployed image remains unchanged.

Run `./tools/display-simulator.sh run --prototype`; see the
[workbench guide](../../firmware/ui_simulator/README.md) for fixture/capture options.
Review navigation and content first. Main-screen composition, final artwork, live system projection,
target widget lifetime/resources and physical acceptance remain later tasks.
