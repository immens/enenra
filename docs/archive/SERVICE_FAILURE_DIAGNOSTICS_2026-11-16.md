# Service failure diagnostics — 2026-11-16

Task: `SERVICE-FAILURE-DIAGNOSTICS-01`. Requirements: `DIAG-003`, `MQTT-001`, `MQTT-008`,
`WTHR-010`, `WEB-004`. This is a fault-observability correction, not a new transport or retry policy.
The owner connected the station and authorized flashing on 2026-11-16; settings are preserved.

## Observed evidence

- MQTT was enabled but had no usable session, two successful connections and two disconnections.
  Its last publication was about 33 hours old, yet state was `connecting` and last error was `ok`.
- Source review found that an accepted asynchronous MQTT start erased the preceding failure before
  connection confirmation. Weather collected the TLS-library code and verification flags but discarded
  both whenever the outer ESP-TLS error was present.

## Implementation and component assessment

Use the existing pinned ESP-MQTT events and ESP-IDF v6.0.3 ESP-TLS
`esp_tls_get_and_clear_last_error`. No replacement implementation, dependency, TLS bypass, downloaded
trust anchor, provider failover, new task or persistent write is introduced. Existing daisyUI diagnostic
cards and badges suffice; a short badge avoids wrapping inside a fixed-height status element.

- MQTT retains its failure state and native detail through the retry delay and asynchronous retry.
  A bare unexpected disconnect records `unavailable`; a preceding specific error is preserved.
  Confirmed connection/publication recovery clears the error using existing success handling.
- Web shows an unusable failed MQTT session as `Disconnected`, explains automatic retries and lack of
  measurement delivery, and formats the age of the last publication in readable units.
- Weather carries signed TLS-library error, unsigned certificate-verification flags and observed socket
  errno through its existing fixed result, service snapshot and `/api/weather` projection. Timeout
  results also collect this evidence. A new result, configuration change or local busy result clears
  unrelated old transport evidence.
- A captured TLS error takes precedence over a possibly stale socket timeout. Errno remains labelled as
  operation context because a nonblocking retry can leave it set without being the final failure cause.
- Web decodes common pinned-library errors, including PSA insufficient memory, certificate-verification
  failures and selected certificate flags. Unknown signed codes and flag bits remain visible numerically.

The MCU estimate is three numeric fields per existing bounded copy, on the order of 0.1 KiB static
storage and constant-time error capture. Browser formatting does not add recurring MCU work. Credentials,
request paths, certificates, response bodies and broker identity are absent from the new evidence.

ESP-TLS stores the magnitude of the library return during handshake. The adapter restores
its original negative sign and Web recognizes `PSA_ERROR_INVALID_ARGUMENT` (-135).

## Target verification

- The prepared image was flashed without erasing settings or inventory. Its running ELF digest matched
  the verified local ELF. MQTT remained `fault` across real connection timeouts instead of returning
  to a misleading error-free `connecting` state.

## Verification and remaining work

Existing MQTT tests cover error/disconnect event pairing, bare disconnection, retry persistence and
confirmed recovery. Existing weather-service tests cover retention during an attempt, replacement after
success and clearing on busy; Web serialization tests preserve signed TLS codes while hiding expired
weather values. These are regressions in existing suites, not a second test harness in the repository.

The production Diagnostics component was exercised in a temporary local browser fixture at 1280 and
390 pixels. Failure, initial connecting, recovery, certificate, memory and unknown-code cases were
checked. Status badges and explanation text remained readable, with no horizontal overflow.

`./tools/check.sh full --metrics` passed all 14 stages and 38 normal/sanitized host suites, including
Clang-Tidy, reproducible assets and target/profile gates. Final ordinary image: 1,856,896 bytes (+784);
embedded Web assets: 92,505 bytes (+478). Gate elapsed: 87.7 seconds; captured output: 1,983 bytes.
The context incident audit and patch whitespace checks also passed.

The final ordinary image was flashed and its running ELF digest matched the checked local image.
Web showed the MQTT state as `Disconnected` and explained retry and delivery behavior.
At 98 seconds six devices were operational and SCD30 was initializing. All seven had zero
acquisition errors. Internal heap free/minimum was 107,655/40,432 bytes; the latest loop maximum
pass/lateness was 11.052/60 ms. This is a bounded startup observation, not a soak or global CPU estimate.
At 262 seconds all seven devices were operational with zero acquisition errors; the image digest still matched.

No temporary diagnostic logger, blocking-connect control, TLS version pin or TLS 1.3 configuration
remains in production. MQTT outage visibility is verified on target; live recovery needs an available
owner-controlled broker.

## Native host isolation follow-up

The pinned Espressif Mbed TLS 4.1.1 sources were compiled in a temporary host-only project. The
`ssl_client2` program depends on an omitted test framework, so the probe instead adapts the official
`ssl_client1` public-API flow. Two host-only include aliases reference the existing private bignum/ECP
headers; the installed SDK is unchanged. Host defaults differ from the target configuration, so this
control tests the library version and endpoint, not an identical ClientHello.

With the pinned SDK CA collection, strict TLS 1.2 negotiated ECDHE-RSA-AES256-GCM-SHA384, reported zero
verification flags and returned the expected HTTP 401 to a keyless request. Strict TLS 1.3 also completed
the verified handshake; its first nonblocking read requested a retry, so no HTTP result is claimed.
No location, API key, Wi-Fi credentials, response body or private TLS data was logged.

## Network-path control outcome

Read-only target verification returned fresh weather, HTTP 200 and zero consecutive failures.
The running ELF digest matched the ordinary image. Certificate validation remained enabled.
No TLS version pin, SDK patch or provider change was required.
