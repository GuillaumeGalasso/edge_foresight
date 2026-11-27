# ADR-0002: Ports and adapters

| | |
|---|---|
| **Status** | Accepted |
| **Date** | 2026-11-25 |

## Context

The same application logic must run on a host simulation, on a microcontroller with an NPU and on the real-time core of a heterogeneous processor, and use different inference engines (CPU, NPUs) with consistent results (SYS-CON-001, SYS-CON-005, SYS-FUNC-011, SYS-FUNC-014, SYS-ML-006).

## Options considered

| Option | Strengths | Weaknesses |
|---|---|---|
| Ports and adapters (hexagonal) | Core independent of the platform, testable in isolation, a new target or NPU is only new adapters | More interfaces to define and maintain |
| Application written directly on the RTOS and vendor APIs | Less code, idiomatic | Logic tied to the platform; harder to test in isolation |
| Single generic inference runtime everywhere | One code path | Cannot use each NPU through its native toolchain |

## Decision

The application logic lives in a portable core (language: see ADR-0007), which talks only to ports: sensor, inference, transport, model store, clock and log. Adapters implement the ports for each platform. The inference port has one adapter per engine (CPU engine, NXP eIQ Neutron, Arm Ethos-U), and the model only uses operators supported by every engine. The core is built as a separate library without access to the RTOS headers, so a forbidden dependency fails the build.

## Consequences

- Adding a target or an NPU does not change the core; the core tests run unchanged everywhere.
- The core is unit-tested on the host with fake ports; inference adapters must agree on frozen reference vectors.
- An operator unsupported by an NPU falls back to the CPU and shows up in the measurements.
- No dynamic allocation and explicit statuses in every port keep the core deterministic.
