# Service failure diagnostics — 2026-11-16

Task: `SERVICE-FAILURE-DIAGNOSTICS-01`. Requirements: `DIAG-003`, `MQTT-001`, `MQTT-008`,
`WTHR-010`, `WEB-004`. This is a fault-observability correction, not a new transport or retry policy.
The owner connected the station and authorized flashing on 2026-11-16; settings are preserved.

## Observed evidence

- The running station reported WeatherAPI.com `tls_failed`, native ESP-TLS `0x801A`
  (`ESP_ERR_MBEDTLS_SSL_HANDSHAKE_FAILED`) and no HTTP response. Shared SNTP time was valid.
- The host completed TLS 1.2 and verified the provider's served certificate chain against the pinned
  ESP-IDF CA collection. A keyless request returned the expected HTTP 401. This does not prove that
  the MCU can complete its handshake, and does not identify the MCU's underlying TLS-library error.
- MQTT was enabled but had no usable session, two successful connections and two disconnections.
  Its last publication was about 33 hours old, yet state was `connecting` and last error was `ok`.
- Source review found that an accepted asynchronous MQTT start erased the preceding failure before
  connection confirmation. Weather collected the TLS-library code and verification flags but discarded
  both whenever the outer ESP-TLS error was present.

These observations do not establish heap exhaustion, certificate rejection, or a provider outage as the
weather root cause. The initial read-only investigation changed no station configuration, credential,
host network, inventory or firmware.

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

Target follow-up uses the SDK's existing `CONFIG_MBEDTLS_DEBUG` at level 1 (errors only) in an ignored
diagnostic build. It traced the failure to TLS 1.2 ServerHello parsing: the peer selects cipher `0x1302`,
which belongs to TLS 1.3 and is absent from the TLS-1.2-only build. Explicitly selecting TLS 1.2 produced
the same failure. ESP-TLS stores the magnitude of the library return during handshake; the adapter now
restores its original negative sign and Web recognizes `PSA_ERROR_INVALID_ARGUMENT` (-135).

The controlled variant enabled native TLS 1.3 while retaining TLS 1.2 and ordinary certificate
validation. The estimated closure is tens of KiB of flash and a few KiB of transient SDK handshake
state; existing cipher/hash primitives and 16/4 KiB I/O limits remain. There is no additional project
worker, persistent data or protocol implementation. Verify actual handshake, heap and stack on target
because peer negotiation and cryptographic SDK allocation are behaviorally relevant uncertainties.

## Target investigation after owner connection

- The prepared image was flashed without erasing settings or inventory. Its running ELF digest matched
  the verified local ELF. MQTT remained `fault` across real connection timeouts instead of returning
  to a misleading error-free `connecting` state.
- Weather failure reproduced after reboot, excluding a requirement for a long uptime or accumulated
  heap fragmentation. Internal TLS tracing reported `ssl_tls12_client.c:1309: ciphersuite info for 1302
  not found`; the library return is `PSA_ERROR_INVALID_ARGUMENT` (-135). Cipher 0x1302 belongs to TLS 1.3
  and is absent from the compiled TLS-1.2-only cipher catalogue. Explicit TLS 1.2 selection did not help.
- Enabling TLS 1.3 changed the failure but did not restore acquisition. The TLS 1.3 ServerHello
  validator reached `ssl_tls13_check_server_hello_session_id_echo`'s mismatch branch. The diagnostic
  logger retained only the `Expected Session ID` / `Received Session ID` label lines, not identifier
  values, hex dumps or keys. Later attempts reported a peer connection reset (-80) or an illegal
  handshake parameter (-0x6600); certificate verification and HTTP had not been reached.
- A control using native blocking `esp_tls_conn_new_sync`, with TLS 1.2, reproduced the same cipher
  0x1302 rejection. It does not depend on our asynchronous connect loop. The temporary connector and
  log filter were removed; no SDK installation was patched.
- Host controls forced TLS 1.2 and TLS 1.3 independently over IPv4, with CA validation. Both reached
  the expected HTTP 401 for a keyless request. This rules out a blanket removal of TLS 1.2 and an IPv6-only
  explanation, but does not establish which peer/network/SDK behavior produces the target's bad replies.

TLS 1.3 is not adopted as an unproven workaround. The ordinary configuration, certificate validation,
provider selection, credentials and existing asynchronous deadline/cancellation behavior are retained.
Follow-up must distinguish the received handshake from local library state using a minimal SDK
reproducer or an owner-authorized network capture. Do not label this as a proven provider, network,
certificate, memory or SDK defect yet. No host network configuration was changed.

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
Web showed `Disconnected`, automatic retry/no-delivery text, and weather's normalized -135 TLS-library
error. At 98 seconds six devices were operational and SCD30 was initializing; all seven had zero
acquisition errors. Internal heap free/minimum was 107,655/40,432 bytes; the latest loop maximum
pass/lateness was 11.052/60 ms. This is a bounded startup observation, not a soak or global CPU estimate.
At 262 seconds all seven devices were operational with zero acquisition errors; the image digest still matched.

No temporary diagnostic logger, blocking-connect control, TLS version pin or TLS 1.3 configuration
remains in production. MQTT outage visibility is verified on target; live recovery needs an available
owner-controlled broker. Weather acquisition remains unresolved; the handshake evidence above defines
the next investigation and does not justify bypassing validation or adopting an unproven protocol change.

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

The next control excludes handshake manipulation on the network path before attempting MCU isolation.
Injected ClientHello traffic can explain an incompatible cipher or Session ID, but causality remains
unproven until the owner-controlled bypass is tested. No host/router settings or target firmware were
changed during this follow-up.

## Network-path control outcome

Weather acquisition resumed during the network-path control. Read-only target verification then returned `ready`, HTTP 200, `success`, zero
consecutive failures and zero native TLS code, certificate flags and socket errno. The running ELF
digest still matched the previously deployed ordinary image. Certificate validation remains enabled;
no TLS version pin, SDK patch, provider change or additional firmware deployment was required.

The external processing was responsible for the observed interoperability failure under this control.
Its exact packet strategy was not inspected, so the proposed injected-ClientHello explanation remains
a mechanism hypothesis. Host success did not exclude this cause: host and target TLS configurations,
ClientHello messages and TCP packetization differ.

Verification took place about 65 seconds after a manual restart. This closes
the TLS isolation task but does not establish same-boot automatic recovery from a provider outage.
Network identifiers, gateway configuration and credentials are intentionally absent from this record.
