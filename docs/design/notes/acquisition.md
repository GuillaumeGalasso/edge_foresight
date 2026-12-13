# Design note — Acquisition

| | |
|---|---|
| **Status** | Draft — sample collector, ring buffer, windower, facade and sensor silence implemented; segments and window step change designed, planned for a later milestone (see [roadmap](../../../ROADMAP.md)) |
| **Requirements** | SW-ACQ-001 to SW-ACQ-007; SYS-FUNC-001…003, SYS-FUNC-006, SYS-PERF-001 |
| **Architecture** | [Components](../architecture.md#52-components), [concurrency note](concurrency.md) |

The acquisition component turns the continuous stream of samples from the sensor port into fixed-size, overlapping windows for features and detection, and reports the quality of the data on the way: lost samples, overflow, sensor failures.

## 1. Structure

```mermaid
flowchart LR
    sensor["Sensor port"] --> collector["SampleCollector<br/>reads, checks the sequence, counts"]
    collector -- "push" --> ring["RingBuffer&lt;BufferedSample, 4096&gt;"]
    ring -- "peek, discard" --> windower["Windower<br/>windows, losses, timestamps"]
    windower --> window["Window (copy) + WindowInfo"]
    facade["Acquisition (facade)<br/>start() / stop()"] -.owns.-> collector
    facade -.owns.-> ring
    facade -.owns.-> windower

    classDef default fill:#FFFFFF,stroke:#6B7280,color:#1F2937
```

| Class | Role | Knows |
|---|---|---|
| `ef::core::RingBuffer<T, Capacity>` | Generic single-producer single-consumer ring buffer; also used for the publication queue | Nothing of acquisition |
| `ef::core::SampleCollector` | Starts and stops the sensor, reads it, checks the sequence numbers, pushes or drops, counts | Sensor port, ring buffer (pushes only), module log |
| `ef::core::Windower` | Forms the windows, copies them out, computes their losses and end time | Ring buffer only (reads and discards only) |
| `ef::core::Acquisition` | Facade: owns the three, one `start()` and one `stop()`, exposes counters and state | All of the above, clock, log |

- **One-way dependency**: collector → ring buffer → windower. The windower never calls the collector; what it must know about the data travels with the data, in the ring buffer.
- **Passive objects**: no thread, timer or wait inside. The caller sets the pace: the tests today, the acquisition and processing threads later.
- **What depends on the sensor stays in its adapter** (interrupt, FIFO, DMA, bus). Seen from the core, collection is always the same.
- **Facade (Gang of Four pattern)**: one entry point that orders the start and the stop of the parts, so that no impossible combination of states can be reached from outside, while each part stays testable alone.

## 2. Sequences

**Start** — `Acquisition::start(config)`:

1. refused if already running (InvalidArgument);
2. the windower checks the window configuration; on error, nothing has started;
3. the facade reads the time origin from the clock; the windower keeps it, empties the ring buffer from the reader side and forgets the time reference of the previous run;
4. the collector starts the sensor; on error, the windower is stopped again and the status is returned;
5. running; the start is logged (info).

**Stop** — `Acquisition::stop()`: stop the collector (and the sensor) first, so that nothing more comes in, then the windower. Can be called again; a sensor failure while stopping still leaves the acquisition stopped (port contract), and the status is returned.

**Collection** — `collect()`, called periodically by the acquisition thread:

- at most 8 reads of 32 samples per call: bounded execution time in the highest-priority thread;
- stops reading as soon as a read returns fewer samples than asked (sensor drained);
- every sample received goes through the sequence check, then is pushed, or dropped and counted if the ring buffer is full; reading continues while the buffer is full, to count the losses and empty the sensor FIFO.

**Windowing** — `next_window(window, info, ready)`, called by the processing thread: if a complete window is buffered, copy it into the caller's buffer, fill its information, then release the step (the overlap stays for the next window).

## 3. Sequence check and losses

- **Reference**: the first sample after `start()` is the reference; no loss is counted, whatever its number (the port does not specify the first number).
- **Gap**: `received − expected`, computed in `std::uint32_t`, is the number of missing samples. The 32-bit counter wraps after about 50 days at 1 kHz; modulo 2³² arithmetic handles the wrap with no special case (`0xFFFFFFFF` then `0`: no loss; `0xFFFFFFFE` then `3`: four losses). The computation must stay in 32 bits: in 64 bits, the wrap disappears. Neither an absolute value nor a saturating subtraction: both hide or inflate the losses across the wrap.
- **Step back**: a difference above 2³¹ means the number went back (duplicate, stale data, sensor reset without silence), which breaks the port contract. It is not counted as a loss. Later milestone: the sample becomes a new reference, opens a segment, and steps back are counted and logged.
- **Two counters**: sequence gaps (losses upstream: sensor or bus) and overflow drops (losses in the device: buffer too small or processing too slow). The sequence check also runs on dropped samples, so that a sample is never counted twice. Total losses = sum of both.
- **Health counters** come from the collector. A loss inside the overlap shows in two consecutive windows: summing the windows would count it twice.

## 4. Windows

| Parameter | Default | Limits |
|---|---|---|
| Length N | 1024 (about 1 s at 1 kHz) | 1 to 2048, checked at start |
| Step | 512 (overlap of 50 %) | 1 to N; later milestone: up to 8 × N |

- **Why windows**: features such as energy or a spectrum are measured over a duration, and the model has a fixed input; the length is tied to the model and is fixed at start.
- **Why overlap**: an event on the boundary of two windows falls in the middle of the next one, and decisions come twice as often; the cost is twice the processing.
- **Copy**: the window is copied into a buffer of the consumer. A window across the end of the ring buffer storage is copied in two pieces and arrives contiguous. Once copied, it belongs to the consumer: the step is released in the same call, with no separate "done" call.
- **Lost samples**: `(last − first + 1) − N`, in `std::uint32_t`. A window with losses is delivered, with their number; it is degraded when the number is not zero (derived, never stored).
- **End time**: `origin + (last − reference + 1) × 1 000 000 / rate` microseconds, where the origin is the clock at `start()` and the reference the number of the first sample. Regular, independent of when the samples were read; precision of the origin: one collection period. Time base: uptime of the clock port; synchronized time is an open item of the system requirements (TBD-10).

## 5. Ring buffer

- **Capacity** 4096 entries, a power of two (index by mask), at least two windows of the largest length (`static_assert`), as the concurrency note requires.
- **Entry** `BufferedSample`: the fields of `Sample` plus `segment_start`, laid out flat so that the marker fits in the padding (12 bytes, 48 KB for the buffer). Two compile-time guards, with no hard-coded number: a structured binding that only compiles while `Sample` has exactly its four fields (a new field forces the entry to follow), and `sizeof(BufferedSample) == sizeof(Sample)`.
- **Single producer, single consumer, by contract**: only the collector calls `push`; only the windower calls `size`, `peek`, `discard` and `discard_all`. The facade keeps the buffer private and gives it to these two only. Splitting the buffer into a writer handle and a reader handle would enforce the contract at compile time; it was judged not worth its complexity for two users in one component.
- **No lock on the data path**: the write and read indices are `std::atomic<std::uint32_t>` (lock-free on the Cortex-M33, checked by `static_assert`), free-running, masked on access only: every update adds to the index (`+=`), never stores a masked value. The writer stores the entry, then publishes the write index; the reader loads the write index, then reads the entries. The atomics keep the default ordering (sequentially consistent), which gives these guarantees with no explicit memory order; release/acquire would be enough, and is a possible optimization once measured. A mutex would make the highest-priority thread wait, with a risk of priority inversion.
- **Emptying** is done by the reader (read index ← write index): safe even while the writer runs, so no wait and no event are needed.
- **High watermark**: highest fill level since construction, written by the writer only, to size the buffer from field data before any loss.

## 6. State shared between threads

One writer per item; everyone else reads only.

| Item | Writer | Readers | Width | Protection when the threads come |
|---|---|---|---|---|
| Ring buffer entries and write index | Collector (acquisition thread) | Windower | 32 bits | Atomic index, sequentially consistent |
| Ring buffer read index | Windower (processing thread) | Collector | 32 bits | Atomic, sequentially consistent |
| High watermark | Collector | Application, health | 32 bits | Atomic |
| Counters (gaps, overflow, read errors) | Collector | Application, health | 32 bits each | Atomic each; a consistent snapshot of several needs a copy under a short critical section |
| Sensor state and its cause | Collector | Application | 8 bits | Atomic |
| Pending window step (later milestone) | Control (shell, energy policy) | Windower | 32 bits | Atomic |
| Time origin | Facade, at start only | Windower | 64 bits | Written while stopped, read-only while running; any 64-bit value shared while running needs a critical section on a 32-bit core |

## 7. Sensor failures

- **Read failure** (`IoError`): counted, reported at once, logged once per episode; `collect()` returns the status and keeps trying at every call. The sensor state becomes "unavailable, cause read error" and clears when samples come back.
- **Logs**: overflow logged at its start and at its end, read failure at its start and at its recovery: one message per episode, never one per sample. The facade logs the start and the stop of the acquisition.
- **Reaction**: decided by the application, which polls the state at known instants (deterministic timing analysis, no code of the application in the acquisition thread). No callback.

## 8. Later milestone (designed, not implemented)

- **Sensor silence** (SW-ACQ-006): no sample for a configurable number of sample periods (at least 1; choose it above the collection period, or false alarms; 100 in the application), timer started at `start()` and at each sample. Detected by the facade, which owns the clock: the collector counts the samples received (`samples_received`, which wraps around and never saturates: a saturated count would stop changing and hide the activity), the facade compares that count between two `collect()` calls with `!=`. Reported by `fault()` as `Silent`, before a read failure: a sensor that keeps failing is silent after the time-out. One warning and one count per episode, one info when samples come back. The application turns it into the Fault state (application note).
- **Segments**: after a silence, a read failure or a step back, the next sample becomes a new reference, marked `segment_start` in the ring buffer. The windower never forms a window across a segment start: it drops the samples before it and starts again there. The marker travels with the data, so the windower learns of the break without calling the collector. Each segment needs its own time origin, for example through a small ring buffer of origins.
- **Window step change** (SW-ACQ-005): pending value applied when the current window is released; invalid value refused, current one kept. A step larger than N skips samples: a "to skip" count consumed as they arrive, not counted as losses; a segment start inside the skipped zone cancels the skip.
- **Log rate limiting**: first event, then a summary at most once per second.

## 9. Namespaces

Ports and shared types stay in `ef`; the logic of the core is in `ef::core`, with no namespace per module.
