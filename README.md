# EdgeForesight

**A secure edge-AI sensor for predictive maintenance — from NPU to ROS 2 — built with industrial rigor, in the open.**

[![CI](https://github.com/<OWNER>/<REPO>/actions/workflows/ci.yml/badge.svg)](https://github.com/<OWNER>/<REPO>/actions/workflows/ci.yml)
[![Tests](https://img.shields.io/endpoint?url=https://<OWNER>.github.io/<REPO>/badges/tests.json)](https://github.com/<OWNER>/<REPO>/actions/workflows/ci.yml)
[![Coverage](https://img.shields.io/endpoint?url=https://<OWNER>.github.io/<REPO>/badges/coverage.json)](https://<OWNER>.github.io/<REPO>/coverage/)
[![Requirements verified](https://img.shields.io/endpoint?url=https://<OWNER>.github.io/<REPO>/badges/requirements.json)](https://<OWNER>.github.io/<REPO>/requirements/)
[![Hardware tests](https://img.shields.io/endpoint?url=https://<OWNER>.github.io/<REPO>/badges/hw-tests.json)](docs/design/adr/0005-hardware-test-security.md)
[![License](https://img.shields.io/badge/license-Apache--2.0-green)](LICENSE)

---

## Why this project

Running a neural network on a microcontroller is now easier. Shipping it as a **product** is not: 
- the model must be reproducible, traceable, updatable, measured and versioned
- the firmware must meet security requirements
- the device must communicate with a upper stack / application layer a the use case implementation.

This project builds that whole chain on real hardware, and documents every decision along the way.

## What it does

- **Edge AI on an NPU** — vibration anomaly detection, int8 model on the NXP eIQ Neutron NPU, compared with a classic FFT baseline and with CPU inference.
- **MLOps for embedded** — reproducible & traceable models, versioned dataset, model evaluation gates in CI, signed model artifacts.
- **Robotics** — detections and device health published as ROS 2 topics through micro-ROS.
- **Security by design** — secure boot (MCUboot), signed firmware *and* model updates, TrustZone, SBOM. 
- **Portable core** — core logic behind small interfaces. Runs on hardware and in simulation with the same tests.
- **Observability** — structured logs, counters, tracing, coredumps, remote management.

## Architecture

```mermaid
flowchart LR
    S[Accelerometer] --> C[Portable core]
    C --> N[NPU inference]
    C --> R[micro-ROS] --> A[ROS 2]
    C --> D[Diagnostics]
    B[Secure boot + signed updates] -.-> C
```

Full description: **[Architecture](docs/design/architecture.md)** · Decisions: **[ADRs](docs/design/adr/)**

## Hardware

| Role | Board | Status |
|---|---|---|
| Main target | NXP FRDM-MCXN947 (Cortex-M33, eIQ Neutron NPU) | 🚧 In progress |
| Sensor | MikroE Accel 4 Click, then Accel 14 Click (ST IIS3DWB) | 🚧 In progress |
| Simulation | Zephyr `native_sim` | 🚧 In progress |
| Linux gateway | NXP FRDM-IMX93 (Cortex-A55 + M33, Ethos-U65 NPU) | 📅 Planned (v1.5) |
| Second vendor | ST STM32N6570-DK (Neural-ART NPU) | 📅 Planned (v2) |

## Project status

| Milestone | Content | Status |
|---|---|---|
| M1 — Walking skeleton | Requirements, architecture, CI, stubs on simulator and board | 🚧 |
| M2 — AI on the NPU | Real int8 model on the NPU, measurements | 📅 |
| M3 — Robotics | Detections in ROS 2 via micro-ROS | 📅 |
| M4 — v1: Security | Secure boot, signed model updates, SBOM | 📅 |
| M5 — v1.5: Linux gateway | Yocto, ROS 2 on i.MX 93 | 📅 |
| M6 — v2: Multi-core & multi-vendor | i.MX 93 AMP, ST port, HIL bench | 📅 |

Details: **[Roadmap](ROADMAP.md)** · Changes: **[Releases](https://github.com/<OWNER>/<REPO>/releases)**

## Results

<!-- Filled from M2 onwards. Numbers are the point: keep them reproducible and link the method. -->
| Metric | CPU | NPU |
|---|---|---|
| Inference latency | TODO | TODO |
| Energy per inference | TODO | TODO |
| RAM / flash | TODO | TODO |
| Recall (anomalies) | TODO | TODO |

How these are measured: TODO link

## Quick start

### Simulation (no hardware needed)

```bash
# TODO: Docker image + west workspace setup
./scripts/sim.sh
```

### On the board

```bash
# TODO
./scripts/build-board.sh frdm_mcxn947/mcxn947/cpu0
```

Full guide: TODO `docs/getting-started.md`

## Engineering practices

| Practice | Where |
|---|---|
| Requirements, traced to code and tests | [reqs/](reqs/) · [traceability report](https://<OWNER>.github.io/<REPO>/requirements/) |
| Architecture and design decisions | [docs/design/](docs/design/) |
| Test levels: unit, integration, system | TODO |
| Hardware tests on verified CI artifacts | [ADR-0005](docs/design/adr/0005-hardware-test-security.md) |
| Security mapping and threat model | TODO `docs/security/` |

## Repository layout

```
docs/reqs/            Requirements (StrictDoc)
docs/design/     Architecture, ADRs, design notes
src/core/        Portable C core (no OS dependency)
src/targets/     Board and simulator adapters
models/          Training, evaluation, model artifacts
tests/           Unit, contract, integration, system tests
scripts/         Build and test scripts (used by CI and locally)
```

## Upstream contributions

Work from this project that was contributed back:

- TODO (e.g. micro-ROS support for Zephyr 4.2+, Zephyr shield for MikroE Accel 14 Click)

## Blog

Progress notes and articles: TODO link

## License

Apache-2.0 — see [LICENSE](LICENSE).

## Author

<FIRST_NAME> — embedded software lead. TODO: GitHub profile / blog link.