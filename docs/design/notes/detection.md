# Design note — Features and detection

| | |
|---|---|
| **Status** | Draft — placeholder feature set and reference detector; the feature set of the ML design and the ML and baseline detectors come later (see [roadmap](../../../ROADMAP.md)) |
| **Requirements** | SW-FEAT-001, SW-DET-001, SW-DET-002, SW-RES-001, SW-RES-002, SW-TCON-001; SYS-FUNC-004, SYS-FUNC-010, SYS-FUNC-012, SYS-FUNC-013, SYS-FUNC-020 |
| **Architecture** | [Components](../architecture.md#52-components), [acquisition note](acquisition.md), [ML pipeline note](ml-pipeline.md) |

Each window delivered by the acquisition becomes a feature vector, and a detector turns the vector into a decision and an anomaly score.

```mermaid
flowchart TB
    window["Window of samples + WindowInfo"] --> features["compute_features()<br/>feature vector"]
    features --> detector["Detector (interface)<br/>decision + score"]
    detector --> record["Detection record"]

    classDef default fill:#FFFFFF,stroke:#6B7280,color:#1F2937
```

## 1. Feature vector

- **Placeholder set, version 0**: the vibration RMS on each axis, in mg, three values. It stands in for the feature set of the ML design (spectral bands, statistics), which brings version 1 and up. Every change of a feature changes the version: a model is only valid for the feature set it was trained on (ML pipeline note).
- **Vibration, not acceleration**: the RMS is taken around the mean of the window, so that the static part (gravity, about 1000 mg on one axis, and the sensor offset) does not count. Otherwise a sensor at rest would read about 1000 mg on its vertical axis and any threshold would depend on how the sensor is mounted.
- **Formula**: RMS = √(N·Σx² − (Σx)²) / N, from two sums over the window, in one pass.
- **Exact integer sums**: the sums are taken in `std::int64_t` on the integer samples. With N ≤ 2048 and |x| ≤ 32 768: Σx² ≤ 2⁴¹, N·Σx² ≤ 2⁵², (Σx)² ≤ 2⁵²: no overflow, no rounding before the last step. In 32 bits, Σx² overflows after two full-scale samples.
- **Single precision for the rest**: one conversion to `float`, one square root, one division. The Cortex-M33 has a single-precision FPU: `double` would be emulated in software.
- **Free function, no state**: the same window always gives the same vector. The vector is not written on error.

## 2. Detector interface

- One abstract class, `Detector`, with `detect(features, result)`, `type()` and `model_version()`: a decision (normal or anomaly) and a score. Implemented by the reference detector now, by the baseline and ML detectors later (the ML detector calls the inference port).
- **Score**: normalised by the decision threshold, as in the detection record: below 1 is normal, 1 and above is an anomaly. Not a probability. All detectors share this scale, so the threshold stays inside each detector.
- Same pattern as the ports: not copyable, protected non-virtual destructor. Not `const`: a detector may keep working buffers.

## 3. Reference detector

- **Deterministic threshold**: score = highest vibration RMS of the three axes ÷ threshold. One axis above the threshold is enough: a fault often shows on one axis only.
- **Use**: integration tests of the whole chain before the ML and baseline detectors exist (SW-DET-002), and fallback while no model is loaded. Selected by the configuration of the application.
- **Detector type**: `DetectorType::Reference` in the detection record (`ports/detection.hpp`), so that a record never claims to come from a detector that did not run; the model version is meaningless, as for the baseline.
- **Configuration**: threshold in mg, a finite number above 0; refused otherwise, previous value kept. Not configured until then: `detect()` refuses.

## 4. Results

- **One record per window**: the results component builds the detection record from the window information (end time), the detector result (decision, score) and the detector itself (type, model version), then passes it to the transport port.
- **The detector gives its own type and model version**: a record cannot name a detector other than the one that decided.
- **Counts**: records passed to the transport (saturating), and records dropped, read from the transport port, which is the only one to know.
- Never blocks: the transport port never blocks.

## 5. Console transport

The transport adapter used in simulation and on the board until the robotics middleware: one line per record, easy to parse by a script.

- **Lines**: `detection …` and `health …`, then `key=value` fields separated by spaces. The score is written in thousandths (`score_milli`), an integer: no floating-point formatting, which is costly on the target and differs between C libraries.
- **Queues**: one bounded queue per record type, a fixed array used as a ring (index of the oldest item and number of items, O(1) for both operations); when full, the oldest record is dropped and counted (SW-TRN-001): the push first takes out the oldest item, then adds the new one as usual. Health records come out first, so that a burst of detections never delays them.
- **Threads**: producers in any thread (processing, health); one consumer, the communication thread, which takes the lines and prints them. The queues are protected by locking the interrupts around one copy: a few hundred cycles, never a wait. This adapter cannot use the lock-free ring buffer of the acquisition: there are several producers, and the producer must remove the oldest item.
- **Drop count**: one counter per queue, incremented in the same critical section as the push, both read under the lock and added with saturation; never decreases. Two counters tell which kind of record was lost.
- **Line buffer**: the consumer passes a buffer of at least `kLineBufferSize` characters, the longest line; a smaller one is refused before anything is taken out, so that no record is lost.
