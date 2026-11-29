# Design note — Testing

| | |
|---|---|
| **Status** | Draft — refined with the first test suites |
| **Requirements** | SYS-CON-012, SYS-CON-014, SYS-CON-019 |
| **Architecture** | [Verification](../architecture.md#95-verification) |

## Rule

Every requirement whose verification method is *Test* has at least one test that references its UID. Requirements verified by inspection, analysis or demonstration need no test. A requirement is *Verified* when all its linked tests pass.

## Three kinds of tests

| Kind | What | Where |
|---|---|---|
| Unit | One core module, with a fake sensor and a fake clock | `native_sim`, every change |
| Integration | Core with the replay sensor and the console transport: normal and anomaly recordings, injected faults | `native_sim`, every change |
| Board tests | Device application on the board, driven from the host: scenarios below | Board, started by the maintainer |

Each test suite is a small Zephyr test application (ztest), run by Twister, which produces one JUnit report. Tests never sleep: time is advanced by the fake clock.

## Contract tests

Every implementation of a port, fakes included, must be substitutable for any other ([ADR-0008](../adr/0008-port-dispatch.md)). Each port with more than one implementation has one contract test suite:

- written once, against the port interface only (`Sensor&`, never the concrete type);
- covering the behaviour that every implementation must have, as specified by the port requirements (for the sensor: statuses before `start()` and after `stop()`, `count` never above the buffer size, sequence numbers increasing);
- run on every implementation: each implementation's test application calls the shared suite with its own instance, then adds its own specific tests.

A new implementation of a port is accepted only when it passes the contract suite of that port.

## Board test scenarios

Requirements that only the board can verify (real timing, NPU, secure boot) are covered by a few automated scenarios. A host script (Twister pytest harness) drives the device application through the serial console and the diagnostic commands; no physical stimulus is needed. Scenarios are added with the features they verify.

| Scenario | Checks | Requirements |
|---|---|---|
| Start-up and health | Application reaches *Running*, publishes results and health | SYS-FUNC-020, SYS-FUNC-021 |
| Real time | Minutes of capture at the target rate: no lost sample, inference and end-to-end latency within budget | SYS-PERF-001, SYS-PERF-002, SYS-PERF-005, SYS-OPS-002 |
| Target consistency | Reference vectors on the NPU give the simulation decisions | SYS-ML-006 |
| Secure update | Signed firmware and model accepted; unsigned and older versions rejected | SYS-SEC-010, SYS-SEC-011, SYS-SEC-012 |
| Recovery | Hang provoked, then restart and post-mortem data checked | SYS-OPS-005, SYS-OPS-006 |

The recovery scenario needs a fault-injection command in the development configuration; it is specified when SYS-OPS-006 is implemented. Detection on real vibration remains a manual demonstration.

## Layout and naming

```
tests/
├── fakes/          fake sensor, fake clock
├── contract/<port>/ shared contract suite of each port
├── unit/<module>/
├── integration/
├── board/<scenario>/
└── data/           small reference recordings
```

- Test case names describe the expected behaviour: `test_score_above_threshold_reports_anomaly`.
- Each test case carries the UID it verifies: `@relation(SW-DET-001, scope=function)`.
