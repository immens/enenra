# mDNS dependency update

`DEPENDENCY-MDNS-PATCH-01` covers the hostname responder under `NET-001`, `NET-002`, `NET-004`,
`NET-007`, and `DEC-180`. The [November dependency review](DEPENDENCY_REVIEW_2026-11-10.md)
records the original reachability and risk assessment.

- Use the official `espressif/mdns` 1.15.1 package on ESP-IDF 6.0.3. The Component Manager
  changed only the mDNS version and content hash, plus the manifest hash. The dependency remains
  Apache-2.0 and uses the existing hostname/instance APIs.
  [Registry release](https://components.espressif.com/components/espressif/mdns/versions/1.15.1/readme).
- The release line fixes packet-dependent SRV/TXT collision stack use and a debug parser bounds
  check. Enenra registers its hostname and instance name with no DNS-SD services, and debug packet
  printing is disabled. [Upstream changelog](https://components.espressif.com/components/espressif/mdns/versions/1.15.1/changelog?language=en).
- Set the component's optional console and continuous browse/cache flags off in common defaults.
  With the CLI enabled, 1.15.1's CMake requires the console in the current ESP-IDF build mode.
  The build selects STA/AP interfaces and a CPU0 responder task with a 4 KiB configured stack.

## Build evidence

The reconfigured ESP32-S3 build graph includes the mDNS responder and excludes its console,
browser and cache translation units. The ordinary image and linker-map comparison include
the release and both feature flags together.

| Ordinary build metric | 1.11.3 | 1.15.1 | Delta |
| --- | ---: | ---: | ---: |
| Image bytes | 1,840,000 | 1,835,264 | −4,736 |
| Linked mDNS flash code + data bytes | 28,819 | 24,242 | −4,577 |
| Linked mDNS internal static bytes | 2,162 | 2,158 | −4 |

`./tools/check.sh full` passed, including fresh protected-storage and paired ordinary/no-sensors
profile evidence. The protected-storage and no-sensors images are 1,844,160 and 1,760,480 bytes.
The context audit and patch whitespace check passed.

## Target acceptance

After owner-authorized deployment, query the station's `.local` name on the same LAN and confirm
it resolves to its STA address and serves Web over that name. Repeat on the captive AP and verify
the multicast reply on UDP 5353 separately from the captive DNS fallback. Check discovery and Web
after a controlled STA reconnect without resetting the station. Use `/api/diagnostics/platform`
to compare lifetime minimum free internal heap, largest free block and station-loop latency with
an equivalent baseline. Keep network and device identifiers in local evidence.
