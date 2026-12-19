# Display workbench

The simulator opens the production Status page with synthetic readings and diagnostics. Root navigation uses direct page changes
and Devices uses the fixed list and detail pages in `UI-023`/`DEC-202`/`205`.

```sh
./tools/display-simulator.sh run
./tools/display-simulator.sh capture --page network
./tools/display-simulator.sh run --scenario device-fault
./tools/display-simulator.sh capture --scenario captive --page setup
./tools/display-simulator.sh capture --scenario storage-fault --page recovery
```

- Drag horizontally on a root screen to cycle Status, System, Network and Devices in either direction,
  including the last-to-first boundary. Each recognized swipe replaces the screen contents directly.
  Four dots indicate root position. The small chevrons around them show both swipe directions
  even at the first and last positions. The whole cue is passive and hidden in details.
- System opens Time, Services, Resources and About. In Devices, the chevrons beside the page number
  page through the list or readings. The top-left arrow returns to the originating list page.
  Entering Devices from the carousel
  opens page one. The fault scenario puts the SPS30 fault on the final list page so the first-page
  shortcut can be exercised.
  After 60 seconds without actual input, a read-only surface returns to Status; data updates do not
  renew inactivity, and held pointer input prevents a timeout.
- Status shows values and per-reading trends. Devices → Readings shows measurement details,
  including the integer gas indices. The setup fixture shows a synthetic AP password. The storage
  fixture checks the retry request without rebooting.
- All numbers, SSIDs, addresses, clock values, devices and failures are synthetic. No saved secret,
  live API, station service, configuration write, reset or maintenance operation is accessed.
- `--page` accepts `status`, `system`, `network`, `devices`, `time`, `services`, `resources`, `about`,
  `device`, `wifi-recovery`, `setup` and `recovery`.
- `--scenario` examples are `valid`, `reconnecting`, `unconfigured`, `captive`, `connecting`, `handover`,
  `authentication-failed`, `device-fault`, `storage-fault`, `starting`, `sparse`, `warming`, `degraded`,
  `stale`, `unavailable` and `fallback`. The default is `valid`.
- `--smoke` feeds a synthetic pointer through native LVGL gesture processing and checks fixed viewport
  fit, label clipping, circular swipes, cue visibility, paging, the fault shortcut, unchanged-snapshot
  redraw suppression, detail Back, idle return, local Wi-Fi recovery start/stop confirmation and retry,
  AP credential replacement and withdrawal, and one-shot storage retry. Without `--screenshot` it
  exits after checking. It is not physical-panel mapping/latency, resource placement or live target evidence.

For headless capture on macOS/Linux, set `SDL_VIDEODRIVER=dummy SDL_RENDER_DRIVER=software` before the
capture command. Output remains under ignored `build-display-simulator/`; no board build or flashing is
needed. The simulator has no live service refresh. Final artwork and physical readability/touch remain
target acceptance work.

One selected widget tree uses the fixed LVGL pool. Fixtures never become production defaults.
