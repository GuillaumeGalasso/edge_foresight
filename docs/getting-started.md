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
scripts/build.sh native_sim/native/64 zephyr/samples/hello_world
scripts/container.sh build/native_sim_native_64/zephyr/zephyr.exe
```

**Expected:** the build ends with a memory usage table and the SHA-256 of the binary, then the program prints `Hello World! native_sim/native/64`. Stop with `Ctrl+C`.

## 4. Run on the board

```sh
scripts/build.sh frdm_mcxn947/mcxn947/cpu0 zephyr/samples/hello_world build/board_hello
LinkServer flash MCXN947:FRDM-MCXN947 load ../build/board_hello/zephyr/zephyr.elf
ls /dev/cu.usbmodem*
screen /dev/cu.usbmodemXXXX 115200
```

Then press the **RESET** button of the board (not ISP).

**Expected:** `*** Booting Zephyr OS build v4.5.0 ***` then `Hello World! frdm_mcxn947/mcxn947/cpu0`.
Quit `screen` with `Ctrl+A`, then `K`, then `Y`.

Flashing runs on the host: the container only builds.

## How it is organised

```
~/dev/ef-ws/              west workspace
├── edge_foresight/       this repository
├── zephyr/  modules/     fetched by scripts/setup.sh
└── build/                build outputs
```

| What | Where |
|---|---|
| Zephyr version and modules | `west.yml` |
| Toolchain image and tool versions | `.devcontainer/Dockerfile` |
| Run any command in the container | `scripts/container.sh` (`-h` for examples) |

To change a version, edit one of these two files and run `scripts/setup.sh` again. It stops if the SDK of the image does not match the Zephyr version.

Building twice from the same commit gives the same SHA-256: compare the values printed by `scripts/build.sh`.

**VS Code (optional):** with the Dev Containers extension, *Reopen in Container* opens the repository inside the same container.