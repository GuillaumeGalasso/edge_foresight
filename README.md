# EdgeForesight

**A secure edge-AI sensor for predictive maintenance — from the NPU to the robotics layer — built with industrial rigor, in the open.**

[![CI](https://github.com/GuillaumeGalasso/edge_foresight/actions/workflows/ci.yml/badge.svg)](https://github.com/GuillaumeGalasso/edge_foresight/actions/workflows/ci.yml)
[![Tests](https://img.shields.io/endpoint?url=https://GuillaumeGalasso.github.io/edge_foresight/badges/tests.json)](https://github.com/GuillaumeGalasso/edge_foresight/actions/workflows/ci.yml)
[![Coverage](https://img.shields.io/endpoint?url=https://GuillaumeGalasso.github.io/edge_foresight/badges/coverage.json)](https://GuillaumeGalasso.github.io/edge_foresight/coverage/)
[![Requirements verified](https://img.shields.io/endpoint?url=https://GuillaumeGalasso.github.io/edge_foresight/badges/requirements.json)](https://GuillaumeGalasso.github.io/edge_foresight/requirements/)
[![Hardware tests](https://img.shields.io/endpoint?url=https://GuillaumeGalasso.github.io/edge_foresight/badges/hw-tests.json)](docs/design/notes/ci.md#hardware-test-flow-pull-model)
[![License](https://img.shields.io/badge/license-Apache--2.0-green)](LICENSE)

<!-- TODO: 10-second demo GIF: a tap on the sensor → anomaly detected on the NPU → message received by the robotics layer -->
![Demo](docs/assets/demo.gif)

---

## Why this project

Running a neural network on a microcontroller is now easy. Shipping it as a **product** is not:

- the model must be reproducible, traceable, measured, versioned and securely updatable;
- the firmware must meet security requirements;
- the device must integrate with a higher-level application stack — here, a robotics system.

This project builds that whole chain on real hardware and documents every decision along the way. The method comes from safety-critical embedded systems — requirements, traceability, verification — applied iteratively to open-source edge AI.

## What it does

- **Edge AI on an NPU** — vibration anomaly detection with an int8 model on the NXP eIQ Neutron NPU, compared with a classic FFT baseline and with CPU inference.
- **MLOps for embedded** — reproducible, traceable models: versioned datasets, evaluation gates in CI, signed model artifacts.
- **Robotics integration** — detections and device health published as ROS 2 topics through micro-ROS.
- **Security by design** — secure boot, signed firmware and model updates, hardware-protected keys, encrypted communications, SBOM. Designed toward IEC 62443-4-2 SL 3 for key protection, boot integrity and communication security.
- **Portable core** — application logic behind small interfaces; the same tests run in simulation and on hardware.
- **Observability** — structured logs, counters, tracing, crash dumps, remote management.

## Architecture

```mermaid
flowchart LR
    S[Accelerometer] --> C[Portable core]
    C --> N[NPU inference]
    C --> R[Transport] --> A[Robotics layer]
    C --> D[Diagnostics]
    B[Secure boot + signed updates] -.-> C
```

Full description: **[Architecture](docs/design/architecture.md)** · Decisions: **[ADRs](docs/design/adr/)** · Details: **[Design notes](docs/design/notes/)**

Start here: **[layers of the firmware](docs/design/architecture.md#51-layers)** (core, ports, adapters) · **[path of a sample to a detection](docs/design/architecture.md#62-nominal-detection)** · **[who owns what](docs/design/notes/application.md#6-who-owns-what-who-calls-what)**

## Hardware

| Role | Board | Status |
|---|---|---|
| Main target | NXP FRDM-MCXN947 (Cortex-M33, eIQ Neutron NPU) | 🚧 In progress |
| Sensors | MikroE Accel 4 Click (bring-up), then Accel 14 Click (ST IIS3DWB, vibration analysis) | 🚧 In progress |
| Simulation | Zephyr `native_sim` | 🚧 In progress |
| Linux gateway and heterogeneous multi-core | NXP FRDM-IMX93 (Cortex-A55 + Cortex-M33, Ethos-U65 NPU) | 📅 Planned |

## Project status

Status and planning: **[Roadmap](ROADMAP.md)** · Changes: **[Releases](https://github.com/GuillaumeGalasso/edge_foresight/releases)**

## Results

<!-- Numbers are the point: keep them reproducible and link the method. -->
| Metric | CPU | NPU |
|---|---|---|
| Inference latency | coming soon | coming soon |
| Energy per inference | coming soon | coming soon |
| RAM / flash | coming soon | coming soon |
| Recall (anomalies) | coming soon | coming soon |

## Quick start

See **[Getting started](docs/getting-started.md)**: bench setup, development container, build and tests in simulation, flashing the board.

## Engineering practices

| Practice | Where |
|---|---|
| Requirements, traced to code and tests | [docs/reqs/](docs/reqs/) · [traceability report](https://GuillaumeGalasso.github.io/edge_foresight/requirements/) |
| Architecture, decisions and design notes | [docs/design/](docs/design/) |
| Tests | Unit and integration tests in simulation on every commit, board tests on hardware ([testing note](docs/design/notes/testing.md)) |
| Hardware tests on verified CI artifacts | [ADR-0003](docs/design/adr/0003-hardware-test-security.md) |
| Security mapping and threat model | [docs/security/](docs/security/) |
| Contributing and coding rules | [CONTRIBUTING.md](CONTRIBUTING.md) |

## Repository layout

```
edge_foresight/
├── app/                  Device application (Zephyr)
├── boards/               Custom shields
├── src/
│   ├── core/             Portable core (no OS dependency)
│   ├── ports/            Port interfaces
│   └── adapters/         Implementations of the ports (Zephyr, replay, inference, robotics)
├── tests/                Fakes, contract suites, unit, integration and board tests
├── models/               Training, evaluation, model artifacts
├── docs/
│   ├── reqs/             Requirements (StrictDoc)
│   ├── design/           Architecture, ADRs, design notes
│   └── security/         Threat model, IEC 62443-4-2 mapping
├── scripts/              Build and test scripts (used by CI and locally)
├── .devcontainer/        Development container
└── west.yml              Pinned Zephyr version and modules
```

## Upstream contributions

Work from this project contributed back to open-source projects:

- coming soon (e.g. micro-ROS support for recent Zephyr versions, Zephyr shield for the MikroE Accel 14 Click)

## Blog

Progress notes and articles: coming soon.

## License

Apache-2.0 — see [LICENSE](LICENSE) and [NOTICE](NOTICE).

## Author

Guillaume Galasso — Embedded Software Lead.