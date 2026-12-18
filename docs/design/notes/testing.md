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
| Integration | The device firmware itself, built once per scenario, checked on its console output | `native_sim`, every change |
| Board tests | Device application on the board, driven from the host: scenarios below | Board, started by the maintainer |

Each unit test suite is a small Zephyr test application (ztest), run by Twister, which produces one JUnit report. Unit tests never sleep: time is advanced by the fake clock.

## Integration tests

`tests/integration/firmware/` builds the device firmware itself: the sources of `app/` (`app/app.cmake`), its Kconfig options, its `prj.conf` and its version, plus `test.conf`. Each scenario of `testcase.yaml` builds it with other replay options (`app/Kconfig`, menu "Replay sensor"); a pytest function (Twister pytest harness) starts it and checks its console output: detection and health records, log lines.

- **Time**: the simulated time runs faster than real time (`CONFIG_NATIVE_SIM_SLOWDOWN_TO_REAL_TIME=n`); a test reads lines until what it waits for. To check that nothing more comes, it waits for a mark in simulated time (the next health record), never for a delay in real time, which on a slow machine would let the firmware run less and prove nothing.
- **Reference records** (`golden/`): the replay is deterministic, so the first detection records of the normal and anomaly recordings are compared line by line; any change of the processing shows, even when the decisions stay the same.
- **Independence**: each test function starts the firmware from the beginning.
- **Health records**: the first one comes at start-up (uptime 0), then one per period (`CONFIG_EF_HEALTH_PERIOD_S`, pinned to 10 s in `test.conf`). A period may last a tick longer (`k_msleep()` waits at least its delay): long tests are anchored on the uptime, never on a count of records.
- **Quick and slow**: the endurance scenario is tagged `slow`. `scripts/test.sh --tag integration` runs every scenario; `scripts/test.sh -- --exclude-tag slow` leaves it out: pull requests run the quick scenarios, the night runs everything (CI note).
- **Console** ([ADR-0009](../adr/0009-console-output-arbiter.md)): the records (`printk`) and the log lines go through the deferred log, and the shell prints them. The tests check that nothing is dropped (no `--- N messages dropped ---` line, `log_messages_dropped` at 0) and that every record is a whole line. On native_sim a line is never cut whatever the configuration: the cut lines are counted on the board by `scripts/board_probe.py`. The unit tests of the adapters keep `printk` straight to the console (`CONFIG_LOG_PRINTK=n`): through their small log buffer, the lines printed by a test would take the ztest markers with them.
- **Shell**: the tests send the diagnostic commands on the standard input of the firmware (`CONFIG_UART_NATIVE_PTY_0_ON_STDINOUT=y`) and read the reply line. The shell redraws its prompt (`ef> `) around each record and log line it prints, so one or more prompts may start a line: every line goes through `clean()`, and every pattern given to `readlines_until()` accepts them. No terminal codes (`app/prj.conf`).

| Scenario | Replay options | Checks |
|---|---|---|
| normal | Normal recording, looping | Start-up; 20 detections, all normal, one per window step with none missing, equal to the reference records; 3 health records, period kept, counters consistent with the sensor rate, no loss, no error; `ef status` (version of the boot line, state, cause, uptime), `ef counters`, `ef recover` refused; 40 commands while records come: every reply and record whole, nothing dropped |
| endurance (`slow`) | Normal recording, looping | Ten minutes of operation: no sample lost, no record dropped, no error, counters those of a 1 kHz sensor, every detection printed in order, whole, no console drop |
| anomaly | Anomaly recording | Every window flagged as anomaly, score about 1.79, equal to the reference records |
| gap | Recording with 10 samples missing | The first window ends 10 sample periods later; the next ones keep the step |
| end_of_recording | Normal recording, stopping at its end | Two detections, silence warning, Fault with its cause, nothing after; the health record shows Fault and one sensor error; `ef recover` replays the recording again: two detections, then Fault again |
| sensor_absent | Sensor that does not start | Fault at start-up with its cause, no detection; the health record reports the fault; `ef status` gives Fault and its cause, `ef recover` fails again |
| sensor_stops_responding | Reads fail after 1500 samples | One detection, read error, silence, Fault |

The link to the upper layer cannot be lost with the console transport (always connected): Running to Degraded is covered by the unit tests only, until the robotics transport. A full ring buffer cannot happen either while the replay keeps its pace: it needs an injected slowdown of the processing, in the development configuration, later.

**On the board**: the same scenarios and the same pytest functions run on the FRDM-MCXN947 with `scripts/hw-test.sh` (flow, artifacts and security: [CI note](ci.md#hardware-test-flow-pull-model)). Differences with native_sim:

- **Time is real**: a scenario lasts its simulated duration; the endurance scenario (`slow`) runs only with `--slow`.
- **Start offset**: the acquisition starts a little after the boot, so the times of the records are later than on native_sim. The tests accept a first window late by `EF_START_OFFSET_MAX_US` at most (20 ms on the board, 0 on native_sim); the steps between windows stay exact, and the golden records are compared without the offset.
- **Each test resets the board** (`LinkServer reset`), so each starts from the boot, as each test starts the firmware on native_sim.
- **Measures only the board gives**: after each test, the stack peak of every thread; the run fails when a peak goes above 75 % of the stack size (sizing rule: 70 %, [memory layout](memory-layout.md#thread-stacks-measured)), and when a record does not start its line (ADR-0009).
- `native_sim.conf` holds the options of the simulation only (simulated time, console on stdin/stdout); the board builds use `test.conf` alone.

## Contract tests

Every implementation of a port, fakes included, must be substitutable for any other ([ADR-0008](../adr/0008-port-dispatch.md)). Each port with more than one implementation has one contract test suite:

- written once, against the port interface only (`Sensor&`, never the concrete type);
- covering the behaviour that every implementation must have, as specified by the port requirements (for the sensor: statuses before `start()` and after `stop()`, `count` never above the buffer size, sequence numbers increasing);
- run on every implementation: each implementation's test application calls the shared suite with its own instance, then adds its own specific tests.

A new implementation of a port is accepted only when it passes the contract suite of that port. An implementation whose samples need time to become available (the replay sensor, paced by the clock port) passes a preparation step to the checks, such as advancing its fake clock.

## Recordings in tests

Recordings are built into the test applications, not read from files: the CMake function `ef_add_recording()` converts a recording (CSV + JSON) into a C++ header at build time, regenerated when the recording changes. The same mechanism builds recordings into the firmware for replay on the board.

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
└── data/            small reference recordings (CSV + JSON), generated by scripts/generate_reference_recordings.py
```

- Test case names describe the expected behaviour: `test_score_above_threshold_reports_anomaly`.
- Each test case carries the UID it verifies: `@relation(SW-DET-001, scope=function)`.
