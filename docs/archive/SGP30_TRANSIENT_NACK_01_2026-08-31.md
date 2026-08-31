# SGP30 transient-NACK and command-timing task

Completed: 2026-08-31

The task enforced official non-blocking post-input command durations for SGP30, SCD4x, and SCD30, retained attempted
write/read attribution in acquisition diagnostics, and added a dependency-free bounded soak capture/monitor/compare
helper documented in `CONTRIBUTING.md`. The 24.034-hour pre-fix run retained 174 recovered SGP30 measurement NACKs
(7.240/h), 50 BME280 failures (2.080/h), and zero SCD30/SCD41/SPS30 acquisition errors while all five drivers remained
operational.

The evidence exposed a separate Bosch timing ambiguity. The maintained x1/x1/x1 forced conversion now waits 12 scheduler
milliseconds, guaranteeing at least 11 physical milliseconds despite timestamp truncation versus Bosch's 9.3 ms maximum,
and maps the documented raw-unavailable sentinel to `not_ready` rather than compensated-domain rejection. No hidden retry,
blocking sleep, recurring status read, persistence, or generic command framework was added.

The complete repository gate passed. The corrected image (`Aug 31 2026 00:54:08`) was flashed and its 24-hour external
monitor started. The longer comparison remains a follow-up evidence activity and does not block the completed code
correction.
