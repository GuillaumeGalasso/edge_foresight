# Design note — CI and hardware test flow

| | |
|---|---|
| **Status** | Accepted (simulation pipeline, attested artifacts, hardware tests); commit status of the hardware tests planned |
| **Requirements** | SYS-CON-010 to SYS-CON-014, SYS-CON-018, SYS-CON-019, SYS-SEC-002, SYS-SEC-017 |
| **Decisions** | ADR-0003 (hardware test security) |
| **Architecture** | [Verification](../architecture.md#95-verification) |

## Pipeline

```mermaid
flowchart TB
    pr["Pull request to main<br/>or commit on main"] --> t["Isolation and simulation tests<br/>check-core-isolation.sh, test.sh"]
    pr --> b["Builds of every board and configuration<br/>build-all.sh, package-board.sh"]
    t --> a["Attest the board artifacts<br/>main only"]
    t --> pg["Publish the traceability report<br/>GitHub Pages, main only"]
    b --> a
    a --> hw["Hardware tests<br/>maintainer's machine, pull model"]
    hw --> st["Commit status"]
    n["Every night on main"] --> all["All simulation tests,<br/>slow scenarios included"]
```

| Workflow | When | Jobs |
|---|---|---|
| `.github/workflows/ci.yml` | Pull request to `main`, commit on `main`, manual | **Isolation and simulation tests**: core isolation, then unit and integration tests with the sanitizers, without the `slow` scenarios. **Builds of every board and configuration**: the build matrix, the firmware of each integration scenario for the board, the check that production has no diagnostic interface, then the board artifacts and their manifest. **Attest the board artifacts**: on `main` only, once both jobs passed. **Publish the traceability report**: on `main` only, once the tests passed, the report built by the test job goes to GitHub Pages. |
| `.github/workflows/nightly.yml` | Every night at 02:17 UTC, manual | **All simulation tests**: every scenario, the `slow` ones included (endurance), with the sanitizers. |

Each job runs on a GitHub-hosted runner, in the same toolchain image as on the maintainer's machine, built by `scripts/setup.sh` from `.devcontainer/Dockerfile`. Each step calls a repository script (SYS-CON-011); the only steps that do not are the preparation of the runner (free disk space, let the container user write the workspace) and the actions that upload, download and attest.

| Script | Role | CI |
|---|---|---|
| `scripts/setup.sh` | Toolchain image, west workspace, SDK check | every job |
| `scripts/check-core-isolation.sh` | Isolation of the portable core (SW-PORT-003) | tests |
| `scripts/test.sh` | Unit and integration tests on `native_sim`, sanitizers, JUnit report; fails if Twister guessed the status of a test | tests, nightly |
| `scripts/build-all.sh` | Build matrix: `native_sim` dev, board dev, board prod | builds |
| `scripts/check-prod-config.sh` | No diagnostic interface in the production build: no shell in its configuration, no diagnostic command in its link map (SW-DIAG-004) | builds |
| `scripts/build-board-tests.sh` | Firmware of each integration scenario for the board (`build/board-tests/<scenario>/zephyr.elf`) | builds |
| `scripts/package-board.sh` | Board binaries, scenario firmware and test scripts into `build/dist`, with `SHA256SUMS` | builds |
| `scripts/twister_summary.py` | Markdown summary of a Twister run | job summary |
| `scripts/trace.sh` | Traceability report (StrictDoc, `strictdoc_config.py`): requirements linked to the code and the tests by their `@relation` markers; fails when StrictDoc skips a marker. With `scripts/trace_report.py`: requirement coverage and test results, as badge files (SYS-CON-014) | tests, Pages |

Results:

- **Job summary**: one line per test scenario, the failed test cases; the requirement coverage, with the implemented requirements that no test names.
- **GitHub Pages** (`main` only): the [traceability report](https://guillaumegalasso.github.io/edge_foresight/requirements/) and the badge files of the README (`badges/tests.json`, `badges/requirements.json`, shields.io endpoint format). A requirement counts as tested when a test or a check script (`scripts/check-*`) carries its marker.
- **Artifacts**: `test-reports` (JUnit, JSON, Twister log; 14 days), `failed-test-logs` on failure (7 days), `board-artifacts` (30 days).
- **Merge**: a ruleset on `main` requires both CI jobs to pass (SYS-CON-012).

### Quick and slow

A pull request runs the quick scenarios (`--exclude-tag slow`): the feedback comes in minutes. The night runs everything. A scenario goes into `slow` when it lasts minutes of simulated time; on the board, where time is real, it lasts its full duration.

### Who can run it

- Only this repository runs the jobs: each job checks `github.repository`, so a fork that keeps the workflows never runs them, and a pull request from a fork runs nothing.
- The token is read-only in every job (`permissions: {}` at the top, `contents: read` per job). Only the attest job may sign (`id-token`, `attestations`), and only the pages job may publish (`pages`, `id-token`, environment `github-pages`, which accepts only `main`), each only for a commit on `main`.
- No secret is used. `pull_request_target` is never used: it would run with the rights of this repository on code from a fork.
- Third-party actions are pinned by commit SHA, the version in a comment. A tag can be moved; a SHA cannot.
- `actions/checkout` does not keep the token in the workspace (`persist-credentials: false`): the scripts that run afterwards cannot push.

## Board artifacts

`scripts/package-board.sh` gathers, after the build matrix:

```text
build/dist/
├── frdm_mcxn947_mcxn947_cpu0-dev/   zephyr.elf, zephyr.bin
├── frdm_mcxn947_mcxn947_cpu0-prod/  zephyr.elf, zephyr.bin
├── tests.tar.gz                     the test scripts (tests/integration)
└── SHA256SUMS
```

The binaries are built with `SOURCE_DATE_EPOCH` set to the last commit; the test archive is reproducible (fixed order, owner, modes, date and gzip header). On `main`, the attest job checks the files against `SHA256SUMS`, then creates a build provenance attestation (SLSA, Sigstore) for each of them with `actions/attest`.

What an attestation proves: these bytes were built by this workflow, in this repository, from this commit. What it does not prove: that the code is harmless or correct. Hence the review before any hardware test (SYS-CON-018).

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

Steps 1 to 5 are in place: steps 1 and 2 in `ci.yml`, steps 3 to 5 in `scripts/hw-test.sh`, started by the maintainer on the machine the board is connected to. Step 6 (commit status) is planned.

```bash
scripts/hw-test.sh                 # artifacts of the last successful run of main
scripts/hw-test.sh --run <run id>  # artifacts of this run
scripts/hw-test.sh --local         # local builds, to iterate (not attested)
```

1. Downloads the `board-artifacts` of the run, checks them against `SHA256SUMS`, then checks the attestation of every file with `gh attestation verify --signer-workflow .../ci.yml --source-ref refs/heads/main`: an artifact attested by another workflow or from another branch than `main` is rejected. The test scripts come from the verified `tests.tar.gz`, not from the checkout.
2. Starts `scripts/board_bridge.py` (host, standard library): it relays the serial console of the board to a socket on `127.0.0.1` only, and resets the board (`LinkServer reset`) when a test connects.
3. For each scenario of `testcase.yaml`: flashes its firmware, then runs its pytest functions in the development container, with the `dut` of `tests/integration/firmware/pytest/board_dut.py` instead of the one of Twister. Each test resets the board, so the firmware starts from the beginning, as on native_sim; after it, the stack peaks of the threads are read (`kernel thread stacks`).
4. `scripts/hw_report.py`: test results, highest stack peak of each thread over every test (fails above 75 % of the size, `--stack-limit`), cut lines in the console (fails on any). Results in `build/hw/results/`.

The slow scenarios (endurance, ten minutes of real time) run only with `--slow`.

Rules:

- The CI never executes code on the maintainer's machine; hardware tests are started only by the maintainer.
- Hardware tests run only on `main` or on a pull request the maintainer has reviewed: an attestation proves where an artifact was built, not that it is harmless.
- Binaries **and** test scripts come from the CI artifact and are verified before use.
- Results are reported with a fine-grained token limited to this repository, with the commit status permission only, and an expiry date.
- No self-hosted runner reachable from forks or pull requests.
- Workflows declare minimal `permissions`, never use `pull_request_target`, and pin third-party actions by commit SHA.

## Next

- Commit status of the hardware tests (step 6), with the fine-grained token above.
- Code coverage, SBOM.
- Cache of the west workspace and of the toolchain image, if the setup time calls for it.
