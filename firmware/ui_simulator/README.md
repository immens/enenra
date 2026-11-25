# Display workbench and read-only prototype

The workbench renders the production main and read-only diagnostic screen sources. `--prototype`
selects synthetic diagnostic fixtures for layout/input work; it no longer selects a second widget tree.
The workbench currently demonstrates the navigation prototype from `DEC-200`/`201`.
Fixed screens and direct page changes from `UI-023`/`DEC-202` are planned for the next layout slice.

```sh
./tools/display-simulator.sh run --prototype
./tools/display-simulator.sh capture --prototype --page network
./tools/display-simulator.sh run --prototype --scenario device-fault
```

- Drag horizontally to cycle Status, System, Network and Devices in either direction, including the
  last-to-first boundary. Vertical dragging scrolls the current page. Four dots indicate root position.
  A short native slide follows the recognized horizontal gesture; pages do not track the finger.
- System opens Time, Services, Resources and About. Devices opens the selected device's measurements
  and diagnostic context. Back returns from details to their root page. There is no Home/bottom menu.
  After 60 seconds without actual input, a read-only surface returns to Status; data updates do not
  renew inactivity, and held pointer input prevents a timeout.
- All numbers, SSIDs, addresses, clock values, devices and failures are synthetic. No saved secret,
  live API, station service, configuration write, reset or maintenance operation is accessed.
- `--page` accepts `status`, `system`, `network`, `devices`, `time`, `services`, `resources`, `about` or `device`.
- `--scenario` examples are `valid`, `reconnecting`, `unconfigured`, `captive`, `connecting`, `handover`,
  `authentication-failed`, `device-fault`, `storage-fault` and `starting`. The default is `valid`.
- `--smoke` feeds a synthetic pointer through native LVGL gesture processing, checks animated circular
  swipes, automatic old-screen deletion, transient pool bounds, unchanged-snapshot redraw suppression,
  detail Back and idle return without renewal by data. Without `--screenshot` it exits
  after checking. It is not physical-panel mapping/latency, resource placement or live target evidence.

For headless capture on macOS/Linux, set `SDL_VIDEODRIVER=dummy SDL_RENDER_DRIVER=software` before the
capture command. Output remains under ignored `build-display-simulator/`; no board build or flashing is
needed. The simulator has no live service refresh. Final artwork and physical readability/touch remain
target acceptance work.

Steady state has one selected widget tree. During a native slide the outgoing and incoming trees coexist
briefly inside the same fixed pool; LVGL then deletes the old root. Fixtures never become production defaults.
