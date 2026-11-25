# ADR-0003: Hardware test security

| | |
|---|---|
| **Status** | Accepted |
| **Date** | 2026-11-25 |

## Context

Hardware tests need the board connected to the maintainer's machine. A CI runner on that machine would let code from forks or pull requests execute on it (SYS-CON-013, SYS-CON-018).

## Options considered

| Option | Strengths | Weaknesses |
|---|---|---|
| Self-hosted runner, triggered by CI | Fully automated | Code from pull requests can run on the maintainer's machine; large attack surface |
| Self-hosted runner, manual trigger only | Controlled trigger | The runner still executes workflow code on the machine |
| Pull model | The CI never reaches the machine; the maintainer verifies what runs | Manual start |

## Decision

Hardware tests follow a pull model. The CI builds the binaries and the test scripts, and publishes them with a SHA-256 manifest and a build provenance attestation. The maintainer downloads them, verifies the attestation, flashes and runs the tests locally, then reports the results to the commit status with a fine-grained, repository-scoped, expiring token.

## Consequences

- Nothing from the CI executes on the maintainer's machine without verification.
- Hardware tests are started manually; full automation is deferred to a dedicated test bench.
- Results are still visible on each commit and in the README badge.
