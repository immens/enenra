# Live read-only display pages and navigation polish

Tasks: `DISPLAY-LIVE-PAGES-01`, `DISPLAY-NAVIGATION-POLISH-01`.
Requirements: `PROD-011`/`012`, `UI-018`/`019`/`021`/`023`/`029`/`030`/`032`/`037`/`041`,
`DIAG-001`/`002`/`003`/`007`/`008`; decisions: `DEC-200`/`201`.

## Accepted scope and implementation

Mouse input worked in the original mock-up. The next step was live System, Network and Devices
pages. The display remains read-only: no editable settings, reset, maintenance or network-control action.
Status artwork remains deferred. Root navigation is circular, without Home/bottom menus; nested
details retain Back and native inactivity returns to Status after 60 seconds. After the first target
review, the owner selects a short post-swipe slide rather than finger-following dragging.

`DisplayDiagnosticsProjector` consumes existing complete system, network, time, weather, MQTT and
platform snapshots. Device state and selected canonical readings come only from StationModel; no raw
sensor access or alternate source/assessment path is added. Its fixed owned text view remains usable
without a model during blocked startup, while measurements are withdrawn. The ordinary network view
has no credential-bearing type, and no API or persistent schema changes.

The station task produces at most one diagnostic frame per second only while requested by the GUI.
One atomic visibility flag and a depth-one static PSRAM mailbox preserve task ownership. The GUI owns
its incoming frame and applies it through stock LVGL widgets. Main projection keeps its existing
2 KiB guard. Background publication never renews input inactivity.

System offers Time, Services, Resources and About; Devices offers per-instance identity, lifecycle,
last success/error, cumulative acquisition errors, manufacturer status and selected canonical readings.
Readings preserve existing display labels/units, limited-accuracy reasons and source identity; stale
numeric values are not presented as current. Long per-device lists explicitly refer additional detail
to Web. Some maintenance, setup and layout checks remain open.

## Component assessment and ownership

Use pinned LVGL 9.5.0 labels/buttons/flex, native gesture/activity processing and `lv_screen_load_anim`.
Inspected pinned `lv_display.c`, `lv_indev.c`, tabview examples and ESP-IDF v6.0.3 LCD example, with the
existing Registry `esp_lvgl_port` 2.9.0 assessment in the
[navigation prototype](DISPLAY_NAVIGATION_PROTOTYPE_2026-11-17.md). Keep the existing port/task, static
queues and platform capture seam. There is no additional dependency, recognizer, framebuffer or task.
No third-party source was copied.

The initial simulator-only widget implementation is removed. Production `DisplayUi` and
`DisplayDiagnosticsUi` are shared with the SDL workbench; only synthetic values/input checks remain
host-only. The existing host-capacity fixture is factored into one CMake helper used by tests and SDL.

## Memory and timing

- Profile-sized diagnostic frame: 5,688 bytes on the maintained target. Outgoing/incoming/mailbox
  storage uses 17,064 PSRAM bytes, plus 464 bytes of platform scratch: 17,528 bytes total.
- Main view remains 1,824 host bytes; the target guard stays 2 KiB. The existing two 320x20 RGB565
  draw buffers remain 25,600 PSRAM bytes. The 64 KiB LVGL pool and GUI stack/affinity are unchanged.
- Steady state has one widget tree. During a native 250 ms slide the outgoing/incoming trees coexist;
  LVGL blocks input and deletes the old screen. Queue application coalesces during the bounded slide
  to preserve outgoing text/chart backing. Native-input tests observed 45,600/65,536 bytes at the
  transient host pool peak. This is host allocator evidence, not an exact target pool measurement.
- Equal diagnostic text, colors and visibility flags are no longer set repeatedly. A repeated equal
  snapshot causes zero `LV_EVENT_INVALIDATE_AREA` events on each diagnostic root in the simulator.
- SPI remains 40 MHz. A complete 320x400 RGB565 body transfer alone requires at least 51.2 ms
  (a whole 320x480 frame: 61.44 ms), excluding rendering/protocol overhead. These are wire bounds,
  not measured FPS or a claim that the scroll complaint is fully resolved.
- Clock changes need their own validation. The generic manufacturer's
  [ST7796S timing table, section 7.4.3](https://files.waveshare.com/wiki/common/ST7796S_Datasheet.pdf)
  specifies a 66 ns write cycle under its stated supply/test conditions; MCU SPI capability alone
  does not establish a guaranteed 80 MHz limit for this assembled module.

## Verification and deployment

- Existing display host suite now has 11 cases/114 assertions. Added coverage includes blocked startup,
  loss of an old IP, provisioning/trial states, units/limited accuracy, stale-number withdrawal and
  clearing a vanished model. Normal and sanitized suites pass.
- Eighteen production-tree fixture captures cover all pages and connection/startup/device faults.
  Native synthetic pointer input verifies circular forward/reverse wraparound, animated lifetime,
  automatic old-screen deletion, nested Back, fixed-pool bounds, equal-snapshot redraw suppression,
  held input and idle return without renewal by publication.
- First live-page `./tools/check.sh full --metrics`: all 14 stages passed; 253.492 seconds, 3,323 bytes
  captured. This included fresh profile evidence after the component graph/host profile changes.
- Final polish full gate: all 14 stages passed; 94.015 seconds, 1,984 bytes captured. Profile-sensitive
  exclusion evidence was reused; there was no new flag/graph change. Simulator sources also received
  explicit pinned clang-format checks because that subtree is outside the ordinary formatting gate.
- Initial live image: 1,797,696 bytes, ELF digest.
  Flashed without erasing settings; at 238 seconds all seven devices were operational, acquisition errors
  zero and weather HTTP 200. The owner confirms real data/details/navigation on the panel, and reports
  instant horizontal replacement plus slow vertical scrolling; that report prompted a follow-up.
- Final image with slide/redraw guards: 1,797,920 bytes, only 224 bytes above the first live image and
  10,592 bytes above the previously deployed summary.
  Owner-authorized `app-flash` passed with settings/inventory preserved. LAN reports the matching ELF
  and weather HTTP 200. At 111 seconds six devices were operational, the normal slow-start device
  initializing, and acquisition errors zero; final startup confirmation is recorded in STATUS.md.
- Final startup confirmation at 474.6 seconds: all seven devices operational, acquisition errors zero,
  weather HTTP 200 and matching ELF. Heap total/free/minimum: 262,107/108,807/27,008 bytes; historical
  minimum remains degraded headroom, not evidence of a new leak. Latest station pass/lateness maximum:
  9.363/14 ms. These are bounded smoke observations, not controlled FPS/performance or soak evidence.

## Limits and next action

Owner confirms the final slide; vertical scrolling is nearly unchanged. Final physical readability remains open.
The existing SPI bandwidth bound still applies. Main artwork, per-domain detail/forecast composition,
complete local recovery/maintenance journeys and final assembly acceptance are separate work.
No host-network configuration, calibration or device settings were changed.

Owner follow-up: native horizontal slide is visible, but text/style/visibility suppression did not
materially improve perceived vertical scrolling. Source inspection confirms a 33 ms LVGL refresh period,
one software draw unit at MCU 160 MHz, asynchronous panel flush with DMA/double buffering, and no
software rotation/byte-swap pass. The 100 ms view timer is independent from scrolling. The pinned
`src/debugging/sysmon/lv_sysmon.c` already measures FPS, refresh, render and flush-wait time through
`LV_USE_SYSMON`/`LV_USE_PERF_MONITOR` log mode. Prefer that facility for the next controlled diagnostic
measurement; no custom profiler or clock change is implemented in this feedback turn.
