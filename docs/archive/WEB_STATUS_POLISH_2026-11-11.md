# Status spacing and sparse-history axes

`WEB-STATUS-POLISH-01` fixes the two live-review defects under `WEB-004`, `WEB-012` and `HIST-008`.
The scope included immediate deployment and verification. Metric grouping and the designer's proposed
layouts remain under discussion and are outside this correction.

The weather card now uses the existing top/bottom spacing utility in both fresh and stale states.
Both uPlot consumers use fixed x bounds from their existing bucket timestamps plus half a bucket of
padding at each end. A single point spans one bucket; Unix epoch magnitude cannot expand the range.
The full history chart uses uPlot's native time scale for trusted time, configured-zone labels and
seconds for sub-hour ranges. Unsynchronized data retains relative hours. Values and null gaps are unchanged.

The pinned uPlot 1.6.32 scale-range API and existing Tailwind card/spacing facilities were reused.
No dependency, API schema, history store, MCU RAM or persistent-setting change was introduced.

Existing Web tests cover empty, single-epoch, sparse multiple-bucket and relative-hour bounds.
Synthetic browser checks at 1280 and 390 pixels verified a 16-pixel weather gap in fresh/stale states,
distinct short-range time labels, visible singleton points and unconnected missing buckets.
Both the chart frame and its selected-metric loading behavior remain intact.

## Findings during target verification

Resizing a populated desktop card exposed an implicit minimum-width grid track held open by the old
canvas width. The reading section now uses one explicit `minmax(0, 1fr)` column. A rendered 510-pixel
canvas shrank to 266 pixels at a 320-pixel viewport without a page reload or document overflow.
This changes neither metric grouping nor data selection.

Missing tile points were also reported. The backend already contained VOC/NOx samples, while
the client retained an empty startup response until its five-minute timer. `WEB-012` now explicitly
distinguishes this first-data acquisition from periodic refresh. Browser-owned per-series deadlines
and ETags survive readiness changes; an empty selected series is reread when its canonical value
becomes current. Populated series keep their deadlines, sequential request scheduling and cancellation.
There is still one timer, no faster recurring poll and no new firmware storage or task.

An accelerated source fixture returned empty VOC history at station poll 1, then a point at poll 3.
The new loader requested VOC again and rendered it within about two seconds without reloading the
page. CO2 received only its original compact-history request. Existing Web tests also cover first-data
eligibility independently from already populated history.

## Final verification and deployment

`./tools/check.sh full --metrics` passed all 14 stages on the final implementation, including normal/
sanitized host suites, Clang-Tidy, deterministic Web assets and required target/profile gates. The gate
took 115 seconds and reused eligible exclusion evidence. The ordinary application is 1,856,112 bytes
(+320 bytes); compressed Web assets are 92,027 bytes (+315 bytes) relative to the preceding grouped UI.

The final `app-flash` preserved settings. Runtime ELF SHA256 matched the local build.
On the real station, the page was opened before SGP41 initialization completed. VOC initially showed
empty-history waiting; without reload, both VOC and NOx plots appeared automatically and all six
compact canvases became visible. Real post-reboot singleton history had a bounded minute/second axis.
The weather gap remained 16 pixels. Resizing loaded charts through 1280, 390, 320 and back to 1280 pixels
produced no horizontal document overflow; the three gas plots remained aligned.

At 136 seconds uptime, all seven sensors were operational with zero acquisition errors; the accepted
inventory retained seven matches. Internal heap free/minimum was 107,591/43,424 bytes and the completed
loop window showed 11.934 ms maximum pass and 12 ms maximum lateness. This is bounded verification,
not sustained-resource or final-assembly acceptance. Metric grouping is unchanged and awaits owner discussion.
