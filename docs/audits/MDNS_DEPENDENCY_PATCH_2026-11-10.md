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

The current ordinary image answered a multicast IPv4 A query addressed to UDP 5353 with the
station's STA address. Web returned HTTP 200 with the discovered `.local` name as its authority.
The recorded boot-level minimum free internal heap was 27,520 bytes, the largest free block
was 32,768 bytes and the sampled station-loop maximum pass was 8,677 µs. These observations
include normal workload and the preceding weather tests.

In an owner-controlled STA interruption, HTTP polling observed 77.7 seconds between the first
unreachable sample and the first successful sample. That interval includes the induced outage.
Monotonic uptime advanced across the interruption, the station model generation increased and
all seven sensors were operational with zero acquisition errors at recovery. The first multicast
probe immediately after Web returned timed out. A subsequent UDP 5353 query received the A
answer, and an HTTP request through the normal system resolver using the `.local` name returned
200. Captive access was inactive at recovery. The boot-level internal heap minimum stayed
at 27,520 bytes. The largest free block was 32,768 bytes and the latest station-loop maximum
pass was 10,116 µs.

On this configured image, captive activation is available on startup without accepted Wi-Fi
credentials. The local recovery entry point is pending. Use an unconfigured target for the
captive test, or verify after local recovery is available.

From a client joined to the captive Wi-Fi, substitute the station's actual `.local` name and run:

```sh
dig @224.0.0.251 -p 5353 enenra-XXXXXX.local A +norecurse +noedns +time=3 +tries=1
```

The A record must contain the captive AP IPv4 address. This query goes directly to multicast
UDP 5353. A portal opened through the captive DNS responder on port 53 is separate evidence.

The [December retest](../WORK_HISTORY.md#captive-ap-mdns) verified this multicast query from the
captive AP and confirmed LAN/MQTT recovery after ending setup.
