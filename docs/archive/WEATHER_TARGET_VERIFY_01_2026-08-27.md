# WEATHER-TARGET-VERIFY-01

Tested on the station on 2026-08-27. The host network was unchanged.

- The ordinary 1,266,720-byte image built and flashed through the direct USB serial port.
- Before configuration, `/api/weather` reported `disabled`, no provider result, and unavailable current/forecast data.
- One atomic update enabled weather for the test location in the existing system time zone. The operation completed as
  `applied`; live HTTPS returned status 200 and the service exposed fresh current, today, and 24-hour Forecast data.
- The bundled Status page rendered the outdoor panel, local forecast hours, freshness, and Open-Meteo attribution without
  client warnings/errors. Settings rendered the persisted enabled state, label, coordinates, and unchanged draft.
- After target reset, configuration remained present, SNTP synchronized, and a new HTTPS request restored `ready` with 24
  fresh hourly points.
- At 342 seconds uptime, internal heap, PSRAM, Web stack, and station stack all reported healthy headroom. The station's
  30-second window reported 20.65% wall share, 105.7 ms maximum pass, and 58 ms maximum scheduler lateness.
- HTTP socket reset warnings observed during the run aligned with deliberately short-lived test clients and target reset;
  this correlation does not by itself resolve every previously observed socket-reset report.
- Frequent SPS30 `accuracy_not_guaranteed` warnings remained unrelated to weather and were not changed in this task.
