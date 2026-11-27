# ADR-0004: Model artifacts, storage and update

| | |
|---|---|
| **Status** | Accepted |
| **Date** | 2026-11-25 |

## Context

Each NPU has its own toolchain; the model evolves faster than the firmware and must be updated securely without a firmware update; RAM is the scarcest resource of the device. The reference NPU sample uses about 55 % of the RAM, mostly because the model (≈ 95 KB) is copied to RAM (SYS-ML-009, SYS-FUNC-031, SYS-FUNC-033, SYS-SEC-012, SYS-PERF-004).

## Options considered

| Option | Strengths | Weaknesses |
|---|---|---|
| Model built into the firmware, copied to RAM | Simple, fastest access | Every model change needs a firmware update; RAM consumed by the model |
| One artifact per target, in its own signed flash slots, executed from flash | Independent updates, rollback, RAM saved | Compatibility checks and slot management; flash access latency to measure |
| Model in a file system | Flexible | More code and RAM, weaker integrity guarantees |

## Decision

The training pipeline produces one signed model artifact per target. Artifacts are stored in two dedicated flash slots (active and staged), executed in place from flash, transferred with MCUmgr, and activated only after signature, version, target and compatibility checks. A built-in variant remains available for targets without model slots. Execution from flash is confirmed by latency measurements on the CPU and the NPU when the first model is integrated; if it is refuted, a new ADR supersedes this one.

## Consequences

- The previous model stays active if any check fails.
- The firmware and the model have independent versions; their compatibility is carried by the feature-set version.
- RAM is kept for security and observability features.
