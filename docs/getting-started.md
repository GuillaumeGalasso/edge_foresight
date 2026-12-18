# Getting started

Set up the environment from scratch, build, and run in simulation and on the board.
Each step ends with the expected result: if you get it, move on.

## Bench setup

```mermaid
flowchart TB
    acc["Accelerometer click board<br/>mikroBUS"] --> mcu["FRDM-MCXN947"]
    mcu -- "USB: MCU-Link<br/>flash, console" --> host["Host computer<br/>Docker"]
    mcu -. "Ethernet, later" .-> host
```

## Prerequisites

| Item | Notes |
|---|---|
| Docker Desktop | Running before any script |
| Git, GitHub CLI (`gh`) | SSH access to GitHub |
| NXP LinkServer | Installed on the host, its folder added to `PATH`; only to flash the board. Update the firmware of the MCU-Link probe once: `LinkServer probe #1 update auto` |
| Python 3 | On the host, standard library only: `scripts/board_probe.py` |
| FRDM-MCXN947 | Connected through the **MCU-Link** USB-C port, with a data cable |
| MikroE Accel 4 Click | Plugged into the mikroBUS socket, board unpowered |

Everything else (toolchain, west, Zephyr, Python tools) runs in the development container.

## 1. Create the workspace

```sh
mkdir -p ~/dev/ef-ws && cd ~/dev/ef-ws
git clone git@github.com:GuillaumeGalasso/edge_foresight.git
cd edge_foresight
```

The repository lives inside a west workspace: Zephyr and its modules are fetched next to it, never inside.

## 2. Set up

```sh
scripts/setup.sh
```

Builds the development image, then fetches Zephyr and the needed modules. The first run downloads several GB; later runs take seconds.

**Expected:** `SDK x.y.z matches Zephyr`, then `==> Workspace ready`.

## 3. Run in simulation

```sh
scripts/build.sh native_sim/native/64
scripts/container.sh build/app/dev/native_sim_native_64/zephyr/zephyr.exe
```

**Expected:** the build ends with a memory usage table and the SHA-256 of the binary, then the application prints its banner, for example:

```
EdgeForesight 0.1.0-pre (a5a1c45e6536) dev on native_sim/native/64
```

Stop with `Ctrl+C`.

## 4. Run on the board

Build and flash, in the development or the production configuration:

```sh
# Development: diagnostics and verbose logs
scripts/build.sh frdm_mcxn947/mcxn947/cpu0
scripts/flash.sh frdm_mcxn947/mcxn947/cpu0

# Production: hardened, the delivered binary
scripts/build.sh frdm_mcxn947/mcxn947/cpu0 --config prod
scripts/flash.sh frdm_mcxn947/mcxn947/cpu0 --config prod
```

`scripts/flash.sh` runs on the host and prints the SHA-256 of the flashed binary. LinkServer leaves the processor halted after flashing: open the serial console first, then press the **RESET** button of the board (not ISP), so that the boot is not missed:

```sh
ls /dev/cu.usbmodem*
screen /dev/cu.usbmodemXXXX 115200
```

**Expected:** the Zephyr boot line, then the banner with the configuration that was flashed, and the application logs, for example:

```
*** Booting Zephyr OS build 41d10b597304 ***
EdgeForesight 0.1.0-pre (a5a1c45e6536) dev on frdm_mcxn947/mcxn947/cpu0
[00:00:00.010,000] <inf> ef: app: Initializing -> Running: startup succeeded
```

then one `detection` line per window, and a `health` line every 10 s. No `<inf>` line nor record on the board while the simulation prints them: check the log output in the `.config` of the build (`build/app/dev/frdm_mcxn947_mcxn947_cpu0/zephyr/.config` in the workspace): `CONFIG_SHELL_LOG_BACKEND=y` in development, `CONFIG_LOG_BACKEND_UART=y` in production.

The development build has a diagnostic shell on the same console (prompt `ef> `, absent from the production build):

| Command | Shows |
|---|---|
| `ef status` | Version, state, cause of the last change, uptime |
| `ef counters` | The health record at this instant |
| `ef recover` | In Fault only: asks for a recovery and waits for it (1 s at most) |
| `kernel thread stacks` | Stack peak of every thread |
| `kernel thread list` | Threads, priorities, CPU time since the boot |

The records keep coming while you type; the shell prints them between its replies and redraws its prompt after each one ([ADR-0009](design/adr/0009-console-output-arbiter.md)). To record a run and the thread measurements without typing, start the probe, then press **RESET**:

```sh
python3 -I scripts/board_probe.py /dev/cu.usbmodemXXXX 60 board.log
```

It records the whole console to `board.log` for 60 s, then sends `kernel thread stacks` and `kernel thread list` and prints their replies; other commands can follow the log file name. At the end it prints `Cut lines: 0`, or the lines where a record does not start the line (exit status 1). Measured values and the sizing rule: [memory layout](design/notes/memory-layout.md#thread-stacks-measured).

Quit `screen` with `Ctrl+A`, then `K`, then `Y`. If the probe or the serial port is not listed, unplug the board for a few seconds and plug it back on the MCU-Link port.

## 5. Build everything

```sh
scripts/build-all.sh
```

Builds the application for every board and configuration: simulation (dev), board (dev and prod).

**Expected:** one `PASS` line per build, then `All 3 builds passed`.

## 6. Test on the board

The integration tests of the simulation, run on the board, from the firmware and test scripts the CI built and attested for the last commit of `main` (needs `gh`, logged in):

```sh
scripts/hw-test.sh
```

Each scenario is flashed in turn, and the board is reset by LinkServer before each test: no button to press, no serial console to open. To iterate on local changes, `scripts/hw-test.sh --local` builds the scenarios here instead (not attested); `--scenario <name>` runs one scenario, `--slow` adds the ten-minute endurance scenario.

**Expected:** one line per scenario, then the table of the stack peaks of the threads, `Cut lines: 0` and `Board tests passed`. Consoles and reports are kept in `build/hw/results/`.

## How it is organised

```
~/dev/ef-ws/              west workspace
├── edge_foresight/       this repository
├── zephyr/  modules/     fetched by scripts/setup.sh
└── build/                build outputs: build/<app>/<config>/<board>/
```

| What | Where |
|---|---|
| Zephyr version and modules | `west.yml` |
| Toolchain image and tool versions | `.devcontainer/Dockerfile` |
| Build matrix (boards and configurations) | `scripts/build-all.sh` |
| Shared script conventions | `scripts/lib/common.sh` |
| Run any command in the container | `scripts/container.sh` (`-h` for examples) |

Every script accepts `-h` for its options.

To change a version, edit `west.yml` or the Dockerfile and run `scripts/setup.sh` again. It stops if the SDK of the image does not match the Zephyr version.

Building twice from the same commit gives the same SHA-256: compare the values printed by `scripts/build.sh`. `scripts/build.sh` builds again from scratch by itself when a configuration file (conf, Kconfig, overlay) changes; after other changes made outside Git with older dates, such as files extracted from an archive, remove the build folder first.

**VS Code (optional):** with the Dev Containers extension, *Reopen in Container* opens the repository inside the same container.