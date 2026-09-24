# Web history metric choices

Date: 2026-09-18. Task: `WEB-HISTORY-CHOICES-01`. Requirements: `HIST-003`, `HIST-008`, `WEB-001`,
`WEB-005`; decision: `DEC-190`. No blocking open question.

The ten-capability `/api/history` schema remains fixed and retains explicit gaps. The bundled Web client
now offers a trend only when it has a usable current canonical value or a non-gap aggregate in the retained
window. A source that disappeared but has retained history stays selectable with a no-current-reading
message. A current-only series displays that it is awaiting its first aggregate. A wholly empty series
does not occupy the selector. Selection uses stable capability ID, with a defined first-available fallback.

This is a project-only presentation transformation using the existing Preact and uPlot boundaries. It
does not add an SDK component, dependency, firmware task, history buffer, target request, flash write,
source-priority rule, or API field. Browser-side selection checks at most ten metric descriptors against
the 288 retained buckets when its current station/history props change.

Validation: deterministic Web tests cover empty, current-only, historical-only, invalid/stale current
values, fixed-column gaps, and ID fallback. `./tools/check-web-assets.sh` passed with byte-identical
double builds and 74,146 embedded bytes. `./tools/check.sh full` passed outside the macOS sandbox to
permit the existing loopback-socket host test; ordinary and sanitized host suites, static checks,
reproducible Web assets, default/protected/no-sensors target profiles passed. The default image is
1,819,872 bytes versus the prior 1,819,616-byte target snapshot. Synthetic browser checks at desktop
and 390-pixel width confirmed an absent tVOC is not offered, a historical-only tVOC shows its unavailable
current reading, and a current-only CO2 shows the waiting message. The captive browser and physical
station were not tested. No firmware was flashed, target reset, NVS
change, or live configuration operation was performed.
