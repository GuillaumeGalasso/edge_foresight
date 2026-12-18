# Architecture Decision Records

One record per significant decision: hard to reverse, with real alternatives. Each record gives the context, the options considered, the decision and its consequences. A record is immutable once accepted; a later decision supersedes it with a new record. Choices that are cheap to change are recorded in the design notes instead.

## Decisions

| ADR | Decision | Status |
|---|---|---|
| [0001](0001-rtos.md) | Real-time operating system | Accepted |
| [0002](0002-ports-and-adapters.md) | Ports and adapters | Accepted |
| [0003](0003-hardware-test-security.md) | Hardware test security | Accepted |
| [0004](0004-model-artifacts.md) | Model artifacts, storage and update | Accepted |
| [0005](0005-robotics-integration.md) | Robotics integration | Accepted |
| [0006](0006-hardware-platforms-and-sensors.md) | Hardware platforms and sensors | Accepted |
| [0007](0007-core-language.md) | Programming language of the device firmware | Accepted |
| [0008](0008-port-dispatch.md) | Binding mechanism of the ports | Accepted |
| [0009](0009-console-output-arbiter.md) | One arbiter for the console output | Accepted |

## Decisions to come

Each one becomes an ADR when it is taken, with the data that justifies it.

| Decision | Requirements | Taken when |
|---|---|---|
| Secure communications mechanism | SYS-SEC-015, SYS-SEC-019 | RAM and latency are measured with the candidate mechanisms |
| Isolation and key storage on the device | SYS-SEC-013 | TBC-02 is closed (hardware key storage usable without irreversible provisioning) |
| Gateway operating system and image | SYS-FUNC-023, SYS-FUNC-032, SYS-SEC-020 | Work on the gateway starts |
