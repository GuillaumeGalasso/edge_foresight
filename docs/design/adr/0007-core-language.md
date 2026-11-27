# ADR-0007: Programming language of the device firmware

| | |
|---|---|
| **Status** | Accepted |
| **Date** | 2026-11-26 |

## Context

The portable core and the adapters must be deterministic, free of dynamic allocation and testable in simulation and on hardware (SYS-CON-001, SYS-CON-002). The RTOS and its drivers are written in C, and the CPU inference engine is written in C++. The language choice shapes the port interfaces, the coding rules and the static analysis, and is costly to change once the core exists.

## Options considered

| Option | Advantages | Drawbacks |
|---|---|---|
| C11 everywhere | Same language as the RTOS and the vendor SDKs; simple toolchain | Weak typing of units and states; generic code through macros; manual resource handling |
| C++20, embedded subset, for the application firmware; C for RTOS contributions | Strong types, compile-time checks, interfaces and resource handling without runtime cost; same language as the inference engine | Larger language to master; standard library support depends on the toolchain |
| Rust | Memory safety by construction | RTOS and NPU support immature; mixed-language build |

## Decision

The application firmware (portable core, ports and adapters) is written in **C++20**, restricted to an embedded subset:

- no exceptions, no RTTI, no dynamic allocation, no recursion;
- errors returned as values (`ef::Status`), never thrown;
- allowed: `constexpr`, templates, `enum class`, `std::array`, `std::span`, `std::optional`, RAII, `static_assert`;
- ports are abstract interfaces; adapters implement them and call the RTOS C API.

Code contributed upstream to the RTOS (drivers, shields, board support) stays in C, following the RTOS rules. Coding rules take MISRA C++:2023 as a reference, without formal compliance.

## Consequences

- Units, states and statuses are distinct types; many contract errors are caught at compile time.
- Tests stay on the RTOS test framework, which builds C++ test suites; one test runner and one result format for traceability.
- Static analysis uses C++ checks (C++ Core Guidelines, modernize, MISRA-inspired subset).
- C++20 support of the RTOS toolchain is checked when the build starts; if `std::span` is missing, a minimal in-house equivalent is used and the language stays C++20.
- The learning cost lengthens the first implementation work; actual hours are logged to measure it.
