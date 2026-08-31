# Ordered source-preference profile task

Completed: 2026-08-31

Requirements: DATA-006; DRV-010; AGG-003, AGG-009 through AGG-012; TEST-013, TEST-015

Canonical-source preference moved from numeric fields in concrete driver descriptors to the single ordered
`firmware/main/station/source_preferences.h` product-composition catalogue. The catalogue groups every enabled
source-capability pair, represents mutually exclusive equal tiers explicitly, validates structure at compile time, and
resolves a descriptor to a compact private ordinal only while station topology is constructed. The fixed-capacity
aggregator stores that ordinal and retains constant-time steady-state comparison; no lookup, allocation, task,
persistence, or public rank was added.

All 32 maintained variant/source-capability entries are visible in the one profile. The integration analyzer derives
source IDs from every driver and requires each exactly once in the catalogue. Full/subset host tests prove ordering,
equivalent SCD4x tiers, malformed/duplicate/split rejection, missing lookup, and relative order with disabled drivers;
the aggregator rejects an equal resolved rank for coexisting sources. Driver tests retain source facts without product
preference. SRS 0.97, `DEC-166`, architecture, integration guidance, engineering baseline, READMEs, and memory agree.

`./tools/check.sh full` passed 29 normal/sanitized host executables, Clang-Tidy, Web/assets, protected target, and
default/no-sensors profile evidence. Images were default 1,345,728 B, protected 1,354,112 B, and no-sensors 1,265,824 B.
Relative to the timing-only image this is +512 B default, +528 B protected, and exactly 0 B no-sensors, confirming that
disabled driver preference strings leave the exclusion profile.
The resulting image remains deliberately unflashed until the independent transport/timing comparison ends.
