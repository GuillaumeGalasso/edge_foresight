# Design note — Concurrency and timing

| | |
|---|---|
| **Status** | Draft — budgets set from the first measurements |
| **Requirements** | SYS-PERF-001, SYS-PERF-002, SYS-PERF-005, SYS-FUNC-022, SYS-OPS-004 |
| **Architecture** | [Concurrency principle](../architecture.md#63-concurrency-principle) |

## Threads

| Thread | Priority | Role | Timing budget |
|---|---|---|---|
| Acquisition | Highest, preemptive | Drain the sensor FIFO into the ring buffer | Never blocks; one FIFO drain shorter than the FIFO fill time |
| Processing | Medium | Features, detection, result for each window | One window per window step (512 samples, 0.5 s at 1 kHz) |
| Communication | Low | Publish results and health, reconnect | Best effort; never blocks processing |
| Diagnostics | Lowest | Shell commands, development configuration only | — |

## Ring buffer

```mermaid
flowchart TB
    subgraph acq["Acquisition thread - highest priority"]
        direction LR
        fifo["Sensor FIFO"] --> rb["Ring buffer<br/>2 windows + worst-case inference"]
    end
    subgraph proc["Processing thread - medium priority"]
        direction LR
        win["Window"] --> det["Features + detection"] --> rec["Detection record"]
    end
    subgraph com["Communication thread - low priority"]
        direction LR
        q["Publication queue"] --> tx["Transport"]
    end
    acq -- "window ready" --> proc
    proc -- "enqueue, never waits" --> com

    classDef default fill:#FFFFFF,stroke:#6B7280,color:#1F2937
    style acq fill:#FDE7D9,stroke:#E0A27A,color:#1F2937
    style proc fill:#DCEBFA,stroke:#7AA7D6,color:#1F2937
    style com fill:#D9F2EE,stroke:#6DB8AC,color:#1F2937
```

- Size: at least two windows plus the samples produced during the worst-case inference time.
- Single producer (acquisition), single consumer (processing): no lock on the data path. Design of the ring buffer and of the state shared between the threads: [acquisition note](acquisition.md).
- Overflow increments a counter visible in diagnostics; it must stay at zero in nominal operation (SYS-PERF-001).

## Publication queue

- Bounded; when the upper layer is unreachable, the oldest records are dropped and counted (SYS-FUNC-022).
- The processing thread only enqueues; it never waits for the transport.

## Measurements

- Timestamps around acquisition, features, inference and publication, exposed by the tracing service (SYS-OPS-004).
- Budgets in this note are updated from measurements on the board and become regression limits in CI where possible.
