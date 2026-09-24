# Web history layout stability

Completed: 2026-09-24

Requirements: `WEB-004`, `WEB-005`, `HIST-008`.

The Status page now marks a metric selection as loading in the same event that changes the selection.
Its chart frame retains the previous 238-pixel geometry, renders the old chart subdued and inaccessible,
and overlays an accessible status naming the requested metric until the replacement response arrives.
No API, history storage, MCU state, dependency, or DaisyUI family changed.

`./tools/check.sh full` passed all host, formatting, policy, Clang-Tidy, deterministic Web, ordinary,
protected-storage, and driver/OLED profile checks. The embedded Web bundle is 73,954 bytes (+322 bytes);
the ordinary image is 1,817,024 bytes (+304 bytes). The image was flashed without erasing NVS.

Live IAB acceptance at 677 by 781 pixels changed CO2 to Temperature. Before, during the visible
`Loading Temperature trend...` state, and after settlement, document height remained 2,143 pixels,
history-section height remained 328.4 pixels, and scroll position remained 1,362 pixels. The replacement
chart rendered in place.
