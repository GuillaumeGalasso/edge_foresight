# Roadmap

What is delivered, and when. The system itself is described in the [architecture](docs/design/architecture.md) and specified in the [system requirements](docs/reqs/system.sdoc). This roadmap is the only source of delivery dates.

Each milestone is an integration point: everything listed works together, is tested in CI and is tagged as a release. Dates are targets and are reviewed at the end of every milestone.

## Milestones

| Milestone | Version | Target date | Outcome |
|---|---|---|---|
| M1 — Walking skeleton | v0.1 | January 2027 | The full chain runs with stubs, in simulation and on the board, under CI |
| M2 — AI on the NPU | v0.2 | April 2027 | A real int8 model detects anomalies on the NPU, with measurements |
| M3 — Robotics | v0.3 | June 2027 | Detections and health are published in ROS 2 |
| M4 — Security | **v1.0** | September 2027 | Secure boot, signed firmware and model updates, protected keys and communications |
| M5 — Linux gateway | v1.5 | January 2028 | A Linux gateway relays the device data to ROS 2 |
| M6 — Heterogeneous multi-core | v2.0 | 2028 | Device firmware on the real-time core of the i.MX 93, alongside Linux, and a hardware test bench |

## Timeline

```mermaid
gantt
    dateFormat YYYY-MM-DD
    axisFormat %b %Y
    section v0.x
    M1 Walking skeleton     :m1, 2026-11-30, 2027-01-15
    M2 AI on the NPU        :m2, after m1, 2027-04-15
    M3 Robotics             :m3, after m2, 2027-06-15
    section v1.x
    M4 Security - v1.0      :crit, m4, after m3, 2027-09-30
    M5 Linux gateway - v1.5 :m5, after m4, 2028-01-31
    section v2.x
    M6 Heterogeneous multi-core - v2.0 :m6, after m5, 2028-09-30
```

## Content of each milestone

### M1 — Walking skeleton (January 2027)

- **Device:** portable core, ports, operating states, replay sensor, development and production configurations
- **Robotics:** results printed on the console
- **Security:** threat model, no secrets in the repository
- **Observability:** structured logs, counters, diagnostic shell
- **CI and quality:** reproducible builds, simulation tests, traceability, attested hardware tests

### M2 — AI on the NPU (April 2027)

- **Device:** accelerometer adapter, windowing, features, sensor failure handling, counters robust to long uptimes (the 32-bit sample count wraps after about 50 days at 1 kHz)
- **AI and MLOps:** dataset, ML and baseline detectors, inference on NPU and CPU, evaluation gate, model metadata
- **Observability:** latency and energy per inference
- **CI and quality:** model evaluation in CI, code coverage (moved from M1), commit status of the hardware tests

### M3 — Robotics (June 2027)

- **Device:** IIS3DWB vibration sensor support
- **Robotics:** micro-ROS publication of detections and health, behaviour without connection
- **Observability:** execution tracing, health message

### M4 — Security, v1.0 (September 2027)

- **Device:** firmware update
- **AI and MLOps:** model update independent of the firmware, compatibility check, drift report
- **Security:** secure boot, anti-rollback, signed models, hardware-protected keys, authenticated and encrypted communications, SBOM, IEC 62443-4-2 mapping
- **Observability:** crash dump, remote management
- **CI and quality:** static analysis, coverage gate

### M5 — Linux gateway, v1.5 (January 2028)

- **Device:** watchdog recovery
- **Linux gateway:** Yocto image, ROS 2, reception of the device data
- **Observability:** gateway monitoring
- **CI and quality:** fuzzing

### M6 — Heterogeneous multi-core, v2.0 (2028)

- **Device:** firmware on the real-time core of the i.MX 93
- **Linux gateway:** inter-core communication with the real-time core, A/B updates, secure boot and file system integrity
- **AI and MLOps:** same model on two NPUs (eIQ Neutron, Ethos-U)
- **Robotics:** micro-ROS over the inter-core link
- **Observability:** monitoring of the real-time core from Linux
- **CI and quality:** static proof of critical modules, hardware test bench

## Status

| Milestone | Status |
|---|---|
| M1 | ✅ Delivered: [v0.1.0](https://github.com/GuillaumeGalasso/edge_foresight/releases/tag/v0.1.0), December 2026 (code coverage moved to M2) |
| M2 – M6 | 📅 Planned |
