# Display workbench

The simulator runs the station's touchscreen UI on your computer. It opens on
**Status** with simulated readings and diagnostics. See [setup](../../README.md#simulator)
for dependencies.

```sh
./tools/display-simulator.sh run
./tools/display-simulator.sh capture --page network
./tools/display-simulator.sh run --scenario device-fault
./tools/display-simulator.sh capture --scenario captive --page setup
./tools/display-simulator.sh capture --scenario storage-fault --page recovery
```

## Navigation

Drag left or right to cycle through the four pages. They switch immediately
and wrap around. The dots show your position and the arrows show swipe directions.
Both ignore taps and disappear on detail pages.

- **Status** shows readings and trends. For details, including the integer gas
  indices, open **Devices → Readings**.
- **System** opens Time, Services, Resources and About.
- **Network** shows the connection status and offers Wi-Fi setup or recovery,
  depending on the station's state.
- **Devices** opens on page one. Use the arrows beside the page number to browse the
  device list or readings. The top-left arrow returns to the list page you came from
  (`UI-023`, `DEC-202`, `DEC-205`). The `device-fault` scenario puts the SPS30 fault
  on the last page so you can test the shortcut from page one.

Read-only pages return to Status after 60 seconds of inactivity. Holding the
pointer down prevents the timeout. Data updates leave the timer running.

## Pages and scenarios

- `--page` accepts `status`, `system`, `network`, `devices`, `time`, `services`, `resources`, `about`,
  `device`, `wifi-recovery`, `setup` and `recovery`.
- `--scenario` accepts `valid` (default), `reconnecting`, `unconfigured`, `captive`, `connecting`, `handover`,
  `authentication-failed`, `device-fault`, `storage-fault`, `starting`, `sparse`, `warming`, `degraded`,
  `stale`, `unavailable` and `fallback`.

All readings, devices, faults, network details and times are synthetic. Setup shows a
dummy Wi-Fi password. Storage recovery checks the retry request without rebooting.
The simulator never reads saved credentials, calls live services, writes settings or
performs maintenance on the station. Test data stays out of firmware defaults.

## Screenshots and checks

`capture` writes `build-display-simulator/enenra-display-simulator.bmp`. Each capture
replaces the previous one. For headless use on macOS or Linux, prefix the command
with `SDL_VIDEODRIVER=dummy SDL_RENDER_DRIVER=software`.

```sh
./tools/display-simulator.sh run --smoke
```

The smoke test sends pointer events through LVGL. It checks for clipped screens
and labels, unnecessary redraws, missing swipe cues and navigation errors.
It exercises wraparound swipes, paging, Back, the fault shortcut and idle return.

Recovery checks cover Wi-Fi start and stop confirmations, retries, replacement
and removal of setup credentials, and a single retry request for storage.
Add `--screenshot FILE.bmp` to save a frame before the test exits.

The simulator uses a fixed LVGL memory pool for one widget tree. Check memory
placement, touch coordinates, latency, artwork and readability on the physical station.
