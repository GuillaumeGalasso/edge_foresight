# Design note — Application and operating states

| | |
|---|---|
| **Status** | Draft — start-up, sensor and link events; the inference events come with the inference port |
| **Requirements** | SW-APP-001 … SW-APP-006, SW-ACQ-006; SYS-FUNC-005, SYS-FUNC-006 |
| **Architecture** | [Operating states](../architecture.md#61-operating-states), [acquisition note](acquisition.md), [detection note](detection.md) |

The application is the top of the core: it owns the acquisition, the detector, the results and the state machine, and drives them. It is passive: the caller (the main loop, later the processing thread) calls `step()`.

```mermaid
flowchart TB
    main["Composition root<br/>adapters + Application"] -- "start(), step(), recover()" --> app["Application"]
    app --> sm["StateMachine<br/>state, cause, counter, log"]
    app --> acq["Acquisition"]
    app --> det["Reference detector"]
    app --> res["Results"] --> tx["Transport port"]

    classDef default fill:#FFFFFF,stroke:#6B7280,color:#1F2937
```

## 1. State machine

- A class of its own, `StateMachine`, so that every transition is tested without the rest of the chain.
- It knows the states, the events and the allowed transitions (architecture §6.1), and nothing about the sensor or the detector. An event without a transition from the current state is refused: state, cause, counter and log unchanged.
- **Each change is logged** with the previous state, the new state and the cause (`Running -> Fault: sensor silent`): error into Fault, warning into Degraded, info otherwise; and counted (saturating).
- **Events handled**: start-up result (succeeded, sensor start failed, invalid configuration), sensor silent, link lost and restored, recovery command. The inference events (NPU error, NPU recovered, CPU fallback at start-up) come with the inference port; the transitions are already in the architecture.

| From | Event | To |
|---|---|---|
| Initializing | startup succeeded | Running |
| Initializing | sensor start failed, invalid configuration | Fault |
| Running | link lost | Degraded |
| Degraded | link restored | Running |
| Running, Degraded | sensor silent | Fault |
| Fault | recovery command | Initializing |

## 2. Start-up

- The log, the clock and the transport are ready before the application is built (composition root). The application then starts the sensor (through the acquisition) and configures the detector, in this order (SW-APP-001); the health component comes with its own ticket.
- **Causes**: an acquisition configuration refused (window, silence time-out) or a detector threshold refused is an *invalid configuration*; any other acquisition failure is a *sensor start failure*. Whatever started is stopped again.
- Success enters Running, then Degraded at once if the transport is not connected.
- The configuration is kept: the recovery command reruns the same start-up.

## 3. Processing step

One `step()`, in Running or Degraded only:

1. collect the samples;
2. for each complete window: features, reference detector, detection record published through the results;
3. if the acquisition reports the sensor silent: stop the acquisition, enter Fault;
4. otherwise follow the transport: Running to Degraded when it is no longer connected, Degraded to Running when it is again.

Detection goes on in Degraded: only the link to the upper layer is missing, and the transport queues or drops the records.

## 4. Sensor silence

- Detected by the acquisition (SW-ACQ-006), which owns the clock and sees every sample: silent when no sample arrived during `silence_periods` sample periods, counted from the start and from the last sample. One warning and one count per episode, one info when samples come back.
- The collector counts the samples received; the acquisition compares that count between two `collect()` calls. The silence takes precedence over a read error in `fault()`: a sensor that keeps failing is silent after the time-out.
- The application maps the silence to the Fault state (SW-APP-004), and stops the acquisition. Recovery restarts it.

## 5. Composition root

`app/src/main.cpp` builds the adapters (Zephyr clock and log, console transport, replay sensor on a recording), the application, starts it, then loops: `step()`, `flush()` of the console transport, a short sleep. The threads of the concurrency note replace this loop later; the application does not change.
