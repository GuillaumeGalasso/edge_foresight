# Design note — Concurrency and timing

| | |
|---|---|
| **Status** | Draft — five threads in the first implementation (acquisition, processing, communication, health, shell); budgets set from the first measurements |
| **Requirements** | SW-APP-007; SYS-PERF-001, SYS-PERF-002, SYS-PERF-005, SYS-FUNC-022, SYS-OPS-004 |
| **Architecture** | [Concurrency principle](../architecture.md#63-concurrency-principle) |

## Threads

| Thread | Priority | Role | Timing budget |
|---|---|---|---|
| Acquisition | Highest, preemptive | Drain the sensor FIFO into the ring buffer | Never blocks; one FIFO drain shorter than the FIFO fill time |
| Processing | Medium | Features, detection, result for each window | One window per window step (512 samples, 0.5 s at 1 kHz) |
| Communication | Low | Publish results and health, reconnect | Best effort; never blocks processing |
| Diagnostics | Lowest | Shell commands, development configuration only | — |

### First implementation

| Thread | Zephyr priority | Wake-up | Calls | Stack |
|---|---|---|---|---|
| Acquisition | 2 | Periodic timer, 10 ms | `Application::acquire()`, then gives the "samples" semaphore | 1792 bytes |
| Processing | 5 | "Samples" semaphore (binary) | `Application::process()` | 1280 bytes |
| Communication | 8 | Periodic, 50 ms | `ConsoleTransport::flush()` | 1280 bytes |
| Health | 9 | Periodic, `CONFIG_EF_HEALTH_PERIOD_S` (10 s by default) | `HealthMonitor::publish(Application::status())` | 512 bytes |
| Shell (Zephyr) | 10 | A command on the console | Diagnostic commands: `status()`, `request_recovery()`, `HealthMonitor::record()` | 2048 bytes (Zephyr default) |
| Logging (Zephyr) | 14 | A deferred log message | Formats the logs and writes them to the console UART | 768 bytes (Zephyr default) |

- Preemptive priorities: a smaller number is a higher priority. The acquisition preempts the processing, never the reverse.
- **Period of the acquisition**: one `collect()` reads at most 256 samples (8 reads of 32); 10 ms at 1 kHz is 10 samples, far from the limit and from the silence time-out (100 ms).
- **Wake-up of the processing**: the acquisition gives a binary semaphore after each `acquire()`; the processing takes it and runs `process()`. A binary semaphore does not count: a late processing finds all the samples in the ring buffer and handles every complete window in one call, nothing is lost or processed twice. The processing also runs when no sample arrived, so that it sees the silence and the link.
- **Communication**: the console transport is already safe between threads (its queues are locked for the removal only), and `flush()` formats outside the lock.
- **Stacks**: measured on the board, sized by a rule (peak at most 70 % of the size); method, peaks and limits in the [memory layout note](memory-layout.md#thread-stacks-measured). The first sizing came from the largest locals (sensor batch of 32 samples, console line of 400 bytes, log message of 64 bytes); native simulation does not measure stacks. The large buffers (ring buffer, window buffer, about 72 KB) live in the application, in static storage, never on a thread stack.
- **One console, one arbiter** ([ADR-0009](../adr/0009-console-output-arbiter.md)): the records (`printk`) and the log lines go through the queue of the deferred log; the shell prints that queue in development, the UART backend in production. No line is cut by another. The communication thread never waits: `printk` copies the line into the queue and returns; only the output waits for the log thread (lowest priority).
- **Health**: a thread of its own, below the communication, so that a long period or a slow record never delays the console; it only reads, and publishes one record through the transport, which is safe between threads.
- `start()` runs in `main` before the threads start; the four threads are created whatever its result (after a failure, the acquisition and the processing do nothing until a recovery); `main` then returns.
- **Shell**: the Zephyr shell thread, lowest priority (`CONFIG_SHELL_THREAD_PRIORITY`), development configuration only. It starts with the kernel, before `main`: the commands answer `not ready` until the composition root attaches the application to them.

## Shared state between the acquisition and the processing

Each side touches only its own objects; they meet at three points, all atomic, no lock:

| Shared | Written by | Read by | Mechanism |
|---|---|---|---|
| Ring buffer of samples | Acquisition (push) | Processing (peek, discard) | Single producer, single consumer; free-running atomic indices, acquire/release ordering |
| State of the sensor (`fault()`: silent, read error) | Acquisition (`collect()`) | Processing (`process()`) | Atomic flags; no data depends on them |
| Stop request | Processing (silence → Fault) | Acquisition (`acquire()`) | Atomic flag, release then acquire: the processing hands the acquisition over, the acquisition stops the sensor |

**Stop of the acquisition after a silence.** The sensor port is used by one thread: only the acquisition thread starts, reads and stops it once the threads run. The processing thread owns the state machine: it sees the silence, enters Fault, then raises the stop request as its last action on the acquisition. The acquisition thread applies the request at its next `acquire()` (at most one period later) and stops the sensor and the windows. In Fault, the processing no longer touches the acquisition, so the windows are stopped while their consumer is idle.

**Counters and state, read by the health thread.** Every counter of the core and the operating state are written by one thread and read by any: each is atomic, with relaxed ordering (no other data depends on their value), and each counter saturates. A health record reads them one by one: it is not a snapshot taken at one instant, and two counters may disagree by the work of a few microseconds, which a health record tolerates.

| Written by | Counters and state |
|---|---|
| Acquisition thread | collector counters (gaps, overflows, read errors, samples), silences |
| Processing thread | windows processed, detection errors, detections published, operating state, last event, state changes |

**Recovery request, from the shell.** The shell thread raises a request (`request_recovery()`); the acquisition thread takes it at its next `acquire()`, after a pending stop, and runs `recover()`: it starts the sensor, which it owns, and changes the state. In Fault the processing no longer changes the state, so the state keeps one writer at a time. The acquisition thread then counts the request as handled; the shell waits for that count to change (`recovery_requests_handled()`), then reads the state the recovery wrote.

| Point | Written by | Read by | Mechanism |
|---|---|---|---|
| Recovery request | Shell (`request_recovery()`) | Acquisition (`acquire()`) | Atomic flag: store with release, exchange with acquire, after the stop request |
| Handled requests | Acquisition (`acquire()`) | Shell | Atomic count, incremented with release after `recover()`, read with acquire: once the shell sees the change, it sees the state. A signal, not a statistic: it wraps (the shell looks for a change), where the statistics saturate and stay relaxed |
| Objects of the commands | Main thread (`diag_shell_attach()`) | Shell | Plain pointers, published by an atomic flag: pointers first, flag with release; each command reads the flag with acquire. The shell thread starts with the kernel, before `main`: creating it gives no ordering with what `main` writes later |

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
