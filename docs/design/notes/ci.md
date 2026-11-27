# Design note — CI and hardware test flow

| | |
|---|---|
| **Status** | Draft |
| **Requirements** | SYS-CON-010 to SYS-CON-014, SYS-CON-018, SYS-CON-019, SYS-SEC-002, SYS-SEC-017 |
| **Decisions** | ADR-0003 (hardware test security) |
| **Architecture** | [Verification](../architecture.md#95-verification) |

## Pipeline

```mermaid
flowchart TB
    pr["Pull request"] --> b["Build all targets<br/>build-board.sh"]
    b --> t["Simulation tests<br/>sim.sh"]
    b --> sb["SBOM"]
    b --> a["Attest artifacts"]
    t --> c["Coverage"]
    t --> tr["Traceability<br/>trace.sh"]
    c --> pages["GitHub Pages<br/>reports and badges"]
    tr --> pages
    sb --> pages
    a --> hw["Local hardware tests<br/>maintainer"]
    hw --> st["Commit status"]
```

| Script | Role |
|---|---|
| `scripts/setup.sh` | West workspace, module update, NXP blobs |
| `scripts/sim.sh` | Build and test on `native_sim`, JUnit report |
| `scripts/build-board.sh` | Build for a board, size report against the memory budget |
| `scripts/trace.sh` | StrictDoc export and requirement coverage badge |
| `scripts/hw-test.sh` | Hardware test flow on the maintainer's machine (below) |

Every workflow step only calls one of these scripts. Generated reports are published to GitHub Pages, never committed.

## Hardware test flow (pull model)

```mermaid
sequenceDiagram
    autonumber
    participant GH as CI
    participant L as Maintainer machine
    participant B as Board
    GH->>GH: build binaries and test scripts
    GH->>GH: SHA-256 manifest and provenance attestation
    L->>GH: download artifacts
    L->>L: verify attestation
    L->>B: flash and run hardware tests
    B-->>L: results
    L->>GH: commit status, badge, release asset
```

Commands used at each step:

1. CI build: `twister --build-only`, then a SHA-256 manifest and `actions/attest-build-provenance`.
2. Download: `gh run download`.
3. Verification: `gh attestation verify` on the binaries and the test scripts.
4. Hardware tests: `twister --test-only --device-testing`.
5. Report: commit status through the GitHub API, badge JSON, release asset.

Rules:

- The CI never executes code on the maintainer's machine; hardware tests are started only by the maintainer.
- Hardware tests run only on `main` or on a pull request the maintainer has reviewed: an attestation proves where an artifact was built, not that it is harmless.
- Binaries **and** test scripts come from the CI artifact and are verified before use.
- Results are reported with a fine-grained token limited to this repository, with the commit status permission only, and an expiry date.
- No self-hosted runner reachable from forks or pull requests.
- Workflows declare minimal `permissions`, never use `pull_request_target`, and pin third-party actions by commit SHA.
