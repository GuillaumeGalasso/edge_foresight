# CLAUDE.md — working on EdgeForesight

This file is read at the start of every session. It is the project memory: context, rules and commands. Keep it up to date when a rule changes.

## 1. Project in one paragraph

EdgeForesight is an open-source, secure edge-AI vibration sensor for **predictive maintenance**. A microcontroller with an NPU acquires vibrations, detects anomalies on-device (ML model + classical baseline), and publishes results to **ROS 2** through **micro-ROS**. The project is built like an industrial product: requirements traced to code and tests, architecture decisions recorded, reproducible builds, CI, security by design (secure boot, signed firmware and model updates, protected keys and communications). It is developed by a single maintainer, part-time, with AI agents executing well-specified tickets under review.

## 2. Current focus

- **Current milestone and status:** see the Status section of [ROADMAP.md](ROADMAP.md).
- **Done:** project framing — system and software requirements, architecture, ADRs, design notes, threat model, roadmap, backlog in GitHub issues; development environment (west workspace, container, build scripts).
- **Next:** the open issues of the current GitHub milestone, in order: simulation first (`native_sim`), then the board.

## 3. Where things are — single sources of truth

| Topic | Source of truth | Notes |
|---|---|---|
| What the system must do | [docs/reqs/system.sdoc](docs/reqs/system.sdoc) | StrictDoc. No dates in requirements |
| How the system works | [docs/design/architecture.md](docs/design/architecture.md) | Target architecture. **No milestones, no dates** |
| Detailed design of a component or topic | [docs/design/notes/](docs/design/notes/) | Living notes: CI, concurrency, memory layout, model lifecycle, ML pipeline, robotics interface, testing |
| Bench setup and first steps | [docs/getting-started.md](docs/getting-started.md) | |
| Why a decision was taken | [docs/design/adr/](docs/design/adr/) | Index in `adr/README.md` |
| When things are delivered | [ROADMAP.md](ROADMAP.md) | **Only** document with milestones and dates; GitHub milestones mirror it |
| How to contribute, coding rules | [CONTRIBUTING.md](CONTRIBUTING.md) | |
| Project presentation | [README.md](README.md) | |

If two documents disagree, fix the one that is not the source of truth for that topic. Never duplicate content across them: link instead.

Repository layout (target):

```
README.md  ROADMAP.md  CONTRIBUTING.md  CLAUDE.md  LICENSE  NOTICE
docs/reqs/            system.sdoc, software/*.sdoc (SW-* requirements)
docs/design/          architecture.md, adr/, notes/ (design notes)
docs/getting-started.md
docs/security/        threat-model.md, IEC 62443-4-2 mapping
app/                  device application: main, Kconfig, prj.conf, prod.conf, VERSION, boards/ overlays (Zephyr conventions)
boards/shields/       custom shields (Accel 14) until upstreamed
zephyr/module.yml     makes the repository a Zephyr module
src/core/             portable C++20 core — NO Zephyr include allowed
src/ports/            port interfaces (abstract C++ classes)
src/adapters/         adapters: implementations of the ports, grouped by technology (zephyr/, replay/…); no board-specific code
models/               training pipeline, evaluation, model artifacts
tests/                test support (fakes/, contract/) and test applications (unit/, integration/, board/) — see notes/testing.md
scripts/              build and test scripts, called by CI and locally
west.yml              pinned Zephyr and modules
.devcontainer/        development container definition
private/              maintainer's private notes — gitignored, never read into commits
```

## 4. Hardware and targets

| Target | Board identifier | Role |
|---|---|---|
| Simulator | `native_sim/native/64` | All automated tests in CI |
| Main MCU | `frdm_mcxn947/mcxn947/cpu0` (NXP FRDM-MCXN947, Cortex-M33, eIQ Neutron NPU) | Device |
| Sensors | MikroE Accel 4 Click (FXLS8974CF, Zephyr shield `mikroe_accel4_click`), Accel 14 Click (ST IIS3DWB, no Zephyr shield yet) | One mikroBUS socket: one sensor at a time |
| Gateway | NXP FRDM-IMX93 (Cortex-A55 Linux + Cortex-M33 Zephyr, Ethos-U65) | Later |

Host: macOS (Apple silicon) with Docker Desktop. The container only builds; the board is flashed from the host with NXP LinkServer through the MCU-Link probe (USB/IP into Docker is not used).

## 5. Environment and commands

West workspace (topology: the repository is the manifest; Zephyr is fetched next to it, never inside):

```
~/dev/ef-ws/              west workspace, not a Git repository
├── edge_foresight/       this repository (west.yml)
├── zephyr/  modules/     fetched by west update, pinned versions
└── build/                build outputs, outside the repository
```

The container mounts the whole workspace (`-v ~/dev/ef-ws:/workdir`), not only the repository.

Everything builds and tests **inside the container**; the host only needs Git, Docker, `gh` and the flashing tool.

- Toolchain image: `ghcr.io/zephyrproject-rtos/zephyr-build`, pinned in `.devcontainer/Dockerfile` (never `latest`). Zephyr and modules are pinned in `west.yml`. Each version lives in one file only.
- Do **not** use the host Python (macOS host has Python 3.15, which breaks pip). Use the container.

```bash
# Set up: build the image, init and update the workspace, check the SDK version
scripts/setup.sh

# Build (in the container) and print the SHA-256 of the binary
# The application defaults to edge_foresight/app; output in build/<app>/<config>/<board>/
scripts/build.sh native_sim/native/64                               # dev
scripts/build.sh frdm_mcxn947/mcxn947/cpu0 --config prod
scripts/build.sh native_sim/native/64 zephyr/samples/hello_world    # any other application
scripts/build-all.sh                                                # the whole build matrix

# Any command in the container (-h for examples)
scripts/container.sh build/app/dev/native_sim_native_64/zephyr/zephyr.exe
scripts/container.sh west twister -p native_sim/native/64 -T edge_foresight/tests

# Simulation tests (Twister, with ASan and UBSan); JUnit report in build/twister/
scripts/test.sh                                                     # all tests
scripts/test.sh --tag unit                                          # one kind of test
scripts/test.sh --no-sanitizers -- -s edgeforesight.unit.fakes      # one test application

# Flash (on the host, with LinkServer) and print the SHA-256 of the flashed binary
scripts/flash.sh frdm_mcxn947/mcxn947/cpu0                          # dev
scripts/flash.sh frdm_mcxn947/mcxn947/cpu0 --config prod

# Serial console (on the host)
screen /dev/cu.usbmodemXXXX 115200

# Core isolation (SW-PORT-003): approved includes + probe that must fail
scripts/check-core-isolation.sh

# Requirements validation / export
scripts/container.sh strictdoc export edge_foresight/docs/reqs

# Requirements preview (from the repository root)
docker run --rm -it -p 5111:5111 -v "$PWD":/work -w /work python:3.12-slim \
  sh -c "pip install -q strictdoc && strictdoc server --host 0.0.0.0 --port 5111 docs/reqs"
```

Repository scripts: `scripts/setup.sh`, `scripts/build.sh`, `scripts/build-all.sh`, `scripts/flash.sh`, `scripts/container.sh`, `scripts/test.sh`, `scripts/check-core-isolation.sh` (with `scripts/check_core_includes.py`), `scripts/recording_to_cpp.py` (a recording, CSV + JSON, into a C++ header for the replay adapter; called by the CMake function `ef_add_recording()`), `scripts/generate_reference_recordings.py` (the synthetic recordings of `tests/data/`), `scripts/check-prod-config.sh` (no diagnostic interface in the production build), `scripts/package-board.sh` (board binaries and test scripts with their SHA-256 manifest, attested by the CI), `scripts/twister_summary.py` (Markdown summary of a Twister run), `scripts/board_probe.py` (records the console of the board, sends shell commands, counts the cut lines; runs on the host), `scripts/trace.sh` with `scripts/trace_report.py` (traceability report, requirement coverage and test badges, published on GitHub Pages), `scripts/build-board-tests.sh` (firmware of each integration scenario for the board), `scripts/hw-test.sh` with `scripts/board_bridge.py` and `scripts/hw_report.py` (tests on the board, on the host, from the attested CI artifacts). CI workflows: `.github/workflows/ci.yml` and `nightly.yml`, each step calling one of these scripts (docs/design/notes/ci.md). Shared conventions (paths, default application, configurations, build directory layout, colours) live in `scripts/lib/common.sh`: change them there, never in a script.

## 6. Architecture rules (must not be broken)

- **Ports and adapters.** The core (`src/core/`) is C++20, embedded subset (ADR-0007), and talks only to ports (`sensor`, `inference`, `transport`, `model_store`, `clock`, `log`). Adapters implement ports for a platform. Dependencies point downwards only.
- **The core never includes a Zephyr header.** It is built as a separate library without the Zephyr include path; a violation must fail the build.
- **Embedded C++ subset:** no exceptions, no RTTI, no `new`/`delete` or allocating containers, no recursion. Allowed: `constexpr`, templates, `enum class`, `std::array`, `std::span`, `std::optional`, RAII, `static_assert`. Upstream Zephyr contributions are written in C.
- **No dynamic allocation, no recursion** in the core. Buffers are owned by the caller. Fixed-width types.
- **Explicit errors:** every port operation that can fail returns `ef::Status` (`Ok`, `InvalidArgument`, `Timeout`, `IoError`, `NotSupported`, `IntegrityFailure`), marked `[[nodiscard]]`; an operation that cannot fail returns its result directly. No silent failure; each error increments a per-module counter.
- **Naming:** ports and shared types in namespace `ef`, logic of the core in `ef::core` (no namespace per module), adapters in `ef::adapter::<technology>` (for example `ef::adapter::zephyr`), test support (fakes, contract suites) in `ef::test`; types and enumerators `PascalCase`, functions and variables `snake_case`, private members `snake_case_` (trailing underscore), constants `kPascalCase`, variables at file scope `g_snake_case`; a pointer variable ends with `_ptr` (`g_app_ptr`), except a C string, named for its text (`g_version_string`). Units in names, always, even when the type carries the unit: `frequency_hz`, `accel_x_mg`, `now_us()`. Time in interfaces uses `std::chrono` duration types; never the `std::chrono` clocks, the clock port is the only time source. Integer fields of published records stay fixed-width integers (`window_end_us`). No macros except for configuration.
- **Code style:** one `return` per function (single exit: a status variable set on each path, returned at the end); declare variables at the point of use; no `this->`. With a single exit, check that every path sets the result, the nominal one included.
- **Headers:** one concept per header, named after its content (no `common.hpp`). Include guards from the path: `PORTS_SENSOR_HPP`. Includes: standard headers first, then project headers.
- **Port interfaces:** abstract classes with pure virtual functions; copy deleted; protected default constructor and non-virtual destructor (the core never destroys an adapter). Contracts documented with Doxygen: blocking, thread safety, ownership, one `@retval` per status, `@relation` per requirement. `[[nodiscard]]` on every query (no side effect), in the port and on every override (the attribute is not inherited); functions returning `Status` get it from the type. File-local helpers go in an anonymous namespace, never file-scope `static`.
- **Formatting:** `.clang-format` at the repository root; format on save.
- **Operating states:** Initializing, Running, Degraded, Fault. The diagnostic interface stays available in every state.
- **No board-specific `#ifdef` in the core.** Board specifics live in devicetree overlays, Kconfig and adapters.
- **Two build configurations:** `dev` (shell, logs, debug) and `prod` (hardened). Same compiler options; prod only removes modules. Production is built for the board only.
- **Model artifacts** are produced only by the training pipeline, carry metadata (version, target, input shape, feature-set version, hash) and are executed from flash.
- A change that affects these rules needs an ADR first. Ask the maintainer.

## 7. Requirements rules (StrictDoc)

- Requirements state the behaviour and the data exchanged, never function names, parameters or types. The interface specification is the port header and its Doxygen, linked to the requirement by `@relation`. A design change (a renamed function, a new parameter type) must not change a requirement; if it does, the requirement was describing the design.
- File: `docs/reqs/system.sdoc` (system level, `SYS-*`). Software requirements go in `docs/reqs/software/*.sdoc` (`SW-<COMPONENT>-NNN`), each with a `Parent` relation to a `SYS-*` requirement.
- Families: `FUNC`, `PERF`, `ML`, `SEC`, `OPS`, `CON`. Numbering by ranges (001, 010, 020…) to allow insertion. **Keep requirements sorted by UID inside each section.**
- Fields: `UID`, `STATUS` (Draft → Planned → Implemented → Verified), `VERIFICATION` (Test, Analysis, Inspection, Demonstration), `TITLE`, `STATEMENT`, optional `RATIONALE`, `COMMENT`. **No milestone field.**
- Each requirement is atomic, verifiable, uses "shall", and names its subject: the device, the training pipeline, the gateway, the project, the CI. The upper application layer is the external robotics system that consumes the results.
- **Requirements are technology-neutral**: no RTOS, middleware, board, sensor, library or tool names. Technology choices belong to ADRs and to the architecture. Standards and licence (IEC 62443, SPDX, Apache-2.0) are allowed, as they are imposed on the product.
- Unknown values are `[TBD-nn]` / `[TBC-nn]` and listed in the open-items register with the work they must be closed before.
- Text fields use **RST**, not Markdown (Markdown tables break the export). Cross-references use `[LINK: SYS-XXX-NNN]`.
- Code traceability: annotate implementing functions with `@relation(SW-XXX-NNN, scope=function)` in comments; tests reference the requirement they verify. Several requirements on one function go in one marker (`@relation(SW-A-001, SW-B-002, scope=function)`): of several marker lines above a function, StrictDoc keeps only the last. For a function template, the marker goes on a `//` line between the `template` line and the function. `scripts/trace.sh` fails on any marker StrictDoc skips.
- After any edit: run `scripts/trace.sh` and make sure it completes without error (the CI runs it on every pull request).

## 8. Documentation rules

- Public documents are in **English**. Markdown + **Mermaid** diagrams (rendered natively by GitHub). Check that every Mermaid block renders.
- **Milestone names and dates appear only in ROADMAP.md** (and in GitHub milestones, which mirror it). Every other document links to the roadmap instead of naming a milestone.
- **Diagrams are vertical by default** (`flowchart TB`): GitHub scales wide diagrams down until the text is unreadable. Horizontal layout only for short chains of four or five nodes. Sequence diagrams: at most five or six participants, short messages.
- Colours: pastel fills only where colour carries meaning (subsystems, layers, trust zones, threads), white nodes and dark text; sequence and state diagrams keep the default theme.
- The architecture describes the target system: **never mention milestones or dates** in it. Interim solutions are described as adapter variants (e.g. console transport, built-in model store).
- In the architecture, sections 1–3 (goals, requirements overview, context) are technology-neutral. Technologies are introduced in the technology choices table (section 4.2), each linked to its ADR, then named freely in the following sections.
- The architecture describes structure, contracts and key behaviours only. Port contracts are **language-agnostic** (operations, inputs, outputs, behaviour, errors); the source headers implement them. Details (sizes, formats, topic names, timing budgets, CI flow) go to design notes in `docs/design/notes/`, linked from the architecture.
- Every document with a revision history gets a new entry for each meaningful change, newest first: `**vX.Y — YYYY-MM-DD**`, one sentence, then bullets. No author name.
- The table of contents of long documents is maintained by the VS Code extension *Markdown All in One*; headings excluded with `<!-- omit from toc -->`.
- ADRs: one page — title and number, status, context, options considered, decision, consequences. **Immutable once accepted**; a new ADR supersedes an old one. ADRs record decisions and their rationale, never descriptions of the system. Write an ADR only for a significant decision: hard to reverse, with real alternatives; cheap choices go to the design notes. An undecided question is listed under "Decisions to come" in `docs/design/adr/README.md` and becomes an ADR when it is taken.
- Claims about measurements must come with the method and be reproducible.

## 9. Scripts and CI rules

- GitHub Actions workflows **only call repository scripts**; every step runs identically on a developer machine inside the container.
- Shell for chaining commands (short scripts, `set -euo pipefail`, checked by shellcheck). Python as soon as there is logic or data handling (JSON/XML parsing, hashing, badges, model evaluation).
- CI on every pull request: build all targets, simulation tests, coverage, traceability report, SBOM. A failure blocks the merge.
- Generated outputs (StrictDoc HTML, coverage, badges) are **never committed**: they are published to GitHub Pages by the CI.

## 10. Security rules (non-negotiable)

- **No secret in the repository**: no private key, token or credential, ever. `*.pem`, `*.key`, `.env` are gitignored; secret scanning runs on push.
- **Signing keys** stay off-device and out of the CI. Development keys used for tests are clearly marked as such.
- **Hardware tests use the pull model:** the CI builds and attests artifacts; the maintainer downloads them, verifies the attestation (`gh attestation verify`), flashes and runs tests locally, then reports results. The CI **never executes code on the maintainer's machine**; no self-hosted runner reachable from forks or pull requests.
- **No irreversible provisioning** (no OTP/fuse programming) on the boards: the project must stay reproducible by anyone with a standard board.
- Security target: IEC 62443-4-2, **SL 3 design target** for key protection, secure boot and communication integrity/confidentiality. Claim a design target, never conformance.

## 11. Git workflow

- Branches `type/topic`: `feat/…`, `fix/…`, `docs/…`, `ci/…`, `refactor/…`, `test/…`.
- **Conventional Commits** (`feat:`, `fix:`, `docs:`, `ci:`, `test:`, `refactor:`, `chore:`).
- One pull request per change, **squash merge**, CI green required. Never commit directly to `main`.
- Each source file starts with:
  ```c
  /*
   * Copyright (c) 2026 Guillaume Galasso
   * SPDX-License-Identifier: Apache-2.0
   */
  ```
- Never commit anything from `private/`. Check `git status` before committing.

## 12. Tickets for agents

Every task given to an agent follows this format:

```markdown
## Goal
One sentence: what changes and why.

## Requirements
SYS-… / SW-… covered by this ticket.

## Scope
Files and components allowed to change. Anything else is out of scope.

## Acceptance criteria
- [ ] Measurable, testable criterion
- [ ] Tests added or updated, passing in simulation (`west twister -p native_sim/native/64 -T tests/`)
- [ ] Traceability markers added, `strictdoc export` passes
- [ ] Documentation updated if behaviour or interfaces changed

## Out of scope
What must not be done in this ticket.
```

## 13. How to work in this repository (for Claude)

### Learning mode (default)

The maintainer writes the product code himself (C++ core, ports, adapters, application) to learn modern C++ and embedded Zephyr, and defines the test strategy. Claude is a learning partner, not the author:

- **Do not write product code** unless the maintainer explicitly asks for it in the current request. Explain, give hints, point to documentation, or show a minimal example on a different, unrelated case.
- **Review** the maintainer's code like a senior reviewer: correctness, real-time behaviour, the embedded C++ subset, idiomatic modern C++. Explain *why* for each remark and rank remarks by importance.
- **Flag over-engineering** (needless templates, class hierarchies, abstractions without a second user) as firmly as bugs.
- **Ask questions** before giving answers when the maintainer is stuck: what he tried, what he expects, what he observes.
- **Allowed without asking:** scripts, CI workflows, tooling, documentation updates, and test data generation — tell what was done.
- **Split of work on product code:** the maintainer writes the code; after review, Claude may write the documentation, the file header and the layout assertions.
- **Split of work on build files:** Claude writes the CMake files (libraries, test applications) and the maintainer reviews them.
- **Split of work on tests:** the maintainer states what each module's tests must verify (scenarios, failure cases, requirements covered); Claude writes the test code (fakes, contract suites, test applications, their CMake files and test scripts), kept simple enough for the maintainer to review and explain every line.
- At the end of a work session, suggest one or two concepts worth studying next, based on the code written.

### Ticket workflow

1. At the start of a ticket, the maintainer sends an archive of the repository (`git archive -o edge_foresight.zip HEAD`), so Claude works on the real state of the repository.
2. Claude sends one zip with every file of the ticket except the product code (application, core, ports, adapters): tests, CMake files, scripts, test data, documentation that does not depend on the implementation. The zip also holds `TICKET.md` (not committed): the interface the product code must implement (names and signatures, so the tests compile), the decisions taken and what the tests check.
3. The maintainer applies the zip with `unzip -o` and checks `git status` (no deleted file), then writes the product code until `scripts/test.sh` is green. The build fails until then: the tests reference code that does not exist yet.
4. Claude reviews the code (problems only, the maintainer fixes), then returns the files with headers, Doxygen, `@relation` markers and formatting.
5. One commit when everything is green, then the pull request.

### General rules

- **Read the relevant source of truth before acting** (requirements, architecture, ADRs). If the request conflicts with them, say so and ask; do not silently diverge.
- **Do not take architecture decisions alone.** Propose options with trade-offs; the maintainer decides and records an ADR.
- **Small increments.** One concern per change; keep the build and the tests green at every step.
- **Verify before claiming done:** build, run the tests, run `strictdoc export`, render Mermaid diagrams when they changed. Report what was run and the result.
- **Keep documents consistent:** when behaviour, interfaces or decisions change, update the requirements, the architecture or the ADR index accordingly — and the revision history.
- **Ask before:** adding a dependency, changing a port interface, changing the CI security model, deleting files, or touching `west.yml` versions.
- Explanations to the maintainer may be in French; everything committed is in English.

## 14. Definition of done

- **Ticket:** acceptance criteria met, tests added and green, traceability updated, code reviewed by the maintainer.
- **Milestone:** CI green, the milestone's requirements verified, version tagged, release notes published, roadmap status updated, retrospective done (estimate vs actual).

## 15. Known pitfalls

- A library that links `zephyr_interface` (the adapters) needs `add_dependencies(<lib> zephyr_generated_headers)`, or the RTOS headers fail on missing generated files (`heap_constants.h`).
- On `native_sim` the default logging mode is immediate (blocking, never dropping): set `CONFIG_LOG_MODE_DEFERRED=y` so the simulator behaves like the board.
- Never pass a `std::string_view` to a `%s` format: format it with `%.*s` and its length into a bounded buffer first (`std::snprintf`).
- Git in the container refuses the mounted workspace ("dubious ownership"): the image declares `safe.directory '*'`.
- CMake checks the sources of every target, even `EXCLUDE_FROM_ALL` ones: deleting `tests/isolation/` breaks every build that adds `src/`. After copying files over the repository, check `git status` for deleted files.
- The SDK of the image must match `zephyr/SDK_VERSION`: `scripts/setup.sh` checks it and stops on mismatch. Update `.devcontainer/Dockerfile` and `west.yml` together.
- The FRDM-MCXN947 build produces no `.hex`: flash `zephyr.elf`. The SHA-256 is computed on `zephyr.bin`.
- The boot banner prints once: open the serial console first, then press RESET (not ISP).
- Probe or serial port not listed after a USB change: unplug the board for a few seconds and plug it back on the MCU-Link port.
- A Kconfig option that is `n` defines no macro at all: test booleans with `IS_ENABLED(CONFIG_…)`, never use them as values.
- `zephyr/module.yml` declares `board_root` only once a `boards/` directory exists, otherwise CMake warns.
- Modules are filtered by `name-allowlist` in `west.yml`: a new module (TFLM, MCUboot, TF-M…) must be added there.
- `west blobs fetch hal_nxp` will be required for the NXP NPU libraries.
- The `tflm_neutron` sample uses ~55 % RAM, mostly the model copied to RAM: keep models in flash.
- micro-ROS Zephyr module is tested on Zephyr 4.0/4.1 only; Zephyr 4.2+ needs fixes (a planned upstream contribution).
- StrictDoc text fields are RST: Markdown tables fail the export.
