# IANA time-zone catalogue update

`DEPENDENCY-TZDATA-01` refreshes the catalogue under `TIME-001`, `TIME-003`, `DEC-140`, and `DEC-180`.
The [November dependency review](DEPENDENCY_REVIEW_2026-11-10.md) records the update rationale.

- The 2026f data and code archives matched the published SHA-512 checksums. The checked-in updater
  pins both SHA-256 hashes and builds the corresponding `zic` for explicit regeneration. An
  independent generation from the verified archives produced byte-identical CSV. The retained
  license notice matches the upstream file byte for byte.
  [IANA release](https://www.iana.org/time-zones/releases/2026f),
  [upstream checksum announcement](https://www.mail-archive.com/tz-announce@iana.org/msg00009.html).
- The 597 identifiers and aliases are preserved. The catalogue has 93 unique rules and the longest
  is 44 bytes, within the platform's 96-byte temporary buffer. The host tests check the catalogue
  lookup and the version/count reported by the Web APIs.
- All four changed rows are Canadian. A host probe compared the full compiled TZif with the
  POSIX footer on 2026-11-01 and 2027-07-01. Both representations produce the new offsets.

| IANA identifiers | New footer | Year-round offset |
| --- | --- | --- |
| `America/Inuvik` | `CST6` | UTC−06 |
| `America/Rainy_River`, `America/Winnipeg`, `Canada/Central` | `EST5` | UTC−05 |

The full repository gate passed. The linked name, rule and record tables occupy 12,823 bytes
of flash in both builds. The ordinary image is 1,835,264 bytes. At deployment, check that
`GET /api/time-zones` reports `2026f` and 597 names.

## Havana projection limit

The official 2026f TZif keeps Cuba on UTC−04 through the 2026–27 winter. Its footer still defines
annual DST. The host comparison found UTC−05 from the footer versus UTC−04 from full TZif from
`2026-11-01T05:00:00Z` through the instant before `2027-03-14T05:00:00Z`. The annual rules agree
again at the March boundary. The station catalogue continues to use that official footer.
Web uses the browser's civil-time data for the configured IANA identifier. UTC timestamps are
the common input to both projections.
