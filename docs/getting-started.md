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
| NXP LinkServer | Installed on the host, its folder added to `PATH`; only to flash the board |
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

`scripts/flash.sh` runs on the host and prints the SHA-256 of the flashed binary. Then open the serial console and press the **RESET** button of the board (not ISP):

```sh
ls /dev/cu.usbmodem*
screen /dev/cu.usbmodemXXXX 115200
```

**Expected:** `*** Booting Zephyr OS build v4.5.0 ***`, then the banner with the configuration that was flashed, for example:

```
EdgeForesight 0.1.0-pre (a5a1c45e6536) prod on frdm_mcxn947/mcxn947/cpu0
```

Quit `screen` with `Ctrl+A`, then `K`, then `Y`. If the probe or the serial port is not listed, unplug the board for a few seconds and plug it back on the MCU-Link port.

## 5. Build everything

```sh
scripts/build-all.sh
```

Builds the application for every board and configuration: simulation (dev), board (dev and prod).

**Expected:** one `PASS` line per build, then `All 3 builds passed`.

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

Building twice from the same commit gives the same SHA-256: compare the values printed by `scripts/build.sh`.

**VS Code (optional):** with the Dev Containers extension, *Reopen in Container* opens the repository inside the same container.