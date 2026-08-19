# Sensor station architecture

Last updated: 2026-08-19

The diagrams show how the C++ components exchange readings, compensation inputs and diagnostics.
The [SRS](SRS.md) takes precedence if the implementation differs.

The primary requirement anchors are `ARCH-001` through `ARCH-017`, `DISC-001` through `DISC-014`,
`DRV-001` through `DRV-035`, `DATA-001` through `DATA-026`, `AGG-001` through `AGG-012`, and
`EVAL-001` through `EVAL-013`.

## Architectural boundary

`main/sensor_station.cpp` is the current product composition root. It owns the ESP-IDF adapter and all
long-lived bounded orchestration state. Hardware-independent contracts and processing live in
`components/aqi_core`; optional physical-device implementations live in `drivers/<family>` and are
selected at build time.

The components divide the work as follows.

- providers identify a supported physical device and create their statically owned driver only after a
  positive match;
- drivers acquire, validate, timestamp, and classify source-owned raw metrics;
- the aggregator selects one canonical source independently for each capability;
- evaluators consume canonical or previously derived metrics and append derived product results;
- a driver may receive a canonical or derived value for compensation only if the value meets
  its declared input contract;
- diagnostics and future presentation consume common contracts and do not access concrete drivers or
  sensor registers.

## Component and dependency direction

```mermaid
flowchart LR
    subgraph platform[ESP-IDF target]
        idf[ESP-IDF I2C and monotonic time]
        main[main<br/>StationRuntime composition root]
    end

    subgraph core[aqi_core mandatory component]
        contracts[metric and driver contracts]
        registry[SensorProviderRegistry]
        input[DriverInputGraph]
        aggregator[Aggregator]
        pipeline[EvaluatorPipeline]
    end

    subgraph optional[build-time optional components]
        scd4x[drivers/scd4x]
        scd30[drivers/scd30]
        bosch[drivers/bosch_env]
        sgp30[drivers/sgp30]
        sps30[drivers/sps30]
    end

    subgraph shared[shared protocol component]
        sensirion[sensirion_i2c CRC codec]
    end

    idf --> main
    main --> core
    main --> optional
    optional --> contracts
    scd4x --> sensirion
    scd30 --> sensirion
    sgp30 --> sensirion
    sps30 --> sensirion
```

Dependency arrows point toward a dependency. `aqi_core` does not depend on ESP-IDF or a concrete sensor.
The optional components expose only registration functions and the project-owned interfaces to `main`.
Kconfig removes a disabled driver's implementation and registration from the configured target source
graph.

## Startup and topology construction

Startup discovery is separate from recurring acquisition. Providers are registered statically, a probe
is run only for declared endpoints, and no runtime driver is admitted on address ACK alone.

```mermaid
flowchart TD
    boot[run_sensor_station] --> bus[Initialize EspI2cBus]
    bus --> register[Register enabled providers]
    register --> endpoint[Begin configured endpoint probe]
    endpoint --> candidates[SensorProviderRegistry filters providers by endpoint]
    candidates --> probe[ISensorDriverProvider begin_probe / step_probe]
    probe --> decision{Positive identity?}
    decision -- no --> absent[Try remaining matching providers, then report optional device absent]
    absent --> more
    decision -- yes --> create[Provider returns its statically owned ISensorDriver]
    create --> sources[Register source descriptors in Aggregator]
    create --> inputs[Register driver and input descriptors in DriverInputGraph]
    sources --> more{More configured endpoints?}
    inputs --> more
    more -- yes --> endpoint
    more -- no --> buildInputs[Build bounded acyclic driver-input order]
    buildInputs --> buildEvaluators[Register and build EvaluatorPipeline DAG]
    buildEvaluators --> start[Start drivers in dependency order]
    start --> loop[Enter common recurring scheduler loop]
```

The currently enabled providers are `Scd41Provider`, `Scd30Provider`,
`BoschEnvironmentalProvider`, `Sgp30Provider`, and `Sps30Provider`. Each provider owns exactly one
concrete driver object because PoC iteration 1 does not support multiple instances of one model.

The resulting topology is immutable during ordinary operation. A future controlled rescan may rebuild
it; periodic hot-plug scanning and automatic adoption are not part of the PoC.

## Recurring sensor and data flow

One scheduler loop may service zero or more due drivers. Sensor cadences remain independent; this is not
a synchronized measurement round and no common sample history is accumulated.

```mermaid
flowchart LR
    clock[Monotonic scheduler deadline] --> service[ISensorDriver::service]
    service --> io[II2cBus bounded transaction]
    io --> sensor[Physical sensor]
    sensor --> io
    io --> service

    service --> result[DriverOperationResult]
    result --> events[Lifecycle and acquisition events]
    result --> raw[Validated raw Metric view]

    raw --> ingest[Aggregator::ingest]
    health[Driver state] --> select
    ingest --> select[Aggregator::canonical per capability]
    select --> canonical[Canonical metrics with selected-source provenance]

    canonical --> eval[EvaluatorPipeline]
    eval --> humidity[absolute_humidity_sensirion_v1]
    eval --> attention[indoor_attention_v1 results]

    canonical --> inputSet[Driver-input candidate set]
    humidity --> inputSet
    inputSet --> inputGraph[DriverInputGraph validation, coalescing, pacing]
    inputGraph --> update[ISensorDriver::update_input]
    update -. affects later device samples .-> service

    events --> diagnostics[Bounded structured diagnostics]
    raw --> diagnostics
    canonical --> diagnostics
    humidity --> diagnostics
    attention --> diagnostics
    inputGraph --> diagnostics

    canonical --> presentation[Future presentation-neutral snapshot / adapter]
    attention --> presentation
    diagnostics --> presentation
```

The solid path is the forward measurement path. The dashed feedback edge is deliberately constrained:

- its source is a canonical or derived metric, never another driver's raw value;
- `DriverInputGraph` checks capability, quality, age, domain, driver state, coalescing, and minimum
  application interval before calling `update_input`;
- input application does not change source priority and does not cause recursive re-aggregation in the
  same cycle;
- an applied pressure or absolute-humidity value affects the sensor's later physical measurements;
- a missing, rejected, stale, or failed optional input remains diagnostic and does not block acquisition.

The implemented feedback paths are:

| Producer | Common metric | Consumer | Purpose |
|---|---|---|---|
| Canonical BME280/BMP280 pressure source | `atmospheric_pressure` | SCD41 | Ephemeral pressure compensation |
| Canonical BME280/BMP280 pressure source | `atmospheric_pressure` | SCD30 | Ephemeral pressure compensation |
| `AbsoluteHumidityEvaluator` from canonical temperature and RH | `absolute_humidity` | SGP30 | Ephemeral humidity compensation |

SPS30 and the Bosch environmental driver declare no runtime inputs in the current profile.

## One recurring cycle

The current target composition executes these stages in order. The cycle ID in DEBUG/INFO records groups
records produced by the same scheduler iteration; it does not mean that every sensor produced a new
sample in that iteration.

```mermaid
sequenceDiagram
    participant S as StationRuntime scheduler
    participant D as Due ISensorDriver instances
    participant A as Aggregator
    participant E as EvaluatorPipeline
    participant I as DriverInputGraph
    participant O as Diagnostics / future presentation

    S->>D: service(now_ms) for each due driver
    D-->>S: raw metrics, lifecycle state, events, next_action_ms
    S->>A: update driver state and ingest raw metrics
    S->>A: canonical(capability, now_ms) for every catalog output
    A-->>S: selected canonical metrics and source changes
    S->>E: evaluate(canonical inputs, now_ms)
    E-->>S: derived metrics and AttentionSnapshot state
    S->>I: dispatch(canonical pressure + derived absolute humidity)
    I->>D: update_input only for eligible bindings
    D-->>I: applied, pending, rejected, or failed result
    S->>O: bounded raw/canonical/derived/input/lifecycle records
    opt accepted sample and periodic snapshot deadline
        S->>O: canonical and complete attention summary
    end
```

`next_deadline()` takes the earliest driver action, pending input action, and periodic snapshot deadline.
Drivers therefore expose bounded state-machine steps instead of creating private recurring tasks or
blocking the common loop until a sensor becomes ready.

## Data contracts and ownership

Every environmental or derived value uses the same fixed-size `Metric` contract. Units belong to the
static capability catalog and are not repeated in each metric instance.

| Stage | Kind/contract | Owner and lifetime | Meaning |
|---|---|---|---|
| Driver output | `MetricKind::raw`, `DriverOperationResult::metrics` | Concrete driver owns a bounded metric buffer; returned `span` is valid until its next mutating operation | One validated source measurement with acquisition time, quality, and physical-instance provenance |
| Source selection | `CanonicalResult` / `MetricKind::canonical` | `Aggregator` owns one bounded source slot per registered source/capability | Highest-priority currently eligible source for one capability; no averaging or fusion |
| Evaluation | `MetricKind::derived`, `EvaluatorPipeline::derived_outputs()` | Pipeline owns bounded workspace until its next evaluation | Absolute humidity and typed attention outputs derived from canonical/earlier derived inputs |
| Driver feedback | `DriverInputUpdate` and `DriverInputDiagnostic` | `DriverInputGraph` owns bounded binding/pending state; driver owns its diagnostic state | Validated, paced manufacturer-supported context plus observable application state |
| Device health | `DriverDiagnosticSnapshot` and `DiagnosticEvent` | Concrete driver owns lifecycle state; operation returns at most two bounded events | Hardware/acquisition state, separate from environmental quality |
| Human-oriented result | `AttentionSnapshot` plus derived attention metrics | `AttentionEvaluator` owns its last bounded snapshot | CO2, PM, VOC, comfort, overall severity, dominant factor, and action |

`MetricProvenance` retains the producing algorithm/driver, primary physical source, additional bounded
source identities, and contributor capabilities. Canonical selection preserves physical provenance;
derivations merge it rather than replacing it with an untraceable value.

## Interface inheritance

Only stable substitution points use virtual dispatch. Concrete implementations are final and statically
owned; RTTI, heap-owned polymorphism, and concrete implementation inheritance are absent.

```mermaid
classDiagram
    class II2cBus {
        <<interface>>
        +write(address, bytes) IoStatus
        +read(address, bytes) IoStatus
        +write_read(address, writeBytes, readBytes) IoStatus
    }
    class EspI2cBus
    II2cBus <|.. EspI2cBus

    class ISensorDriverProvider {
        <<interface>>
        +endpoints() span
        +begin_probe(endpoint, now) ProbeResult
        +step_probe(bus, now) ProbeResult
        +create(bus) ISensorDriver*
        +reset()
    }
    class Scd41Provider
    class Scd30Provider
    class BoschEnvironmentalProvider
    class Sgp30Provider
    class Sps30Provider
    ISensorDriverProvider <|.. Scd41Provider
    ISensorDriverProvider <|.. Scd30Provider
    ISensorDriverProvider <|.. BoschEnvironmentalProvider
    ISensorDriverProvider <|.. Sgp30Provider
    ISensorDriverProvider <|.. Sps30Provider

    class ISensorDriver {
        <<interface>>
        +identity() DriverIdentity
        +capabilities() span
        +input_descriptors() span
        +start(now) DriverOperationResult
        +service(now) DriverOperationResult
        +update_input(update, now) DriverInputResult
        +diagnostics() DriverDiagnosticSnapshot
        +shutdown(now) DriverOperationResult
    }
    class Scd41Driver
    class Scd30Driver
    class BoschEnvironmentalDriver
    class Sgp30Driver
    class Sps30Driver
    ISensorDriver <|.. Scd41Driver
    ISensorDriver <|.. Scd30Driver
    ISensorDriver <|.. BoschEnvironmentalDriver
    ISensorDriver <|.. Sgp30Driver
    ISensorDriver <|.. Sps30Driver

    class IEvaluator {
        <<interface>>
        +descriptor() EvaluatorDescriptor
        +evaluate(inputs, now, outputs) EvaluationStatus
        +reset()
    }
    class AbsoluteHumidityEvaluator
    class AttentionEvaluator
    IEvaluator <|.. AbsoluteHumidityEvaluator
    IEvaluator <|.. AttentionEvaluator
```

Host-test fake buses, drivers, providers, and evaluators implement the same interfaces but are test-local
types rather than production subclasses shown above.

## Composition and ownership

Inheritance does not describe most of the design. The composition root and provider objects establish
the actual lifetimes; registries and pipelines retain bounded non-owning pointers to those objects.

```mermaid
classDiagram
    class StationRuntime {
        <<composition_root>>
    }
    class EspI2cBus
    class SensorProviderRegistry {
        non_owning_provider_slots
    }
    class DriverInputGraph {
        non_owning_driver_slots
        bounded_input_bindings
    }
    class Aggregator {
        bounded_source_slots
    }
    class EvaluatorPipeline {
        non_owning_evaluator_slots
    }
    class AbsoluteHumidityEvaluator
    class AttentionEvaluator
    class ISensorDriverProvider
    class ISensorDriver
    class IEvaluator
    class DriverLifecycle {
        <<value_helper>>
    }

    StationRuntime *-- EspI2cBus
    StationRuntime *-- SensorProviderRegistry
    StationRuntime *-- DriverInputGraph
    StationRuntime *-- Aggregator
    StationRuntime *-- EvaluatorPipeline
    StationRuntime *-- AbsoluteHumidityEvaluator
    StationRuntime *-- AttentionEvaluator

    SensorProviderRegistry o-- ISensorDriverProvider : non-owning registration
    DriverInputGraph o-- ISensorDriver : non-owning registration
    EvaluatorPipeline o-- IEvaluator : non-owning registration
    ISensorDriverProvider *-- ISensorDriver : concrete provider owns one
    ISensorDriver *-- DriverLifecycle : each concrete driver composes one
```

The final two relations describe the concrete implementations, not storage inside the abstract base
types. Every concrete provider contains one concrete driver value. Every concrete driver contains one
`DriverLifecycle` value for common error-counting, recovery-step selection, and failed-reprobe pacing.
Sensor protocol phases, command timing, conversion, and warm-up rules remain in the concrete driver;
`DriverLifecycle` is intentionally not a base-class state-machine hierarchy.

`Aggregator`, `SensorProviderRegistry`, `DriverInputGraph`, `EvaluatorPipeline`, and `StationRuntime` are
also not subclasses of a framework base. They are cohesive fixed-storage services composed directly
because the current product has no accepted runtime substitution need at those seams.

## Concrete source map

| Responsibility | Primary source |
|---|---|
| Common metric, identity, provenance, quality, and bounded containers | [`components/aqi_core/include/aqi/core/metric.h`](../components/aqi_core/include/aqi/core/metric.h) |
| I2C, provider, runtime-driver, input, lifecycle-operation contracts | [`components/aqi_core/include/aqi/core/sensor_driver.h`](../components/aqi_core/include/aqi/core/sensor_driver.h) |
| Positive-match provider registry | [`components/aqi_core/include/aqi/core/sensor_registry.h`](../components/aqi_core/include/aqi/core/sensor_registry.h) |
| Common lifecycle policy helper | [`components/aqi_core/include/aqi/core/driver_lifecycle.h`](../components/aqi_core/include/aqi/core/driver_lifecycle.h) |
| Canonical source selection | [`components/aqi_core/include/aqi/core/aggregator.h`](../components/aqi_core/include/aqi/core/aggregator.h) |
| Driver-input graph and dispatch | [`components/aqi_core/include/aqi/core/driver_input.h`](../components/aqi_core/include/aqi/core/driver_input.h) |
| Evaluator interface and DAG | [`components/aqi_core/include/aqi/core/evaluator.h`](../components/aqi_core/include/aqi/core/evaluator.h) |
| Absolute-humidity derivation | [`components/aqi_core/include/aqi/core/absolute_humidity.h`](../components/aqi_core/include/aqi/core/absolute_humidity.h) |
| Indoor attention evaluation | [`components/aqi_core/include/aqi/core/attention.h`](../components/aqi_core/include/aqi/core/attention.h) |
| ESP-IDF adapter, static composition, scheduler, diagnostics | [`main/sensor_station.cpp`](../main/sensor_station.cpp) |
| Concrete sensor providers/drivers | [`drivers/scd4x`](../drivers/scd4x), [`drivers/scd30`](../drivers/scd30), [`drivers/bosch_env`](../drivers/bosch_env), [`drivers/sgp30`](../drivers/sgp30), [`drivers/sps30`](../drivers/sps30) |

## Current endpoint and deferred boundaries

The implemented target endpoint is a headless development composition. It emits bounded structured
UART/USB diagnostics and retains `AttentionEvaluator::last_snapshot()`. A complete multi-device,
multi-metric presentation snapshot is not yet assembled as one public object.

`StationSnapshot` exists in `station_model.h`, but the current target does not construct it and its fields
cover only one sensor-health record plus CO2, temperature, and RH. It shall not be treated as the final
five-device UI contract. Phase 7 must define or revise the presentation-neutral snapshot before a display
adapter is implemented, while preserving the sensor/aggregation/evaluator boundaries above.

The following paths remain outside this implemented flow:

- accepted-inventory persistence and explicit hardware replacement acceptance;
- the final common populated-bus discovery/recovery service;
- display, touch/input, screen navigation, and rendering;
- MQTT, Home Assistant, network services, and long-term measurement history.
