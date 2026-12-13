# EdgeForesight — Architecture Description

| | |
|---|---|
| **Status** | Draft v0.5 — for review |
| **Scope** | Target architecture of the whole system: device, training pipeline and gateway. It describes what the system is made of and how it works, not when each part is delivered: see the [roadmap](../../ROADMAP.md). |
| **Inputs** | [System requirements](../reqs/system.sdoc) |
| **Decisions** | [ADRs](adr/) |
| **Structure** | Goals first, then views from the outside in: context, containers, components, runtime, deployment and data, then concepts that cut across all of them. Views are technology-neutral; the last section maps each element to the technology chosen and to the ADR that justifies it. Diagrams follow the C4 model, which describes a system at increasing levels of zoom: context (the system and its environment), containers (the deployable and executable units), components (the building blocks inside a container). Details of each topic are in the [design notes](notes/). |

### Revision history <!-- omit from toc -->

**v0.8 — 2026-12-12**

Application designed:

- §5.2: application, state machine and composition root, with a link to the application design note

**v0.7 — 2026-12-10**

Features, detection and results designed:

- §5.2: placeholder feature set, detector interface and reference detector, results and console transport, with a link to the detection design note

**v0.6 — 2026-12-03**

Acquisition component designed:

- §5.2: acquisition split into sample collector, ring buffer and windower behind one facade, with a link to the acquisition design note

**v0.5 — 2026-11-29**

Layers mapped to the source tree and to the usual embedded vocabulary:

- §5.1: where each layer lives in the repository; correspondence with HAL, OSAL and BSP
- adapters in `src/adapters/`, grouped by technology; board differences in `app/boards/`
- §9.4: board specifics in devicetree overlays and board configuration files
- §5.3: behaviour in the software requirements, interface specification in the port headers

**v0.4 — 2026-11-29**

Port binding decided and clock typed:

- ADR-0008 added to the decisions and to the technology mapping
- clock contract: `now_us()` returns a `std::chrono` duration in microseconds

**v0.3 — 2026-11-29**

Port contracts aligned with the port headers:

- statuses only for operations that can fail
- `read(buffer) → count`, `now_us()`, `dropped_count()` on log and transport
- thread rules of the clock, log and transport stated
- health record: activity counters and errors per module

**v0.2 — 2026-11-26**

Firmware language decided:

- ADR-0007 added to the decisions and to the technology mapping
- Verification reduced to unit, integration and board tests, with a testing note

**v0.1 — 2026-11-25**

First version of the target architecture:

- essential and desirable quality goals
- technology-neutral context, container, component, runtime, deployment and data views
- language-neutral port contracts
- crosscutting concepts: errors and degraded modes, observability, security, configuration, verification
- architecture decisions and mapping of each element to its technology and ADR
- details moved to design notes: CI, concurrency, memory layout, model lifecycle, ML pipeline, robotics interface

### Contents <!-- omit from toc -->

- [1. Introduction and goals](#1-introduction-and-goals)
  - [1.1 Purpose](#11-purpose)
  - [1.2 Quality goals](#12-quality-goals)
- [2. Requirements](#2-requirements)
- [3. System context](#3-system-context)
- [4. Container view](#4-container-view)
- [5. Component view — device firmware](#5-component-view--device-firmware)
  - [5.1 Layers](#51-layers)
  - [5.2 Components](#52-components)
  - [5.3 Port contracts](#53-port-contracts)
- [6. Runtime view](#6-runtime-view)
  - [6.1 Operating states](#61-operating-states)
  - [6.2 Nominal detection](#62-nominal-detection)
  - [6.3 Concurrency principle](#63-concurrency-principle)
- [7. Deployment view](#7-deployment-view)
- [8. Data view](#8-data-view)
- [9. Crosscutting concepts](#9-crosscutting-concepts)
  - [9.1 Errors and degraded modes](#91-errors-and-degraded-modes)
  - [9.2 Observability](#92-observability)
  - [9.3 Security](#93-security)
  - [9.4 Configuration](#94-configuration)
  - [9.5 Verification](#95-verification)
- [10. Architecture decisions](#10-architecture-decisions)
  - [10.1 Decisions](#101-decisions)
  - [10.2 Technology mapping](#102-technology-mapping)

---

## 1. Introduction and goals

### 1.1 Purpose

EdgeForesight is a secure edge-AI vibration sensor for predictive maintenance. A microcontroller with an NPU acquires vibrations, detects anomalies on-device and delivers its results to an upper application layer dedicated to robotics. This document describes how the system is structured to satisfy its requirements.

### 1.2 Quality goals

**Essential goals** — not negotiable. A design option that breaks one of them is rejected.

| Quality goal | What it means here | Driving requirements |
|---|---|---|
| **Verifiability** | Every behaviour is testable in simulation; every requirement is traced to code and tests | SYS-CON-012, SYS-CON-014, SYS-FUNC-001 |
| **Security** | Only authentic firmware and models run; keys and communications are protected | SYS-SEC-010 … SYS-SEC-021 |
| **Timing determinism** | No sample is lost while inference runs; latencies are bounded and measured | SYS-PERF-001, SYS-PERF-002, SYS-PERF-005 |

**Desirable goals** — pursued by design, but they may be traded off against an essential goal. Every such trade-off is recorded in an ADR.

| Quality goal | What it means here | Driving requirements |
|---|---|---|
| **Portability** | A new board or NPU is an adapter, never a change in the core | SYS-CON-001, SYS-CON-005 |
| **Observability** | The device state, counters and failures are visible without a debugger | SYS-FUNC-005, SYS-OPS-001 … SYS-OPS-006 |

---

## 2. Requirements

The requirements are specified in [system.sdoc](../reqs/system.sdoc). The traceability report and the requirement map are generated by the CI.

---

## 3. System context

```mermaid
flowchart TB
    machine(["Monitored machine<br/><i>vibration source</i>"])
    maint(["Maintainer<br/><i>person</i>"])
    integ(["Robotics integrator<br/><i>person</i>"])

    subgraph sys["EdgeForesight"]
        dev["Sensor device"]
        gw["Gateway"]
        train["Training pipeline"]
    end

    upper["Robotics application layer<br/><i>external system</i>"]
    host["Code hosting and CI<br/><i>external system</i>"]

    machine -- "vibrations" --> dev
    dev -- "detections, health" --> upper
    dev -- "detections, health" --> gw
    gw -- "detections, health" --> upper
    upper -- "results" --> integ
    train -- "signed model artifacts" --> dev
    maint -- "changes, releases,<br/>hardware tests" --> host
    host -- "verified binaries" --> maint
    maint -- "flash, diagnose" --> dev

    classDef default fill:#FFFFFF,stroke:#6B7280,color:#1F2937
    style sys fill:#DCEBFA,stroke:#7AA7D6,color:#1F2937
    classDef ext fill:#F1F1F1,stroke:#A0A0A0,color:#1F2937
    class machine,maint,integ,upper,host ext
```

| Element | Responsibility |
|---|---|
| Sensor device | Acquire, detect, publish; protect its firmware, model and keys |
| Training pipeline | Build datasets, train, quantize, compile per NPU, evaluate, package model artifacts |
| Gateway | Relay device data to the upper application layer |
| Robotics application layer (external) | Consume detections and health |
| Code hosting and CI (external) | Source of truth, CI, publication of reports and verified artifacts |

---

## 4. Container view

```mermaid
flowchart TB
    subgraph device["Sensor device — microcontroller with NPU"]
        direction TB
        boot["Bootloader<br/><i>image verification</i>"]
        subgraph app["Application firmware"]
            ns["Application partition<br/><i>core, adapters, services</i>"]
            sec["Secure partition<br/><i>crypto service, key store</i>"]
            ns -- "crypto API" --> sec
        end
        boot --> app
    end

    agent["Middleware agent<br/><i>on the host or the gateway</i>"]
    consumer["Robotics consumers"]
    gwc["Linux gateway"]

    subgraph pipe["Training pipeline"]
        ds["Dataset store<br/><i>versioned by hash</i>"]
        tr["Train, quantize, compile"]
        ev["Evaluate, package"]
        ds --> tr --> ev
    end

    subgraph ci["CI"]
        build["Build + simulation tests"]
        rep["Reports: traceability,<br/>coverage, SBOM"]
        att["Attested artifacts"]
    end
    runner["Local hardware test runner<br/><i>maintainer's machine</i>"]

    ns -- "network link" --> agent --> consumer
    ns --> gwc
    ev -- "model artifact" --> build
    build --> rep
    build --> att --> runner
    runner -- "flash + test" --> device
    runner -- "status, results" --> ci

    classDef default fill:#FFFFFF,stroke:#6B7280,color:#1F2937
    style device fill:#DCEBFA,stroke:#7AA7D6,color:#1F2937
    style app fill:#DCEBFA,stroke:#7AA7D6,color:#1F2937
    classDef secnode fill:#E2F3DF,stroke:#7DB876,color:#1F2937
    class boot,sec secnode
    classDef gwnode fill:#D9F2EE,stroke:#6DB8AC,color:#1F2937
    class gwc gwnode
    classDef ext fill:#F1F1F1,stroke:#A0A0A0,color:#1F2937
    class agent,consumer ext
    style pipe fill:#FFF3CF,stroke:#D9B44A,color:#1F2937
    style ci fill:#ECE6F7,stroke:#9D88C7,color:#1F2937
    classDef infra fill:#ECE6F7,stroke:#9D88C7,color:#1F2937
    class runner infra
```

| Container | Responsibility |
|---|---|
| Bootloader | Verify and boot the application; swap and revert images |
| Application partition | Acquisition, detection, publication, diagnostics |
| Secure partition | Key storage and cryptographic operations, isolated from the application |
| Middleware agent | Bridge between the device and the robotics middleware |
| Linux gateway | Relay device data to the upper layer; host the real-time firmware on a heterogeneous processor |
| Training pipeline | Produce, evaluate and package model artifacts |
| CI | Build, test, report, attest |
| Local hardware test runner | Verify artifacts, flash, run hardware tests, report |

---

## 5. Component view — device firmware

### 5.1 Layers

```mermaid
flowchart TB
    subgraph L1["Application layer"]
        appm["app<br/><i>orchestration, operating states</i>"]
    end
    subgraph L2["Portable core — no OS dependency"]
        acq["acquisition<br/><i>ring buffer, windowing</i>"]
        feat["features<br/><i>spectral, RMS</i>"]
        det["detectors<br/><i>ML / baseline</i>"]
        res["results<br/><i>detection record</i>"]
        hlth["health<br/><i>counters, state, metrics</i>"]
    end
    subgraph L3["Ports"]
        ps["sensor"]
        pi["inference"]
        pt["transport"]
        pm["model store"]
        pc["clock"]
        pl["log"]
    end
    subgraph L4["Adapters"]
        as["sensor: replay file · hardware accelerometer"]
        ai["inference: CPU engine · NPU engine"]
        at["transport: console · robotics middleware"]
        am["model store: built-in · flash slot"]
        ac["clock: system uptime"]
        al["log: RTOS logging"]
    end
    subgraph L5["RTOS services"]
        z["Kernel, drivers, logging, diagnostics shell,<br/>crash dump, tracing, remote management"]
    end

    appm --> acq & det & res & hlth
    acq --> feat --> det --> res
    acq --> ps
    det --> pi
    res --> pt
    hlth --> pt
    det --> pm
    L2 --> pc & pl
    ps --> as
    pi --> ai
    pt --> at
    pm --> am
    pc --> ac
    pl --> al
    L4 --> z

    classDef default fill:#FFFFFF,stroke:#6B7280,color:#1F2937
    style L1 fill:#FDE7D9,stroke:#E0A27A,color:#1F2937
    style L2 fill:#DCEBFA,stroke:#7AA7D6,color:#1F2937
    style L3 fill:#FFF3CF,stroke:#D9B44A,color:#1F2937
    style L4 fill:#D9F2EE,stroke:#6DB8AC,color:#1F2937
    style L5 fill:#F1F1F1,stroke:#A0A0A0,color:#1F2937
```

**Dependency rule.** Dependencies point downwards only. The core uses no RTOS interface; adapters are the only code that depends on both a port and the platform. The core is built as a separate library without access to the RTOS headers, so a violation fails the build (SYS-CON-001).

**Where each layer lives.**

| Layer | Source | Contents |
|---|---|---|
| Application | `app/` | `main`, the composition root: creates the adapters and wires them into the core; Kconfig, configurations, board overlays |
| Portable core | `src/core/` | Business logic; includes only the ports and approved standard headers |
| Ports | `src/ports/` | Contracts defined by the core, as abstract C++ classes ([ADR-0008](adr/0008-port-dispatch.md)) |
| Adapters | `src/adapters/` | Implementations of the ports, grouped by technology: `zephyr/` (RTOS API, shared by all boards), `replay/`, inference engines, robotics middleware |
| RTOS services | Zephyr | Kernel, drivers, logging, shell; board description in the devicetree |

Adapters use the generic RTOS APIs and contain no board-specific code. What differs between boards is described in `app/boards/`: devicetree overlays (which hardware, on which bus) and board configuration files (which drivers and options). The composition root selects an adapter only for ports with several implementations, such as the sensor (replay or hardware).

**Correspondence with the usual embedded vocabulary.**

| EdgeForesight | Usual equivalent | Difference |
|---|---|---|
| `src/core/` | Application logic, domain | Built without access to the RTOS |
| `src/ports/` | Abstraction layer (HAL, OSAL) | Defined top-down by the needs of the core, not bottom-up by the hardware or the RTOS: dependency inversion |
| `src/adapters/` | HAL and OSAL implementation | Implements a port on one technology; the core never calls it directly |
| `app/boards/` | Board support package (BSP) | Configuration only (devicetree, Kconfig), no code |
| Zephyr | RTOS, drivers and native HAL | Used only by `app/` and the adapters |

### 5.2 Components

| Component | Responsibility | Requirements |
|---|---|---|
| `app` | Start-up sequence, state machine, thread creation, configuration. Design: [application note](notes/application.md) | SYS-FUNC-005, SYS-FUNC-006 |
| `acquisition` | Sample collector (reads the sensor port, checks the sequence, counts losses) feeding a ring buffer, read by the windower (overlapping, timestamped windows); one facade starts and stops the three. Design: [acquisition note](notes/acquisition.md) | SYS-FUNC-001…003, SYS-FUNC-006, SYS-PERF-001 |
| `features` | Feature vector per window, versioned feature set. Design: [detection note](notes/detection.md) | SYS-FUNC-004 |
| `detectors` | Common detector interface, reference detector (deterministic threshold, for integration tests), ML detector over the inference port, baseline spectral detector. Design: [detection note](notes/detection.md) | SYS-FUNC-010…014 |
| `results` | Detection record built from the window, the result and the detector; published through the transport port. Design: [detection note](notes/detection.md) | SYS-FUNC-013 |
| `health` | Counters, module status, state, metrics; feeds diagnostics and the health message | SYS-OPS-002, SYS-FUNC-021 |
| Diagnostics | Commands exposing version, state and counters, development configuration only | SYS-OPS-003 |
| Sensor adapters | Replay from file with fault injection, hardware accelerometer | SYS-FUNC-001, 002, 006 |
| Inference adapters | Load and run the model on the CPU or the NPU, report execution time | SYS-FUNC-011, 014 |
| Transport adapters | Console (one parseable line per record, bounded queues dropping the oldest), robotics middleware, secured link | SYS-FUNC-020…022, SYS-SEC-015, 019 |
| Model store | Locate, verify and activate model artifacts | SYS-ML-009, SYS-FUNC-031, 033, SYS-SEC-012 |

### 5.3 Port contracts

Rules common to all ports:

- every operation that can fail returns a status: OK, invalid argument, timeout, I/O error, not supported, integrity failure; an operation that cannot fail returns its result directly
- no port allocates memory: buffers belong to the caller
- operations do not block unless stated otherwise
- each port is used by a single thread unless stated otherwise

| Port | Role | Operations | Guarantees |
|---|---|---|---|
| Sensor | Deliver acceleration samples | `start(config)` · `read(buffer) → count` · `stop()` | `read` never blocks; `start` fails if the sensor is absent |
| Inference | Run the model | `load(model)` · `run(features) → score, duration, backend` | `load` rejects a model whose target or input shape does not match |
| Transport | Send results to the upper layer | `publish(detection)` · `publish(health)` · `connected() → bool` · `dropped_count() → count` | Never blocks the caller; messages are queued or dropped and counted; may be called from several threads |
| Model store | Provide the active model | `active() → model` · `activate(artifact)` | Only a verified, compatible model becomes active; the previous one is kept on failure |
| Clock | Give the time | `now_us() → duration (µs)` | Monotonic; may be called from any thread |
| Log | Record events | `log(severity, module, message)` · `dropped_count() → count` | Never blocks; dropped messages are counted; may be called from any thread |

Records exchanged: a **sample** (three-axis acceleration, sequence number), a **detection** (window end time, decision, score, detector type, model version) and a **health** record (state, uptime, activity counters, errors per module, model version).

Inference adapters must give the same decision on frozen reference vectors (SYS-ML-006). The behaviour of each port is specified by the software requirements; the port headers and their documentation are the interface specification.

---

## 6. Runtime view

### 6.1 Operating states

```mermaid
stateDiagram-v2
    [*] --> Initializing
    Initializing --> Running : sensor OK, model loaded, NPU OK
    Initializing --> Degraded : sensor OK, NPU unavailable (CPU fallback)
    Initializing --> Fault : sensor absent or no valid model
    Running --> Degraded : NPU error, or link to the upper layer lost
    Degraded --> Running : condition cleared
    Running --> Fault : sensor stops responding
    Degraded --> Fault : sensor stops responding
    Fault --> Initializing : reboot or recovery command
```

The diagnostic interface stays available in every state (SYS-FUNC-006). State changes are logged and published in the health message.

### 6.2 Nominal detection

```mermaid
sequenceDiagram
    autonumber
    participant S as Sensor adapter
    participant A as acquisition
    participant F as features
    participant D as ML detector
    participant I as Inference adapter
    participant R as results
    participant T as Transport

    S->>A: samples
    A->>A: append to ring buffer, check sequence
    A-->>F: window ready
    F->>D: feature vector
    D->>I: run(features)
    I-->>D: score, duration
    D->>R: decision
    R->>T: publish(detection)
    Note over T: link down: queue or drop, count,<br/>state Degraded (SYS-FUNC-022)
```

### 6.3 Concurrency principle

Acquisition runs at the highest priority and never blocks; a ring buffer decouples it from processing, so that no sample is lost while inference runs (SYS-PERF-001). Publication runs at a lower priority and never blocks processing. Threads, priorities and timing budgets: [concurrency note](notes/concurrency.md). Model update flow: [model lifecycle note](notes/model-lifecycle.md).

---

## 7. Deployment view

| Node | Runs | Role |
|---|---|---|
| Host simulation target | Device firmware with replay sensor and CPU inference | All automated tests in CI |
| Microcontroller with NPU | Bootloader, device firmware with hardware sensor and NPU inference | Main device |
| Heterogeneous multi-core processor | Device firmware on the real-time core, Linux gateway on the application cores | Device and gateway on one chip |
| Host computer | Middleware agent, robotics tools, local hardware test runner | Development and tests |

On a microcontroller, the flash holds the bootloader, two application slots (active and update), two model slots (active and staged) and a storage area for settings and crash dumps. Memory is the main constraint, hence static allocation and a model executed directly from flash, within a budget of 80 % of RAM and flash (SYS-PERF-004). Sizes: [memory layout note](notes/memory-layout.md). Bench setup: [getting started](../getting-started.md).

---

## 8. Data view

| Data | Summary | Details |
|---|---|---|
| Model artifact | Header with metadata (version, target, input shape, feature-set version, size, hash), model compiled for one target, signature over both. Stored in its own slot and updated independently of the firmware, or built into the firmware | [Model lifecycle](notes/model-lifecycle.md) |
| Datasets | Separate, versioned sets for training, release testing, cross-target consistency and drift, each documented by a data sheet | [ML pipeline](notes/ml-pipeline.md) |
| Detection | Detection record, one per window, sent to the upper layer | [Robotics interface](notes/robotics-interface.md) |
| Health | Health record, sent periodically [TBD-08] to the upper layer | [Robotics interface](notes/robotics-interface.md) |

---

## 9. Crosscutting concepts

### 9.1 Errors and degraded modes

- Ports return explicit statuses; no failure is silent, and every error increments a per-module counter.
- Recoverable errors move the device to Degraded; loss of a required function moves it to Fault (section 6.1).
- Fatal errors trigger a crash dump and a reboot (SYS-OPS-005); a watchdog covers hangs (SYS-OPS-006).

### 9.2 Observability

| Signal | Mechanism |
|---|---|
| Logs with severity and module | RTOS logging through the log port |
| Counters, state, versions | `health` component, diagnostic command |
| Latency and energy per inference | Inference adapter timing, external power measurement |
| Health message | Transport port, to the upper layer |
| Execution trace | RTOS tracing |
| Crash dump, remote management | RTOS crash dump and remote management services |

### 9.3 Security

```mermaid
flowchart TB
    subgraph untrusted["Untrusted"]
        net["Network"]
        upd["Update packages"]
        dbg["Debug port"]
    end
    subgraph device["Device"]
        subgraph nsw["Application partition"]
            core2["Core + adapters"]
        end
        subgraph sw["Secure partition"]
            keys["Key store (hardware-protected)"]
            crypto["Crypto service"]
        end
        boot2["Bootloader"]
    end
    subgraph offdev["Off-device"]
        sign["Signing keys<br/>(never on the device or in the CI)"]
    end

    net -- "authenticated + encrypted" --> core2
    upd -- "signature + version check" --> boot2
    upd -- "signature + version + compatibility" --> crypto
    dbg -. "disabled in production configuration" .- core2
    core2 -- "crypto API only" --> crypto --> keys
    sign -. "signs releases and models" .-> upd

    classDef default fill:#FFFFFF,stroke:#6B7280,color:#1F2937
    style untrusted fill:#FBE3E1,stroke:#D98880,color:#1F2937
    style device fill:#DCEBFA,stroke:#7AA7D6,color:#1F2937
    style nsw fill:#DCEBFA,stroke:#7AA7D6,color:#1F2937
    style sw fill:#E2F3DF,stroke:#7DB876,color:#1F2937
    classDef secnode fill:#E2F3DF,stroke:#7DB876,color:#1F2937
    class boot2,keys,crypto secnode
    style offdev fill:#F1F1F1,stroke:#A0A0A0,color:#1F2937
```

| Concern | Measure | Requirements |
|---|---|---|
| Boot integrity | The bootloader verifies the application signature; anti-rollback | SYS-SEC-010, 011 |
| Model integrity | Separate signature, version and compatibility check before activation | SYS-SEC-012, SYS-FUNC-033 |
| Key protection | Keys only in the secure partition, hardware-protected storage | SYS-SEC-013, TBC-02 |
| Communications | Integrity, authenticity, anti-replay, confidentiality | SYS-SEC-015, 019 |
| Supply chain | SBOM per release, vulnerability scan, attested CI artifacts | SYS-SEC-017, SYS-CON-013 |
| Key management | Generation, off-device storage, rotation and revocation documented | SYS-SEC-021 |
| Known gap | Bootloader not anchored in a hardware root of trust | SYS-SEC-018 |

Threat model: `docs/security/threat-model.md` (SYS-SEC-001).

### 9.4 Configuration

- Build-time configuration only; no runtime configuration file.
- Two configurations per target: development (diagnostics, logs, debug) and production (hardened) (SYS-CON-006).
- Board specifics live in the devicetree overlays and board configuration files of `app/boards/`; adapters use the generic RTOS APIs, and neither the core nor the adapters contain board-specific code.

### 9.5 Verification

Every requirement verified by test has at least one test that references it.

| Kind | What | Where |
|---|---|---|
| Unit | One core module, with fake ports | Host simulation |
| Integration | Replay → features → detector → results, injected faults | Host simulation |
| Board tests | Device application driven from the host: start-up, real time, target consistency, secure update, recovery | Board |

Model metrics and cross-target consistency are checked by the evaluation gates of the ML pipeline.

Every CI step calls a repository script that runs identically on a developer machine (SYS-CON-011). Pipeline and hardware test flow: [CI note](notes/ci.md). Test layout and naming: [Testing note](notes/testing.md).

---

## 10. Architecture decisions

### 10.1 Decisions

| ADR | Decision |
|---|---|
| [0001](adr/0001-rtos.md) | Zephyr is the RTOS of the device; its host simulation target runs the same firmware for development and CI |
| [0002](adr/0002-ports-and-adapters.md) | Portable core behind ports; platform code, including each inference engine, in adapters |
| [0003](adr/0003-hardware-test-security.md) | Hardware tests follow a pull model on attested CI artifacts |
| [0004](adr/0004-model-artifacts.md) | One signed model artifact per target, stored in its own flash slots, executed from flash, updated independently |
| [0005](adr/0005-robotics-integration.md) | Results reach ROS 2 through micro-ROS |
| [0006](adr/0006-hardware-platforms-and-sensors.md) | FRDM-MCXN947, FRDM-IMX93, FXLS8974CF and IIS3DWB |
| [0007](adr/0007-core-language.md) | Application firmware in C++20, embedded subset; upstream RTOS code in C |
| [0008](adr/0008-port-dispatch.md) | Ports are abstract interfaces with virtual functions, called once per batch; each implementation passes the contract tests of its port |

Decisions still to come (secure communications, isolation and key storage, gateway operating system) are listed in the [ADR index](adr/README.md).

### 10.2 Technology mapping

| Element | Technology | ADR |
|---|---|---|
| Real-time operating system | Zephyr RTOS | 0001 |
| Firmware language | C++20, embedded subset (no exceptions, RTTI or dynamic allocation) | 0007 |
| Port binding | Abstract interfaces (virtual functions), wired by the composition root | 0008 |
| Host simulation target | Zephyr `native_sim` | 0001 |
| Build, dependency and test tooling | west, Twister, ztest, pinned container image | 0001 |
| Microcontroller with NPU | NXP FRDM-MCXN947 (Cortex-M33, eIQ Neutron NPU) | 0006 |
| Heterogeneous multi-core processor | NXP FRDM-IMX93 (Cortex-A55, Cortex-M33, Ethos-U65 NPU) | 0006 |
| Hardware accelerometer | FXLS8974CF (MikroE Accel 4), IIS3DWB (MikroE Accel 14) | 0006 |
| CPU and NPU inference engines | TensorFlow Lite Micro, eIQ Neutron, Vela (Ethos-U) | 0002 |
| Robotics middleware, agent, consumers | ROS 2, micro-ROS client and agent (XRCE-DDS over UDP) | 0005 |
| Bootloader, remote management | MCUboot, MCUmgr | 0004 |
| Model executed from flash | Execute-in-place model data | 0004 |
| CI, artifact attestation | GitHub Actions, build provenance attestations | 0003 |
| Secure partition, crypto service, key store | Candidate: TrustZone, TF-M, PSA Crypto API | To come |
| Secured link | To be decided | To come |
| Linux gateway | Candidate: Yocto-based embedded Linux | To come |
