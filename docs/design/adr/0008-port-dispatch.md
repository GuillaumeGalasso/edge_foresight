# ADR-0008: Binding mechanism of the ports

| | |
|---|---|
| **Status** | Accepted |
| **Date** | 2026-11-29 |
| **Refines** | [ADR-0002](0002-ports-and-adapters.md), [ADR-0007](0007-core-language.md) |

## Context

ADR-0007 states that ports are abstract interfaces, without comparing this choice with the other ways of binding the core to its adapters. The binding mechanism decides when an implementation is selected (compile time, link time or run time), whether the tested object code of the core is the object code that runs on the target, and how many binaries are built and tested. It is costly to change once the fakes and the adapters exist.

The roadmap needs, in the same binary:

- **two implementations of one port**: the CPU and NPU inference engines run on the same window to compare latency and check target consistency (M2, SYS-ML-006); the replay and hardware sensors in the development build, selected at start-up, for board tests on reference recordings and on real capture (M2);
- **an implementation that groups others** (composite): console and robotics middleware transports together in the development build, so board tests keep reading the serial console (M3);
- **an implementation that wraps another** (decorator): latency and energy measurement around any inference engine, without measurement code in the engines or in the core (M2).

Changing board changes the devicetree and Kconfig, so one binary per board and per configuration is imposed by the RTOS in any case. Accelerometers are fitted one at a time (ADR-0006).

## Options considered

| Option | Binding | Advantages | Drawbacks |
|---|---|---|---|
| A. Abstract interfaces (virtual functions) | Run time | Core compiled once and tested as built; several implementations, composites and decorators in one binary; one contract, checked by `override` in every implementation | One indirect call per port call, not inlined; substitutability of each implementation must be shown (DO-332 local type consistency) |
| B. Concepts and templates | Compile time | No dispatch, calls can be inlined; contract checked at compile time, including `noexcept` | Templates spread from the core up to `main`; core only in headers, no prebuilt core library; one instantiation per implementation, so the tested core object code differs from the target one |
| C. Link seam (one definition per port, selected by the build) | Link time | Direct calls; core compiled once; tested core object code identical to the target; no dynamic dispatch to justify | One implementation per port and per binary; no selection at start-up; composites and decorators need a hand-written dispatcher; one binary per combination of implementations; opaque handles for adapter state |
| D. Tables of function pointers (RTOS driver style) | Run time | Same mechanism as the RTOS driver model | A hand-written vtable, without the checks of option A |

## Decision

Ports are **abstract interfaces with virtual functions** (option A): it is the only option that meets the needs above in one binary per board and configuration.

Rules that follow:

- Port operations work on batches (a buffer of samples, one window, one record). A virtual call happens once per batch, never per sample and never in an interrupt handler.
- Implementations are created statically by the composition root (`main`, or the test) and outlive the core, which holds references. They are never destroyed through the interface (protected non-virtual destructor) and never copied.
- Each implementation of a port passes the same **contract test suite**, written once against the port interface and run on every implementation, fakes included. It is the evidence of substitutability.
- Compile-time polymorphism (option B) remains allowed inside the core, for hot computations that do not cross a port, such as feature extraction.

## Limits

- **Dispatch cost**: one indirect call per batch, not inlined. It is assumed negligible against the processing of a window; this is measured on the board with the latency measurements of M2.
- **Substitutability is shown by tests, not proved**: contract tests cover the specified behaviour of each port, not every possible use.
- **Certification**: dynamic dispatch requires the DO-332 analyses (local type consistency, dispatch coverage). This project is not certified; the contract tests are the part of that evidence it produces.
- **No selection of implementations outside the composition root**: the core never creates or chooses an implementation.

## Consequences

- One binary per board and per configuration; the composition root chooses and wires the implementations.
- Composites and decorators are added without changing the core or the existing adapters.
- A port signature is changed once in its header; `override` makes the compiler flag every implementation not yet updated.
- Verification of the decision:
  - substitutability: one contract test suite per port, run on every implementation, as described in the [testing note](../notes/testing.md#contract-tests); the sensor suite starts with the fake sensor and is run again on the replay sensor;
  - dispatch cost: measured on the board with the latency measurements of M2, against the processing time of one window.

## When to revisit

- The measured dispatch cost becomes significant in a latency budget: use option B for that path.
- The firmware is to be certified at the highest assurance levels: option C removes the dynamic dispatch analysis, at the cost of one binary per combination of implementations.
