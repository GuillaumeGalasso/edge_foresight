# Design note — Application and operating states

| | |
|---|---|
| **Status** | Draft — implemented: start-up, processing step on two threads, sensor silence, link events, recovery, composition root; the inference events come with the inference port |
| **Requirements** | SW-APP-001 … SW-APP-006, SW-ACQ-006; SYS-FUNC-005, SYS-FUNC-006 |
| **Architecture** | [Operating states](../architecture.md#61-operating-states), [acquisition note](acquisition.md), [detection note](detection.md) |

The application is the top of the core: it owns the acquisition, the detector, the results and the state machine, and drives them. It is passive: the acquisition thread calls `acquire()` and the processing thread calls `process()` ([concurrency note](concurrency.md)); the unit tests call both in turn on one thread.

```mermaid
flowchart TB
    main["Composition root<br/>adapters + Application"] -- "start(), acquire(), process(), recover()" --> app["Application"]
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

The step is split in two sides, so that the acquisition never waits for the processing (SW-APP-007):

- `acquire()`, acquisition thread: applies a stop requested by the processing, else collects the samples. The only caller of the sensor.
- `process()`, processing thread, in Running or Degraded only: the points 2 to 4 below. The only caller of the state machine, the windows, the detector and the results; it never calls the sensor.
- The unit tests call `acquire()` then `process()` on one thread, and `acquire()` once more in Fault to apply a requested stop: the behaviour of the former single `step()`.

The points of one step:

1. collect the samples;
2. for each complete window: features, reference detector, detection record published through the results;
3. if the acquisition reports the sensor silent: enter Fault, then stop the acquisition (with the threads, through the stop request applied by `acquire()`);
4. otherwise follow the transport: Running to Degraded when it is no longer connected, Degraded to Running when it is again.

Detection goes on in Degraded: only the link to the upper layer is missing, and the transport queues or drops the records.

- A read failure does not end the step: it is counted by the acquisition, and the silence and link checks still run.
- A window whose features or detection fail is neither published nor counted; the next window is processed.
- Only the filled part of the window buffer goes to the features: the buffer is sized for the longest window (`kMaxWindowLength`), the window for its configured length.
- `process()` returns nothing: the silence and the link are events of the system, handled here by a change of state, not errors of the call.

## 4. Sensor silence

- Detected by the acquisition (SW-ACQ-006), which owns the clock and sees every sample: silent when no sample arrived during `silence_periods` sample periods, counted from the start and from the last sample. One warning and one count per episode, one info when samples come back.
- The collector counts the samples received (wraps around, never saturates); the acquisition compares that count between two `collect()` calls, and returns its own counters (`AcquisitionCounters`: the counters of the collector, unchanged, plus the silences). The silence takes precedence over a read error in `fault()`: a sensor that keeps failing is silent after the time-out.
- The application maps the silence to the Fault state (SW-APP-004), and stops the acquisition. Recovery restarts it.

## 5. Composition root

`app/src/main.cpp` builds the adapters (Zephyr clock and log, console transport, replay sensor on a recording), the application and the health component, attaches them to the diagnostic commands (development configuration), starts the application, then creates the four threads, whatever the result of the start-up: acquisition (`acquire()` on a 10 ms timer), processing (`process()` on a semaphore), communication (`flush()` every 50 ms), health ([concurrency note](concurrency.md)). After a failed start-up, the acquisition and the processing do nothing until a recovery: the acquisition thread is the one that runs it. `main` then returns: its thread ends, the objects are static and outlive it.

- **Storage**: the objects are in static storage, never on the stack of `main`. The application holds the ring buffer (4096 samples) and the window buffer (2048 samples), about 72 KB with 12-byte samples, far above the stack of the main thread.
- **Period of the acquisition thread**: 10 ms. One `collect()` reads at most 8 × 32 = 256 samples; a period longer than about 250 ms at 1 kHz makes the acquisition fall behind the sensor.
- It is the only place that knows the concrete types (Zephyr adapters, replay, core): the rest of the code knows only the ports, so the replay is replaced by the accelerometer, or the console by the robotics transport, in this file only.

## 6. Health and diagnostic commands

The application does not know the health component. It gives its status, `status()`: its counters and its state (`CoreStatus`), each read whole from its atomic. The composition root owns the health component (`HealthMonitor`), and the health thread calls `monitor.publish(app.status())`: the health component adds the uptime and the losses of the log and transport ports, builds the health record, and publishes it. Health is an observation of the application from outside, not a part of its processing: the diagnostic commands read `status()` the same way.

| Field of the record | Source |
|---|---|
| Samples acquired | Collector, saturating count of the samples received |
| Samples lost | Sequence gaps + overflow drops |
| Windows processed, detections published | Application, results |
| Log messages dropped, publications dropped | Log port, transport port |
| Errors: sensor | Read errors + silences |
| Errors: acquisition | Gap events + overflow episodes (one per event, whatever its size) |
| Errors: detector | Windows whose features or detection failed |
| Errors: transport, log | 0: the ports report no error of their own, only their losses above |
| State, model version, uptime | State machine, detector, clock |

Every counter saturates (`core/saturating.hpp`); the sums too. The sample count used for activity detection (`samples_received`) is the only one that wraps; the record shows its saturating twin.

### Diagnostic commands

The Zephyr shell, in the development configuration only (`CONFIG_SHELL`, cleared by `prod.conf`; checked by `scripts/check-prod-config.sh`). The commands (`src/adapters/zephyr/diag_shell.*`) are a driving adapter: they call the core, the core does not know them. Each prints one line, machine readable like the records:

| Command | Prints | Source |
|---|---|---|
| `ef status` | `status version=… state=… cause="…" uptime_us=…` | Version of the boot line, `state()`, `last_event()`, uptime of the health record |
| `ef counters` | The health record at this instant | `HealthMonitor::record(app.status())`, the same line as the periodic one |
| `ef recover` | `recover state=… cause="…"`, `recover refused state=…` outside Fault, or `recover timeout` | `request_recovery()`, then the wait below |

**Recovery between threads.** The shell thread never calls `recover()`: the sensor belongs to the acquisition thread, and the state to the processing thread. The command raises a request (`request_recovery()`); the acquisition thread takes it at its next `acquire()`, after a pending stop, and runs `recover()`. In Fault the processing no longer changes the state, so the state still has one writer at a time. The command waits until the count of handled requests changes (`recovery_requests_handled()`), at most 1 s, then prints the state the recovery wrote. The count is written with release and read with acquire: once the command sees the change, it sees that state ([concurrency note](concurrency.md)).

**Attachment.** The shell thread starts with the kernel, before `main`: until `diag_shell_attach()`, every command prints `not ready`. The three objects of the commands (application, health component, version) are plain pointers published by one atomic flag, raised last.

## 7. Who owns what, who calls what

```mermaid
flowchart TB
    main["main.cpp — composition root"]
    subgraph core["Core"]
        app["Application"]
        sm["StateMachine"]
        acq["Acquisition (facade)"]
        col["SampleCollector"]
        ring["Ring buffer"]
        win["Windower"]
        feat["compute_features()"]
        det["ReferenceDetector"]
        res["Results"]
        hm["HealthMonitor"]
    end
    subgraph ports["Ports"]
        ps["Sensor"]
        pc["Clock"]
        pl["Log"]
        pt["Transport"]
    end

    main -- "builds, start; threads: acquire / process / status" --> app
    main -- "builds; health thread: publish(app.status())" --> hm
    shell["Diagnostic commands (shell)"] -- "status, request_recovery" --> app
    shell -- "record(app.status())" --> hm
    main -- "attaches app and health" --> shell
    app -- "owns, handle()" --> sm
    app -- "owns, collect / next_window / fault" --> acq
    app -- "calls on each window" --> feat
    app -- "owns, detect()" --> det
    app -- "owns, publish()" --> res
    app -- "connected()" --> pt
    hm -- "publish(), dropped_count()" --> pt
    hm -- "dropped_count()" --> pl
    hm -- "now_us()" --> pc
    acq -- owns --> col
    acq -- owns --> ring
    acq -- owns --> win
    col -- "read()" --> ps
    col -- push --> ring
    win -- "copy, discard" --> ring
    acq -- "now_us()" --> pc
    res -- "publish()" --> pt
    sm -- "via the app ModuleLog" --> pl

    classDef default fill:#FFFFFF,stroke:#6B7280,color:#1F2937
```

- **Owns**: a member by value, built in the constructor of its owner, in declaration order. The ports are references, given by the composition root and shared: the transport is held by `Results` (publication) and by `Application` (link state), the clock by the acquisition and the replay sensor.
- **Logs**: one `ModuleLog` per module over the same log port. The acquisition builds its own (`acq`); the state machine is part of the application and logs under the module of its owner (`app`).
- **Counters**: each module keeps its own (collector, acquisition, results, state machine, application); the health record of a later ticket gathers them without copying them.

## 8. Known limitations and open points

- `samples_received` wraps after about 50 days at 1 kHz; activity detection compares two values with `!=` and stays correct across the wrap, but a health counter built on it must not show it as is (robustness, see the [roadmap](../../../ROADMAP.md)).
- The name `Application` is too generic for a class of the core: it gathers the processing chain and the supervision of the modes. The threads split its step into `acquire()` and `process()`; splitting the class itself, for example into a pipeline and a supervisor, is left for after the first checkpoint.
- The recording replayed by the application is chosen in `main.cpp`; a build option selects it when the integration tests need both.
- On native_sim, the last lines printed before `--stop_at` can be lost when the output goes through the container; the integration tests need an output flushed at each line.
