# Sensor-driver integration contract

Last updated: 2026-12-27

[Architecture](ARCHITECTURE.md) shows how the station discovers drivers, reads sensors
and sends compensation inputs back to them.

For each optional driver, check registration, source selection, tests and documentation. See `SRS.md` for the required behavior.

## Verification strategy

This provider/capacity checklist applies to environmental sensors. A board-owned driver such as
VEML7700 instead declares `set(ENENRA_DRIVER_ROLE "local_system")` in its component CMake file and
keeps the same positive `ENENRA_DRIVER_*` source gate, a maintained default selection, target
endpoint/composition, host-test subtree, and manufacturer README audit. The integration analyzer checks
those common points and source exclusion, but forbids environmental capacity/provider contributions.
Such a driver publishes a dedicated system contract, not fake environmental capabilities or a no-op
provider. `LIGHT-001` through `LIGHT-005` define the first implementation of this boundary.

Test supported profiles. Exhaustively combining `N` driver flags (`ENENRA_DRIVER_*`)
would require `2^N` builds.

## Manufacturer reference workflow

Review the datasheet and product documentation alongside the manufacturer's implementation
when one exists. Prefer the upstream repository so you can check its revision history, tests,
examples, issues, license and generated protocol code. Even an official package needs this
review and must meet the project driver contract.

Before implementing or materially changing a driver:

1. Find the manufacturer's official repository/component and pin the exact reviewed commit or release.
   If none exists, record where and when the search was performed rather than silently falling back to a
   community wrapper.
2. Compare positive identity, commands/registers, payload layout, checksums, unit conversion/compensation,
   technically admissible output domains, guaranteed accuracy/performance bands, saturation/clamping and
   sentinel semantics, minimum timing, expected production cadence, maximum legitimate no-progress interval,
   lifecycle/modes, error/status access, maintenance, calibration, and persistence behavior. A
   single `ready=false` can be normal. Set a deadline for the next measurement. Do not infer that
   a guaranteed-performance interval is the complete output domain. A discrepancy between official code and current product documentation stops
   implementation until it is resolved or bounded explicitly.
   For an algorithm that requires a fixed cadence, specify whether the deadline is completion-relative or anchored
   to an absolute monotonic phase, and define missed-slot behavior explicitly. Do not replay physical samples,
   invent missing values, or run a stateful estimator in a catch-up burst unless the manufacturer requires it.
3. Record the reference, revision, compared surface, result, and every deliberate project difference in
   the component README. Research-only comparison does not make the upstream code a linked dependency;
   copied/adapted material still requires license retention and `THIRD_PARTY_NOTICES.md`.
4. Add protocol vectors and negative cases from independently usable published evidence without copying
   test code blindly. The project still owns positive discovery, non-blocking lifecycle, fixed storage,
   capability/source-ID mapping, input contracts, diagnostics, and error semantics. Product preference is
   reviewed separately in station composition.

Probe checks identity evidence, not measurement quality or algorithm readiness.
If model evidence requires a measurement-related command, validate that command's documented response
format and integrity independently of acquisition-domain limits; test valid startup/sentinel replies as well
as malformed frames and unsupported commands.

Component taxonomy follows the manufacturer's current product-family classification rather than the
project's current SRS subset. A family component may therefore begin with one supported model, but it
enumerates every positively supported variant and models its capabilities, timing, limits, identity, and
maintenance explicitly. The family name alone never claims that all manufacturer variants are supported.
Conversely, a common address, register map, marketing category, or reusable project helper does not invent
a family absent from manufacturer taxonomy; such a component lists the supported products explicitly. A
family-level protocol helper may coexist with a model-specific provider without registering the other
family variants.

When the official protocol exposes no variant identity and the enumerated variants differ only in a
specification that Enenra does not represent or use, the component may intentionally collapse them to one
family-level runtime model and source contract. The SRS and component README must record the supported
variants, the reviewed differences, why none changes capabilities, admissible domains, quality, timing,
lifecycle, maintenance, inputs, persistence, or product preference, and that firmware does not claim to
identify the physical accuracy variant. Do not add a user setting or hardware-profile assertion solely to
manufacture an exact model label that has no behavioral consequence.

User-invokable maintenance is opt-in per operation, not implied by implementing `ISensorDriver::maintain()`.
A driver advertises only operations separately accepted by the SRS and manufacturer audit. For each advertised
operation, its README and tests must fix valid lifecycle/mode prerequisites, acquisition exclusion, timing/deadline,
success evidence, exact failure mapping, recovery, retry policy, persistence/NVM behavior, and whether presentation
must react. An empty operation span is the complete unsupported contract. Station/Web code routes typed operations
by concrete instance and must not contain a sensor-family branch or expose an unadvertised enum value as an action.

Instead, validation remains linear:

1. Every driver has deterministic host protocol/provider/driver tests through the common contracts.
   Link the family into `sensor_contract_test` and add a [bus fixture](../firmware/tests/host/drivers/contract/sensor_contract_test.cpp)
   for each distinct model profile. The suite checks all sources against the full station catalogue.
   Declare input and maintenance lists even when empty. Use the stateless unsupported defaults
   for empty lists. Exercise each advertised operation and the diagnostic for each declared input
   through `ISensorDriver`. See [shared code ownership](CODING_STANDARD.md#sharing-code).
2. The default target profile builds all currently maintained drivers together, catching integration,
   source-preference mapping, registration, symbol, and resource interactions.
3. `tools/check-driver-integration.py` checks each component's flag, metadata, source gate,
   registration, host tests and documentation. It compares compiled sources and capacity
   definitions with the actual configuration. Disabled drivers contribute no live capacity.
4. Fresh builds use [the maintained list](../firmware/sdkconfig.defaults). Set the driver flag
   to `y` for a supported driver. To keep an older family available only by request, explicitly
   disable it there and keep its menu option. Local selections survive incremental builds.
5. When changing a source gate, check the affected selection with `menuconfig` and the ordinary
   build. Confirm that disabling the driver removes its implementation and registrations.
   No separate firmware variant is required for every flag combination.
6. The clean check reports linked costs for the selected components from the ordinary map.

Station orchestration is mandatory and owns a registry whose capacity is derived from the enabled driver
families. Each driver gates only its own source, registration, and capacity contributions. Adding another
family therefore requires no model-specific composition expression and cannot disable the station shell.

When provider endpoints overlap, the station opens one physical transport handle for an address
with a shared electrical profile. Each provider owns one runtime instance and is claimed when it
creates a driver. Discovery skips claimed providers and previously matched physical endpoints until
the next batch. Address collisions between two simultaneously wired devices still need a wiring or
address-selection change. BMP58x and the optional SHT4x endpoint at `0x46` exercise this rule.

## Required integration points

| Location | Required change | Enforced by |
|---|---|---|
| `docs/SRS.md`, `docs/DECISIONS.md`, `docs/OPEN_QUESTIONS.md` | Accept model behavior, capability/input descriptors, product source preference, timing, failure, maintenance, and verification boundary before implementation | Project review |
| `firmware/drivers/<family>/Kconfig` | Declare exactly one positive `ENENRA_DRIVER_*` flag, hidden conditional `ENENRA_CAPACITY_<FAMILY>_{PROVIDERS,INSTANCES,ENDPOINTS,SOURCES,INPUTS}` values that become zero when disabled, and unconditional `ENENRA_CAPACITY_<FAMILY>_INVENTORY_DEVICES` retained for accepted-inventory compatibility | Driver-integration check and target-profile build |
| `firmware/drivers/<family>/CMakeLists.txt` | Gate private source directories with that exact `CONFIG_ENENRA_DRIVER_*`; keep public registration headers available | Driver-integration check plus target builds |
| `firmware/drivers/<family>/include/enenra/sensors/*_registration.h` | Expose exactly one narrow `register_*_provider(SensorProviderRegistry&)` seam; do not expose the concrete driver | Driver-integration check |
| `firmware/drivers/<family>/<family>/` | Keep private protocol, provider, and runtime implementation together; use `.h`; retain fixed ownership and no recurring allocation; separate hard protocol/admissible-domain failures from accepted manufacturer accuracy/performance caveats; assign initial metric quality in the driver; for a polled ready flag, retain normal ready=false semantics only through the manufacturer/SRS-owned no-progress deadline and then enter lifecycle policy with a specific status and retained `readiness` context; for each separately commanded runtime input, compare the encoded device value, report `unchanged` without a command, preserve last physical application evidence, invalidate the comparison after reinitialization, and advance the existing non-blocking next-command deadline by every manufacturer-required post-command completion time after a physical write; map every known failure to a specific common status and operation context; propagate the fixed-size attempted I/O operation and native bus detail whenever a runtime transport failure enters lifecycle policy; expose a safe manufacturer status register through the common device-status snapshot when available; advertise only accepted maintenance operations and keep their non-blocking state/result in the common diagnostic; statically assert capacity metadata against provider/endpoint/capability/input descriptors | Driver-integration check, compiler, embedded policy, format, static analysis, host tests |
| `firmware/main/station/sensor_station.cpp`, `station_profile.h`, and `source_preferences.h` | Under the same `CONFIG_ENENRA_DRIVER_*`, include the registration seam and add one configured-provider row with its registration function, discovery endpoints and traversal order. Add the fixed bus profile and every source-capability ID in the ordered product-preference catalogue. Preserve registration precedence at shared physical endpoints. | Driver-integration check; catalogue host tests and runtime missing-mapping rejection; target/default hardware review for discovery/profile |
| `firmware/sdkconfig.defaults` | Set the maintained driver selection explicitly | Driver-integration check and ordinary build |
| `firmware/tests/host/drivers/<family>/CMakeLists.txt` and tests | Own protocol vectors, positive/negative identity, specific size/checksum/malformed/validation status mapping, hard output-domain rejection and accepted accuracy-band degradation where applicable, preservation of original degraded values, cadence/command-completion/freshness/tolerated-error/recovery consistency, normal ready=false behavior through the exact no-progress boundary and recovery after the configured consecutive overdue misses, current-error clearing without erasing boot-lifetime acquisition evidence, non-zero fake native transport-detail and write/read attribution retention through lifecycle/event diagnostics, lifecycle/conformance, recovery, safe device-status behavior or explicit unsupported evidence, capability/input mapping including changed-write/unchanged-no-write/reinitialization reapply/post-write quiet time, exact advertised maintenance success/busy/unavailable/failure/timeout behavior or empty-span rejection, and shutdown evidence | Driver-integration check, normal and sanitized CTest |
| `firmware/web/src/presentation.ts` | Add an explicit human-facing label for every project-owned driver family/model identifier exposed by the Web API when acronym/case/punctuation cannot be recovered generically. Keep the machine identifier unchanged; the generic formatter is only a fallback for extensible technical diagnostics, not the authority for known product vocabulary | Web type/build check and target browser QA |
| `firmware/drivers/<family>/README.md` and license/attribution files | Record the component boundary, official implementation/revision audit or explicit absence, compared surface, deliberate differences, manufacturer-code provenance, supported family variants, requirement links, hardware evidence, and non-claims | Driver-integration check and review |
| [Supported sensors](../README.md#supported-sensors) | Update the supported models, readings and default build coverage | Project review |
| `docs/ARCHITECTURE.md` | Add the concrete provider/driver leaves and update flow, ownership, inputs, or deferred boundaries when affected | Project review |
| `PLAN.md`, `STATUS.md`, `MEMORY.md`, hardware record | Record the task, checks, hardware results and remaining limits | Project review |

For a manufacturer-specific intermittent fault, first retain the ordinary common error and compact
diagnostic. Get approval for a focused investigation before adding a larger in-memory trace.
Keep it in the driver and remove it once you confirm or rule out the suspected cause. Do not copy
the raw-frame ring into every `StationModel` device slot.
Never poll registers from HTTP or let a diagnostic reread change the original measurement. The
retired `BOSCH-007` trace is the current example: evidence showed
that the suspected sentinel collided with a valid enabled-channel raw code, so production now compensates
that code and validates only the resulting physical domain.

When a driver introduces a **new capability ID**, registration and source preference are not enough:
extend the core metric catalog, the station's canonical-result update and complete-model assembly, and any
accepted history/presentation projections. Before calling `StationModel::finish()`, the station
checks the added metric count against the expected capability mask. A missing capability
invalidates the snapshot and leaves `/api/station` in `starting` despite healthy drivers.
After the controlled inventory acceptance, verify that `/api/station` is `ready` and contains the new
metric with its source and unit. Driver-only host tests and a successful target build do not prove this
end-to-end publication path.

Also add the capability to the ordered presentation catalogue in
`firmware/presentation/environment_summary/include/enenra/presentation/metric_presentation.h` (`UI-040`).
Choose its broad group and `show_in_summary` eligibility explicitly; compilation rejects an omitted,
duplicate or reordered entry. Eligibility is shared by Web Status and the primary display and does not
replace equivalent-metric selection, assessment disposition or actual presence checks. Eligible numeric
readings join their catalogue group automatically; add suitable human labels, units and any accepted
trend representation, rather than another per-metric summary-slot/member list. Auxiliary readings remain available outside the primary summaries.

For a new exposure, pollution, ventilation or comfort measurement, follow `EVAL-014` and `AQI-020`.
Include its versioned Room condition domain or factor when adding support for the measurement. If
evidence is missing, get the owner's approval to display readings without rating them.
Record that temporary exception in the requirements and track the open question or task.
The checklist must cover bands/time basis, quality/freshness, window/hysteresis, factor/action/tie order,
profile encoding and configuration, human-facing mappings, and deterministic tests, or cite the exact SRS
reason that the capability is permanently informational. Do not merge a new pollutant into a merely similar
existing factor, and do not treat driver/canonical/history/UI success as evaluator coverage.

For inputs carried inside each measurement command (SGP4x), the separate-configuration idempotence rule
does not apply: acknowledge cached observations as `staged`, recheck the complete pair at command time,
and record physical application only after a successful canonical-pair write (`SGP4X-005`, `DRV-037`).
Test missing/stale-member fallback to both defaults and preservation of historical application evidence.

The endpoint entry in `firmware/main/station/station_profile.h` is temporary ownership of the current fixed bench
adapter. When `REQ-I2C-01` produces the general discovery/bus service, this checklist and its analyzer
shall move that responsibility to the resulting board-profile/catalog contract rather than preserving a
second manual list.

## Addition procedure

1. Close only the `Q-*` items that affect the new driver and update the normative/decision documents.
2. Record the assessment disposition of every new capability under `EVAL-014`/`AQI-020`; complete its
   evaluator/profile work or create the explicit owner-accepted observation-only exception and blocking task.
3. Create the component, positive flag, six capacity-metadata entries, public registration interface, private
   implementation and metadata assertions, README, and any required third-party attribution.
4. Add the conditional registration/discovery entry in `firmware/main/station/sensor_station.cpp`, the
   endpoint/bus profile in `station_profile.h`, every source-capability pair at its product position in
   `source_preferences.h`, and the maintained selection in `firmware/sdkconfig.defaults`.
5. Add the owned host-test subtree and requirement-linked cases, including specific common error mappings,
   non-zero fake native transport-detail retention wherever the failure enters lifecycle policy, exact advertised
   maintenance behavior or empty-span rejection, and either the safe manufacturer status/error path or evidence
   that automatic status/self-test access is unsupported or disruptive. A periodic status path must also prove its
   exact bounded cadence, acquisition/lifecycle isolation, and suppression of identical contiguous reports.
6. Add any required explicit Web presentation label for the family/model token and verify its rendered spelling/case;
   do not alter the stable API, log, MQTT, inventory, or driver identity to fix presentation.
7. Check the affected driver. New families change the build graph and need the [full check](../CONTRIBUTING.md#required-checks).
8. Flash only a profile/hardware assembly that the task explicitly selects, then record identity,
   duration, observed states, data flow, failures and what remains untested.

For an accepted maintenance extension, declare only implemented operations and preserve the typed
parameter/confirmation route through parser, mailbox, station and driver. Document reference bounds,
preparation and command deadlines, acquisition/input exclusion, persistence, rollback limits and
completion evidence. Calibration state is not a lifecycle error or calibration provenance. Test every
mutating transaction's lost acknowledgement/readback, no automatic replay, and fresh-sample admission
after failure. Never perform a real reference-dependent calibration as a routine implementation test.

Do not add per-driver target profiles solely to demonstrate flag permutations. If the integration check
cannot express a newly required touchpoint, extend the check and this document in the same driver task.

Conditional capacity metadata describes everything the enabled family can contribute to the live sensor
path. `INVENTORY_DEVICES` instead remains non-zero while the family is disabled so a persisted accepted
identity still fits the inventory and `StationModel` as an explicit unsupported-device fault. Under
`DEC-089`, the startup registry includes only expected compiled families when the accepted inventory
is valid. First enrollment and the separate rescan registry use the complete compiled set. Web Diagnostics
controls request rescan and acceptance or rejection. The station task owns quiescing, discovery, and
persistent changes.
